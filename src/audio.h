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

// Ganho digital 0..100 % (padrao 100).
void setVolume(uint8_t percent);

// Diagnostico: quantos clipes falharam ao abrir/validar desde o boot.
uint32_t errors();

}  // namespace audio
