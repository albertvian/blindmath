// SMOKE TEST (ambiente "smoke": pio run -e smoke -t upload) - diagnostico de hardware da Fase 0.
// Aceite (PLANO.md): LittleFS, scan I2C (0x20), "MCP23017 configurado", beep no boot,
// e cada tecla impressa com o caractere certo. Se algo vier trocado, corrija o KEYMAP em pins.h.
// FASE 2 - no boot fala "BlindMath ligada!" e "mil duzentos e setenta e tres".
// Comandos pelo monitor serial (digite e Enter):
//   273 / -1000 / 1000000  -> fala o numero      3,33 ou 3.33 -> fala com virgula
//   f_ligada / e / 200     -> toca o clipe        s -> para       v50 -> volume 50 %
#include <Arduino.h>
#include <Wire.h>
#include <LittleFS.h>
#include <stdlib.h>
#include "player.h"
#include "pins.h"

static const uint8_t IODIRA = 0x00, GPPUA = 0x0C, GPIOA = 0x12;

static bool mcpWrite(uint8_t reg, uint8_t a, uint8_t b) {
  Wire.beginTransmission(MCP_ADDR);
  Wire.write(reg); Wire.write(a); Wire.write(b);   // endereco sequencial A->B (BANK=0)
  return Wire.endTransmission() == 0;
}

static bool mcpRead(uint8_t reg, uint16_t &v) {    // v = (B << 8) | A
  Wire.beginTransmission(MCP_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MCP_ADDR, 2) != 2) return false;
  uint8_t a = Wire.read(), b = Wire.read();
  v = (uint16_t)b << 8 | a;
  return true;
}

static bool mcpReadKeys(uint16_t &bits) {          // bit = 1 -> tecla pressionada (ativo baixo)
  uint16_t raw;
  if (!mcpRead(GPIOA, raw)) return false;
  bits = ~raw;
  return true;
}

static void beep(int hz, int ms) {                 // buzzer passivo: precisa de onda (PLANO 1.4)
  ledcSetup(0, hz, 8);
  ledcAttachPin(PIN_BUZZER, 0);
  ledcWriteTone(0, hz);
  delay(ms);
  ledcWriteTone(0, 0);
}

static int busSDA, busSCL, busSDAnp, busSCLnp, busSDAmv, busSCLmv, xSDAwhenSCL0, xSCLwhenSDA0;
static bool busError = false;

