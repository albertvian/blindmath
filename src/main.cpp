// BlindMath - calculadora assistiva por voz (XIAO ESP32-S3).
// Teclado (MCP23017) -> calc (maquina de estados) -> audio (WAV no LittleFS -> I2S -> MAX98357A).
//
// Monitor serial (115200), util para testar sem teclado/alto-falante:
//   - cada tecla e o que seria falado aparecem no log;
//   - digite teclas e Enter para simular o teclado, ex.: 10/3=   -5*-5=   2=+3=   C   (x = *)
//   - comandos: t = tom de teste 1 kHz, s = parar fala, v0..v100 = volume (%, fica salvo),
//               p = medir pinos do MAX, i = estatisticas (uptime, memoria, erros de audio).
// Diagnostico de hardware da Fase 0: pio run -e smoke -t upload
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <stdlib.h>
#include <string.h>

#include "player.h"
#include "calc.h"
#include "keypad.h"
#include "pins.h"

// ---- ajustes da Fase 6 -----------------------------------------------------------------
constexpr uint16_t VOLUME_PADRAO = 70;      // % (v0..v100 pelo serial; fica salvo na flash). >70 estoura no MAX em 3V3
constexpr bool CLIQUE_TECLA = true;         // beep curto de confirmacao a cada tecla aceita
constexpr uint32_t INATIVIDADE_MS = 60000;  // sem tecla por 60 s -> repete a pergunta (uma vez)

static calc::Calculator calculator;
static calc::Output out;
static Preferences prefs;
static uint32_t lastActivity = 0;
static bool idleRepeated = false;
static uint32_t keyCount = 0;

// ---- buzzer (nao bloqueante) ---------------------------------------------------------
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

static const char *currentPrompt() {
  switch (calculator.state()) {
    case calc::State::Op:   return "f_operacao";
    case calc::State::Num2: return "f_segundo";
    default:                return "f_primeiro";
  }
}

static void handleKey(char k) {
  audio::stop();                       // apertar uma tecla interrompe a fala atual
  calculator.press(k, out);
  keyCount++;
  lastActivity = millis();
  idleRepeated = false;
  Serial.printf("tecla '%c'\n", k);
  speak(out);
  if (out.error) beep(400, 120);       // erro: grave e longo
  else if (CLIQUE_TECLA) beep(2500, 12);   // confirmacao: agudo e curtinho
}

// Sem tecla por INATIVIDADE_MS e nada tocando: lembra o usuario do passo atual (uma vez).
static void idleService() {
  if (idleRepeated || audio::busy()) return;
  if (millis() - lastActivity < INATIVIDADE_MS) return;
  idleRepeated = true;
  Serial.printf("(inativo) repete: %s\n", currentPrompt());
  audio::say(currentPrompt());
}

static void setVolume(int v, bool save) {
  if (v < 0) v = 0;
  if (v > audio::MAX_VOLUME) v = audio::MAX_VOLUME;
  audio::setVolume(v);
  if (save) prefs.putUShort("vol", v);
  Serial.printf("> volume %d %%%s\n", v, save ? " (salvo)" : "");
}

static void printStats() {
  uint32_t s = millis() / 1000;
  Serial.printf("> uptime %lu:%02lu | teclas %lu | heap livre %u (min %u) | erros de audio %lu | falando %s\n",
                (unsigned long)(s / 60), (unsigned long)(s % 60), (unsigned long)keyCount,
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
                (unsigned long)audio::errors(), audio::busy() ? "sim" : "nao");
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
    if (!strcmp(line, "i")) { printStats(); continue; }
    if (line[0] == 'v' && line[1] >= '0' && line[1] <= '9') { setVolume(atoi(line + 1), true); continue; }
    for (char *p = line; *p; p++) {
      char k = toKey(*p);
      if (k) handleKey(k);
    }
  }
}

void setup() {
  // I2S primeiro: com o clock rodando em silencio, os pinos do MAX param de flutuar
  // logo no boot (menos chiado/estalo enquanto o resto inicia).
  bool i2sOk = audio::begin();
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  Serial.begin(115200);
  while (!Serial && millis() < 1000) delay(10);   // nao segura o boot sem PC
  Serial.println("\n== BlindMath ==");
  if (!i2sOk) Serial.println("ERRO: I2S nao iniciou");

  if (!LittleFS.begin(false)) Serial.println("ERRO: LittleFS nao montou (rode: pio run -t uploadfs)");
  prefs.begin("blindmath", false);
  setVolume(prefs.getUShort("vol", VOLUME_PADRAO), false);
  if (keypad::begin()) Serial.println("Teclado ok (MCP23017)");
  else Serial.println("AVISO: MCP23017 nao respondeu - tentando de novo a cada 1 s");

  calculator.begin(out);
  speak(out);
  lastActivity = millis();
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
  idleService();
  delay(1);
}
