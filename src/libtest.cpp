// TESTE INDEPENDENTE DE AUDIO com a biblioteca esphome/ESP32-audioI2S (sem o nosso audio.cpp).
//   pio run -e libtest -t upload      (depois: pio run -t upload para voltar a calculadora)
// Toca em loop: f_ligada -> 1000 -> 200 -> e -> 70 -> e -> 3, com 1 s de pausa entre as rodadas.
// Se ESTE teste tambem ficar mudo, o defeito e de hardware (MAX, soquete J1, alto-falante).
#include <Arduino.h>
#include <LittleFS.h>

#include "Audio.h"
#include "pins.h"

static Audio audio;
static const char *const CLIPS[] = {"f_ligada", "1000", "200", "e", "70", "e", "3"};
static constexpr int N = sizeof CLIPS / sizeof CLIPS[0];
static int idx = 0;
static bool playNextFlag = true;
static uint32_t waitUntil = 0;

static void playNext() {
  char path[24];
  snprintf(path, sizeof path, "/%s.wav", CLIPS[idx]);
  bool ok = audio.connecttoFS(LittleFS, path);
  Serial.printf("[libtest] %s %s\n", path, ok ? "" : "<- FALHOU");
  if (!ok) playNextFlag = true;                   // nao trava: tenta o proximo
  idx = (idx + 1) % N;
  if (idx == 0) waitUntil = millis() + 1000;   // pausa ao fim de cada rodada
}

// Callback da biblioteca: fim do arquivo atual -> toca o proximo
void audio_eof_mp3(const char *) { playNextFlag = true; }
void audio_info(const char *info) { Serial.printf("[lib] %s\n", info); }

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 1500) delay(10);
  Serial.println("\n== libtest: ESP32-audioI2S ==");
  if (!LittleFS.begin(false)) Serial.println("ERRO: LittleFS");
  audio.setPinout(PIN_I2S_BCLK, PIN_I2S_LRCK, PIN_I2S_DIN);
  audio.forceMono(true);
  audio.setVolume(21);   // 0..21 (maximo)
}

void loop() {
  audio.loop();
  if (playNextFlag && !audio.isRunning() && (int32_t)(millis() - waitUntil) >= 0) {
    playNextFlag = false;
    playNext();
  }
  delay(1);
}