static void report() {
  Serial.println("\n== BlindMath: smoke test ==");

  // 1) LittleFS
  if (LittleFS.begin(false)) {
    Serial.printf("LittleFS ok: %u/%u bytes usados\n", (unsigned)LittleFS.usedBytes(), (unsigned)LittleFS.totalBytes());
    int n = 0;
    File root = LittleFS.open("/");
    for (File f = root.openNextFile(); f; f = root.openNextFile(), n++)
      Serial.printf("  %-20s %7u B\n", f.name(), (unsigned)f.size());
    Serial.printf("  (%d arquivos)\n", n);
  } else {
    Serial.println("LittleFS FALHOU (normal antes da Fase 1; rode: pio run -t uploadfs)");
  }

  // 2) I2C: nivel eletrico das linhas (medido antes do Wire.begin) + scan
  Serial.printf("Linhas I2C em repouso: SDA(D4)=%s  SCL(D5)=%s  (esperado: 1 e 1)\n",
                busSDA ? "1" : "0 <- PRESA EM GND", busSCL ? "1" : "0 <- PRESA EM GND");
  Serial.printf("  sem pull-up do ESP: SDA=%d SCL=%d  (0 aqui = falta resistor de pull-up externo)\n",
                busSDAnp, busSCLnp);
  Serial.printf("  tensao (ADC): SDA=%d mV  SCL=%d mV\n", busSDAmv, busSCLmv);
  Serial.printf("  cruzado: SCL forcado 0 -> SDA=%d mV %s | SDA forcado 0 -> SCL=%d mV %s\n",
                xSDAwhenSCL0, xSDAwhenSCL0 > 2500 ? "ok" : "<- CURTO/FUGA SDA-SCL",
                xSCLwhenSDA0, xSCLwhenSDA0 > 2500 ? "ok" : "<- CURTO/FUGA SDA-SCL");
  Serial.println("I2C scan:"); Serial.flush();
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    uint8_t e = Wire.endTransmission();
    if (e == 0) {
      Serial.printf("  0x%02X%s\n", a, a == MCP_ADDR ? "  <- MCP_ADDR" : "");
      found++;
    } else if (e != 2 && a == 1) {
      Serial.printf("  erro de barramento %u no 1o endereco (4/5 = timeout/linha presa) - scan abortado\n", e);
      busError = true;
      break;
    }
  }
  if (!found) Serial.println("  nenhum dispositivo! Confira SDA=D4, SCL=D5, VCC e GND do MCP");
  if (!found && !busError) {
    // Diagnostico: tenta com SDA/SCL trocados e clock lento
    struct { int sda, scl; uint32_t hz; const char *nome; } tent[] = {
      {PIN_SDA, PIN_SCL, 10000, "normal, 10 kHz"},
      {PIN_SCL, PIN_SDA, 100000, "SDA<->SCL trocados, 100 kHz"},
      {PIN_SCL, PIN_SDA, 10000, "SDA<->SCL trocados, 10 kHz"},
    };
    for (auto &t : tent) {
      Wire.end(); Wire.begin(t.sda, t.scl, t.hz); Wire.setTimeOut(20);
      int f = 0;
      for (uint8_t a = 1; a < 127; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) { Serial.printf("  [%s] achou 0x%02X\n", t.nome, a); f++; }
      }
      if (!f) Serial.printf("  [%s] nada\n", t.nome);
    }
    Wire.end(); Wire.begin(PIN_SDA, PIN_SCL, 100000); Wire.setTimeOut(20);
  }

  // 3) MCP23017: entradas + pull-up, e confere lendo de volta
  uint16_t dir = 0, pu = 0;
  if (mcpWrite(IODIRA, 0xFF, 0xFF) && mcpWrite(GPPUA, 0xFF, 0xFF) &&
      mcpRead(IODIRA, dir) && mcpRead(GPPUA, pu) && dir == 0xFFFF && pu == 0xFFFF)
    Serial.printf("MCP23017 0x%02X configurado (entradas + pull-up)\n", MCP_ADDR);
  else
    Serial.printf("MCP23017 NAO respondeu em 0x%02X (IODIR=0x%04X GPPU=0x%04X) - "
                  "se o scan mostrou outro endereco 0x20..0x27, ajuste MCP_ADDR em pins.h\n",
                  MCP_ADDR, dir, pu);

  Serial.println("Aperte as teclas...");
}

void setup() {
  Serial.begin(115200);
  // mede SDA/SCL antes de o Wire assumir os pinos
  pinMode(PIN_SDA, INPUT); pinMode(PIN_SCL, INPUT); delay(5);
  busSDAnp = digitalRead(PIN_SDA); busSCLnp = digitalRead(PIN_SCL);
  pinMode(PIN_SDA, INPUT_PULLUP); pinMode(PIN_SCL, INPUT_PULLUP); delay(5);
  busSDA = digitalRead(PIN_SDA); busSCL = digitalRead(PIN_SCL);
  busSDAmv = analogReadMilliVolts(PIN_SDA); busSCLmv = analogReadMilliVolts(PIN_SCL);
  // Teste cruzado: forca uma linha em 0 e mede a outra (deve continuar ~3 V se nao houver curto SDA-SCL)
  pinMode(PIN_SDA, INPUT_PULLUP); pinMode(PIN_SCL, OUTPUT); digitalWrite(PIN_SCL, LOW); delay(5);
  xSDAwhenSCL0 = analogReadMilliVolts(PIN_SDA);
  pinMode(PIN_SCL, INPUT_PULLUP); pinMode(PIN_SDA, OUTPUT); digitalWrite(PIN_SDA, LOW); delay(5);
  xSCLwhenSDA0 = analogReadMilliVolts(PIN_SCL);
  pinMode(PIN_SDA, INPUT_PULLUP); pinMode(PIN_SCL, INPUT_PULLUP);   // analogRead reconfigura o pino
  Wire.begin(PIN_SDA, PIN_SCL, 100000);   // 100 kHz durante o diagnostico
  Wire.setTimeOut(20);                    // ms - evita travar se o barramento estiver preso
  while (!Serial && millis() < 5000) delay(10);   // USB nativa: espera o monitor abrir a porta
  delay(200);
  report();
  // Buzzer
  beep(2000, 150);
  Serial.println("Beep enviado.");

  // Audio (Fase 2)
  if (audio::begin()) {
    Serial.println("Audio I2S ok. Tom de 1 kHz (2 s) e depois: f_ligada + 1273");
    audio::testTone(2000);
    audio::say("f_ligada");
    audio::sayNumber(1273);
  } else {
    Serial.println("Audio I2S FALHOU ao iniciar");
  }
  Serial.println("Comandos: numero (273, -5, 3,33) | nome de clipe | t = tom 60 s | s = parar | v0..v100 = volume");
}

