#pragma once
// FASE 2 - Player de clipes WAV (LittleFS) -> I2S -> MAX98357A.
// Uma task FreeRTOS toca uma fila de clipes um atras do outro, sem pausa entre eles.
// Formato aceito: WAV PCM 16 kHz, mono, 16 bit (gerado por tools/gerar_audios.py).
#include <stdint.h>
#include <stdio.h>

namespace audio {

// Inicia I2S + task. Requer LittleFS ja montado. Retorna false se o I2S falhar.
bool begin();

// Enfileira clipes (nomes sem "/" e sem ".wav", ex.: "f_ligada", "200", "e").
// Retorna quantos couberam na fila.
int say(const char *const *clips, int n);
int say(const char *clip);

// Tom de teste de 1 kHz por 'ms' milissegundos (diagnostico do amplificador/alto-falante).
inline int testTone(unsigned ms) {
  static char buf[12];
  snprintf(buf, sizeof buf, "#%u", ms);
  return say(buf);
}

// Fala um numero/resultado usando numspeech (Fase 3). Retorna false se fora do limite.
bool sayNumber(long n);
bool sayResult(long centi);

// Interrompe o clipe atual e descarta a fila (ex.: ao apertar uma tecla).
void stop();

// true enquanto houver clipe tocando ou na fila.
bool busy();

// Ganho digital 0..MAX_VOLUME %. Os clipes ja tem pico de ~70-85 % da escala: acima de 100 %
// satura, e com o MAX em 3V3 ja estoura acima de ~70 % (a aplicacao usa 70 % por padrao).
constexpr uint16_t MAX_VOLUME = 100;
void setVolume(uint16_t percent);

// Diagnostico: mede D0/D1/D2 com pull-up, pull-down e solto (ADC) e devolve os pinos ao I2S.
// Comparar com e sem o MAX no soquete mostra se cada pino esta realmente ligado ao modulo.
void probePins();

// Diagnostico: quantos clipes falharam ao abrir/validar desde o boot.
uint32_t errors();

}  // namespace audio
