#pragma once
// Mapeado a partir de kicada.kicad_sch (XIAO ESP32-S3-DIP, MAX98357A, MCP23017, Q1/BZ1)
#include <Arduino.h>

// --- XIAO ESP32-S3 ---------------------------------------------------------
constexpr int PIN_I2S_LRCK = 1;   // D0 -> MAX98357A LRC
constexpr int PIN_I2S_BCLK = 2;   // D1 -> MAX98357A BCLK
constexpr int PIN_I2S_DIN  = 3;   // D2 -> MAX98357A DIN
constexpr int PIN_BUZZER   = 4;   // D3 -> R1 10k -> base do Q1 (PN2222A) -> buzzer
constexpr int PIN_SDA      = 5;   // D4 -> MCP23017 SDA
constexpr int PIN_SCL      = 6;   // D5 -> MCP23017 SCL

// --- MCP23017 --------------------------------------------------------------
constexpr uint8_t MCP_ADDR = 0x20;  // A0..A2 em GND (CONFIRMAR com o scanner I2C)

// Botoes ligam o pino ao GND -> pull-up interno do MCP, ativo em nivel BAIXO.
// bit 0..7 = GPA0..GPA7 | bit 8..15 = GPB0..GPB7
// Derivado da netlist do KiCad + pinagem do modulo CJMCU-2317 (fileira longa:
// PA7..PA0,GND,VCC | PB0..PB7,GND,VCC). Na placa o modulo fica "de cabeca para baixo":
//   J3 pinos 1..10 = VCC,GND,PA0..PA7   (BT1,BT2,BT3,BT*,BT0,BTC,BT=,BT/)
//   J2 pinos 1..10 = VCC,GND,PB7..PB0   (BT+,BT9,BT8,BT7,BT4,BT5,BT-,BT6)
// SE alguma tecla sair trocada no smoke test, ajuste SOMENTE esta tabela.
constexpr char KEYMAP[16] = {
  /*GPA0*/ '1', /*GPA1*/ '2', /*GPA2*/ '3', /*GPA3*/ '*',
  /*GPA4*/ '0', /*GPA5*/ 'C', /*GPA6*/ '=', /*GPA7*/ '/',
  /*GPB0*/ '6', /*GPB1*/ '-', /*GPB2*/ '5', /*GPB3*/ '4',
  /*GPB4*/ '7', /*GPB5*/ '8', /*GPB6*/ '9', /*GPB7*/ '+',
};
// C = Limpar, = = Confirmar