// Le uma linha do monitor serial e executa (teste de audio sem teclado)
static void serialCommand() {
  static char line[24];
  static int len = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (len < (int)sizeof line - 1) line[len++] = ch; continue; }
    if (!len) continue;
    line[len] = 0; len = 0;
    char *end;
    if (!strcmp(line, "s")) { audio::stop(); Serial.println("> parado"); continue; }
    if (!strcmp(line, "t")) { audio::testTone(60000); Serial.println("> tom 1 kHz por 60 s (s = parar)"); continue; }
    if (line[0] == 'v' && isdigit((unsigned char)line[1])) {
      int v = atoi(line + 1); audio::setVolume(v); Serial.printf("> volume %d %%\n", v); continue;
    }
    for (char *p = line; *p; p++) if (*p == ',') *p = '.';
    if (strchr(line, '.')) {                                  // decimal -> centesimos (trunca)
      double d = strtod(line, &end);
      if (!*end) {
        long c = (long)(d * 100.0 + (d < 0 ? -0.5 : 0.5));
        Serial.printf("> resultado %ld centesimos: %s\n", c, audio::sayResult(c) ? "ok" : "FORA DO LIMITE");
        continue;
      }
    }
    long n = strtol(line, &end, 10);
    if (!*end) {
      uint32_t t0 = millis();
      bool ok = audio::sayNumber(n);
      Serial.printf("> numero %ld: %s\n", n, ok ? "ok" : "FORA DO LIMITE");
      if (ok) { while (audio::busy()) delay(5); Serial.printf("  (%lu ms falando)\n", millis() - t0); }
      continue;
    }
    Serial.printf("> clipe '%s'\n", line);
    audio::say(line);
  }
}

// Testador de continuidade: com pull-DOWN interno (~45k), a linha so fica em ~3 V se o
// pull-up de 4,7k do modulo estiver realmente ligado a ela. Quando as duas fecham, reconfigura o MCP.
static void contactTest() {
  Wire.end();
  pinMode(PIN_SDA, INPUT_PULLDOWN); pinMode(PIN_SCL, INPUT_PULLDOWN); delay(5);
  int sda = analogReadMilliVolts(PIN_SDA), scl = analogReadMilliVolts(PIN_SCL);
  static int lastState = -1;
  static uint32_t tLast = 0;
  int state = (sda > 2000) | (scl > 2000) << 1;
  if (state != lastState || millis() - tLast > 10000) {      // so imprime se mudar (ou a cada 10 s)
    lastState = state; tLast = millis();
    Serial.printf("contato: SDA %4d mV %-6s | SCL %4d mV %-6s\n",
                  sda, sda > 2000 ? "OK" : "ABERTO", scl, scl > 2000 ? "OK" : "ABERTO");
  }
  Wire.begin(PIN_SDA, PIN_SCL, 100000); Wire.setTimeOut(20);
  Wire.beginTransmission(MCP_ADDR);
  if (Wire.endTransmission() == 0 && mcpWrite(IODIRA, 0xFF, 0xFF) && mcpWrite(GPPUA, 0xFF, 0xFF))
    Serial.printf(">>> MCP23017 0x%02X RESPONDEU e foi configurado! Aperte as teclas...\n", MCP_ADDR);
  delay(500);
}

void loop() {
  static uint16_t stable = 0, prev = 0;
  static bool wasConn = true;
  static uint32_t tBeat = 0;
  bool conn = (bool)Serial;
  if (conn && !wasConn) { delay(200); report(); }   // monitor abriu depois do boot: repete o relatorio
  wasConn = conn;
  if (millis() - tBeat > 30000) { tBeat = millis(); Serial.printf("vivo %lus\n", millis() / 1000); }
  serialCommand();
  uint16_t now;
  if (!mcpReadKeys(now)) { contactTest(); return; }

  // Debounce: aceita o estado so apos 2 leituras iguais seguidas (~20 ms)
  if (now == prev && now != stable) {
    uint16_t pressed = now & ~stable, released = stable & ~now;
    for (int i = 0; i < 16; i++) {
      if (pressed & (1u << i))
        Serial.printf("tecla '%c'  (bit %2d = GP%c%d)\n", KEYMAP[i], i, i < 8 ? 'A' : 'B', i & 7);
      if (released & (1u << i))
        Serial.printf("      '%c' solta\n", KEYMAP[i]);
    }
    stable = now;
  }
  prev = now;
  delay(10);
}
