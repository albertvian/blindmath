// BlindMath - calculadora assistiva por voz (XIAO ESP32-S3).
// Teclado (MCP23017) -> calc (maquina de estados) -> audio (WAV no LittleFS -> I2S -> MAX98357A).
//
// Monitor serial (115200), util para testar sem teclado/alto-falante:
//   - cada tecla e o que seria falado aparecem no log;
//   - digite teclas e Enter para simular o teclado, ex.: 10/3=   -5*-5=   2=+3=   C   (x = *)
//   - comandos: t = tom de teste 1 kHz, s = parar fala, v0..v300 = volume (%), p = medir pinos do MAX.
// Diagnostico de hardware da Fase 0: pio run -e smoke -t upload
#include <Arduino.h>
#include <LittleFS.h>
#include <stdlib.h>
#include <string.h>

#include "player.h"
#include "calc.h"
#include "keypad.h"
#include "pins.h"

static calc::Calculator calculator;
static calc::Output out;

// ---- buzzer (beep de erro nao bloqueante; Fase 6 refina) ----------------------------
static uint32_t beepOffAt = 0;
static void beep(int hz, int ms) {
  ledcSetup(0, hz, 8);
  ledcAttachPin(PIN_BUZZER, 0);
  ledcWriteTone(0, hz);
  beepOffAt = millis() + ms;
  if (!beepOffAt) beepOffAt = 1;
}
static void beepService() {
  if (beepOffAt && (int32_t)(millis() - beepOffAt) >= 0) { ledcWriteTone(0, 0); beepOffAt = 0; }
}

// ---- fala a saida da calculadora --------------------------------------------------
static void speak(const calc::Output &o) {
  Serial.print("  fala:");
  for (int i = 0; i < o.n; i++) Serial.printf(" %s", o.clips[i]);
  Serial.println(o.error ? "   [erro]" : "");
  if (o.n) audio::say(o.clips, o.n);
}

static void handleKey(char k) {
  audio::stop();                       // apertar uma tecla interrompe a fala atual
  calculator.press(k, out);
  Serial.printf("tecla '%c'\n", k);
  speak(out);
  if (out.error) beep(400, 120);
}

// ---- monitor serial: simula teclas e comandos de teste ---------------------------------
static char toKey(char c) {
  if (c >= '0' && c <= '9') return c;
  switch (c) {
    case '+': case '-': case '*': case '/': case '=': return c;
    case 'x': case 'X': return '*';
    case 'c': case 'C': return 'C';
    default: return 0;
  }
}

static void serialInput() {
  static char line[32];
  static int len = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (len < (int)sizeof line - 1) line[len++] = ch; continue; }
    if (!len) continue;
    line[len] = 0; len = 0;
    if (!strcmp(line, "t")) { audio::stop(); audio::testTone(60000); Serial.println("> tom 1 kHz (s = parar)"); continue; }
    if (!strcmp(line, "s")) { audio::stop(); Serial.println("> parado"); continue; }
    if (!strcmp(line, "p")) { audio::probePins(); continue; }
    if (line[0] == 'v' && line[1] >= '0' && line[1] <= '9') {
      int v = atoi(line + 1); audio::setVolume(v); Serial.printf("> volume %d %%\n", v); continue;
    }
    for (char *p = line; *p; p++) {
      char k = toKey(*p);
      if (k) handleKey(k);
    }
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 1000) delay(10);   // nao segura o boot sem PC
  Serial.println("\n== BlindMath ==");

  if (!LittleFS.begin(false)) Serial.println("ERRO: LittleFS nao montou (rode: pio run -t uploadfs)");
  if (!audio::begin()) Serial.println("ERRO: I2S nao iniciou");
  if (keypad::begin()) Serial.println("Teclado ok (MCP23017)");
  else Serial.println("AVISO: MCP23017 nao respondeu - tentando de novo a cada 1 s");

  calculator.begin(out);
  speak(out);
}

void loop() {
  static bool wasOnline = keypad::online();
  char k;
  if (keypad::poll(k)) handleKey(k);
  if (keypad::online() != wasOnline) {
    wasOnline = keypad::online();
    Serial.println(wasOnline ? "Teclado reconectado" : "AVISO: teclado (MCP23017) parou de responder");
  }
  serialInput();
  beepService();
  delay(1);
}
