#include "keypad.h"

#include <Arduino.h>
#include <Wire.h>

#include "pins.h"

namespace keypad {
namespace {

constexpr uint8_t IODIRA = 0x00, GPPUA = 0x0C, GPIOA = 0x12;
constexpr uint32_t SCAN_MS = 10, RETRY_MS = 1000;

bool isOnline = false;
uint16_t stable = 0, prev = 0, queued = 0;   // bit = 1 -> tecla apertada
uint32_t tScan = 0, tRetry = 0;

bool write16(uint8_t reg, uint8_t a, uint8_t b) {
  Wire.beginTransmission(MCP_ADDR);
  Wire.write(reg); Wire.write(a); Wire.write(b);   // BANK=0: A e B em sequencia
  return Wire.endTransmission() == 0;
}

bool read16(uint8_t reg, uint16_t &v) {
  Wire.beginTransmission(MCP_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MCP_ADDR, 2) != 2) return false;
  uint8_t a = Wire.read(), b = Wire.read();
  v = (uint16_t)b << 8 | a;
  return true;
}

bool configure() {
  uint16_t dir = 0, pu = 0;
  isOnline = write16(IODIRA, 0xFF, 0xFF) && write16(GPPUA, 0xFF, 0xFF) &&
             read16(IODIRA, dir) && read16(GPPUA, pu) && dir == 0xFFFF && pu == 0xFFFF;
  if (isOnline) {
    // Teclas ja apertadas na (re)conexao nao viram evento
    uint16_t raw;
    if (read16(GPIOA, raw)) stable = prev = (uint16_t)~raw;
  }
  return isOnline;
}

}  // namespace

bool begin() {
  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  Wire.setTimeOut(20);              // ms: nao trava se o barramento falhar
  tRetry = millis();
  return configure();
}

bool poll(char &key) {
  // Entrega eventos pendentes (varias teclas no mesmo instante) um por chamada
  if (queued) {
    int i = __builtin_ctz(queued);
    queued &= queued - 1;
    key = KEYMAP[i];
    return true;
  }
  uint32_t now = millis();
  if (!isOnline) {
    if (now - tRetry >= RETRY_MS) { tRetry = now; configure(); }
    return false;
  }
  if (now - tScan < SCAN_MS) return false;
  tScan = now;

  uint16_t raw;
  if (!read16(GPIOA, raw)) { isOnline = false; tRetry = now; return false; }
  uint16_t cur = ~raw;
  if (cur == prev && cur != stable) {   // debounce: 2 leituras iguais seguidas
    queued = cur & ~stable;             // so as que acabaram de ser apertadas
    stable = cur;
  }
  prev = cur;
  return queued ? poll(key) : false;
}

bool online() { return isOnline; }

}  // namespace keypad
