#include "audio.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <driver/i2s.h>
#include <string.h>

#include "numspeech.h"
#include "pins.h"

namespace audio {
namespace {

constexpr i2s_port_t PORT = I2S_NUM_0;
constexpr uint32_t RATE = 16000;
constexpr int NAME_LEN = 16;      // maior nome hoje: "f_operacao"
constexpr int QUEUE_LEN = 48;     // > numspeech::MAX_CLIPS + frases
constexpr int BLOCK = 1024;       // bytes lidos do arquivo por vez (512 amostras)

struct Item {
  char name[NAME_LEN];
  uint32_t gen;                   // geracao no momento do enfileiramento
};

QueueHandle_t queue = nullptr;
volatile uint32_t generation = 0; // stop() incrementa -> clipes antigos sao descartados
volatile int pending = 0;         // clipes enfileirados + tocando
volatile uint16_t gain = 256;     // 256 = 100 %
volatile uint32_t errCount = 0;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

void addPending(int d) {
  portENTER_CRITICAL(&mux);
  pending += d;
  portEXIT_CRITICAL(&mux);
}

uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint16_t rd16(const uint8_t *p) { return p[0] | p[1] << 8; }

// Percorre os chunks RIFF (o ffmpeg insere LIST: os dados comecam no byte 78, nao 44).
// Deixa o arquivo posicionado no inicio das amostras e devolve o tamanho delas.
bool openWav(File &f, const char *name, uint32_t &dataLen) {
  char path[NAME_LEN + 8];
  snprintf(path, sizeof path, "/%s.wav", name);
  f = LittleFS.open(path, "r");
  if (!f) { Serial.printf("[audio] nao achei %s\n", path); return false; }
  uint8_t h[12];
  if (f.read(h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) {
    Serial.printf("[audio] %s nao e WAV\n", path); return false;
  }
  bool fmtOk = false;
  while (f.available() >= 8) {
    uint8_t c[8];
    f.read(c, 8);
    uint32_t sz = rd32(c + 4);
    if (!memcmp(c, "fmt ", 4)) {
      uint8_t fm[16];
      if (sz < 16 || f.read(fm, 16) != 16) break;
      fmtOk = rd16(fm) == 1 && rd16(fm + 2) == 1 && rd32(fm + 4) == RATE && rd16(fm + 14) == 16;
      if (!fmtOk) {
        Serial.printf("[audio] %s: formato %u ch, %u Hz, %u bit (esperado 1 ch, 16000 Hz, 16 bit)\n",
                      path, rd16(fm + 2), (unsigned)rd32(fm + 4), rd16(fm + 14));
        return false;
      }
      f.seek(f.position() + (sz - 16) + (sz & 1));
    } else if (!memcmp(c, "data", 4)) {
      dataLen = sz;
      return fmtOk;
    } else {
      f.seek(f.position() + sz + (sz & 1));
    }
  }
  Serial.printf("[audio] %s sem chunk fmt/data\n", path);
  return false;
}

void playTask(void *) {
  static uint8_t in[BLOCK];
  static int16_t out[BLOCK];      // mono -> estereo: 2x amostras
  Item it;
  for (;;) {
    xQueueReceive(queue, &it, portMAX_DELAY);
    if (it.gen == generation && it.name[0] == '#') {
      // Tom de teste "#<ms>": 1 kHz, meia escala (independe dos arquivos WAV)
      long frames = atol(it.name + 1) * (long)(RATE / 1000);
      uint32_t ph = 0;
      while (frames > 0 && it.gen == generation) {
        int k = frames < BLOCK / 2 ? frames : BLOCK / 2;
        uint16_t g = gain;
        for (int i = 0; i < k; i++, ph++) {
          int32_t s = ((ph / 8) & 1) ? 16000 : -16000;   // 16 kHz / 16 = 1 kHz (quadrada)
          s = (s * g) >> 8;
          out[2 * i] = out[2 * i + 1] = (int16_t)s;
        }
        size_t w;
        i2s_write(PORT, out, k * 4, &w, portMAX_DELAY);
        frames -= k;
      }
    } else if (it.gen == generation) {
      File f;
      uint32_t left = 0;
      if (openWav(f, it.name, left)) {
        while (left && it.gen == generation) {
          int n = f.read(in, left < BLOCK ? left : BLOCK);
          if (n <= 0) break;
          left -= n;
          int samples = n / 2;
          uint16_t g = gain;
          for (int i = 0; i < samples; i++) {
            int32_t s = (int16_t)rd16(in + 2 * i);
            if (g != 256) s = (s * g) >> 8;
            out[2 * i] = out[2 * i + 1] = (int16_t)s;   // mesma amostra em L e R
          }
          size_t w;
          i2s_write(PORT, out, samples * 4, &w, portMAX_DELAY);
        }
      } else {
        errCount++;
      }
      if (f) f.close();
    }
    addPending(-1);
    // Fila vazia: completa o DMA com silencio para nao "repetir" o ultimo bloco
    if (uxQueueMessagesWaiting(queue) == 0) i2s_zero_dma_buffer(PORT);
  }
}

}  // namespace

bool begin() {
  if (queue) return true;
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.dma_buf_count = 8;
  cfg.dma_buf_len = 256;            // 8 x 256 quadros = 128 ms de buffer
  cfg.tx_desc_auto_clear = true;    // sem dados -> envia zeros (evita zumbido/repeticao)
  if (i2s_driver_install(PORT, &cfg, 0, nullptr) != ESP_OK) return false;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = PIN_I2S_BCLK;
  pins.ws_io_num = PIN_I2S_LRCK;
  pins.data_out_num = PIN_I2S_DIN;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(PORT, &pins) != ESP_OK) return false;
  i2s_zero_dma_buffer(PORT);

  queue = xQueueCreate(QUEUE_LEN, sizeof(Item));
  // Nucleo 0: o loop() do Arduino roda no nucleo 1
  xTaskCreatePinnedToCore(playTask, "audio", 4096, nullptr, 5, nullptr, 0);
  return true;
}

int say(const char *const *clips, int n) {
  if (!queue) return 0;
  int ok = 0;
  for (int i = 0; i < n; i++) {
    Item it;
    strlcpy(it.name, clips[i], NAME_LEN);
    it.gen = generation;
    addPending(1);
    if (xQueueSend(queue, &it, 0) == pdTRUE) ok++;
    else { addPending(-1); break; }
  }
  return ok;
}

int say(const char *clip) { return say(&clip, 1); }

bool sayNumber(long n) {
  const char *c[numspeech::MAX_CLIPS];
  int k = numspeech::numberToClips(n, c, numspeech::MAX_CLIPS);
  return k > 0 && say(c, k) == k;
}

bool sayResult(long centi) {
  const char *c[numspeech::MAX_CLIPS];
  int k = numspeech::resultToClips(centi, c, numspeech::MAX_CLIPS);
  return k > 0 && say(c, k) == k;
}

void stop() {
  if (!queue) return;
  generation++;                    // a task descarta o clipe atual no proximo bloco
  Item it;
  while (xQueueReceive(queue, &it, 0) == pdTRUE) addPending(-1);
  i2s_zero_dma_buffer(PORT);
}

bool busy() { return pending > 0; }

void setVolume(uint8_t percent) { gain = (uint16_t)(percent > 100 ? 256 : percent * 256 / 100); }

uint32_t errors() { return errCount; }

}  // namespace audio
