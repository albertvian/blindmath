#pragma once
// FASE 4 - Teclado de 16 teclas no MCP23017 (I2C, polling, sem INTA/INTB).
// Teclas ligam o pino ao GND -> pull-up interno do MCP, ativas em nivel baixo.

namespace keypad {

// Inicia o I2C e configura o MCP23017 (entradas + pull-up). false se o MCP nao responder
// (poll() continua tentando reconectar sozinho a cada 1 s).
bool begin();

// Chame a cada volta do loop(). Le o MCP a cada ~10 ms, com debounce (2 leituras iguais).
// Devolve true e o caractere em 'key' quando uma tecla acaba de ser APERTADA
// (segurar nao repete; soltar nao gera evento). Varias teclas juntas -> um evento por tecla.
bool poll(char &key);

// true se o MCP respondeu na ultima leitura.
bool online();

}  // namespace keypad
