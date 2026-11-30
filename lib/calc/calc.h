#pragma once
// FASE 5 - Maquina de estados da calculadora (PLANO.md secao 3). Logica pura, sem Arduino:
// recebe teclas e devolve os clipes a falar. Quem chama deve interromper a fala atual
// (audio::stop) antes de falar a nova saida, e tocar o beep de erro quando out.error.
//
// Teclas: '0'..'9', '+', '-', '*', '/', '=', 'C' (Limpar).

namespace calc {

constexpr long LIMIT = 1000;       // entradas em [-1000, 1000]
constexpr int OUT_MAX = 48;        // pior caso: V1 op V2 igual R(decimal) + f_primeiro

enum class State { Num1, Op, Num2 };

struct Output {
  const char *clips[OUT_MAX];
  int n = 0;
  bool error = false;              // tecla invalida / limite / divisao por zero
  void clear() { n = 0; error = false; }
};

class Calculator {
 public:
  // Estado inicial (boot): fala "BlindMath ligada!" + "Digite o primeiro numero".
  void begin(Output &out);
  // Processa uma tecla.
  void press(char key, Output &out);

  State state() const { return st_; }
  long value1() const { return v1_; }

 private:
  struct Entry {
    long value = 0;
    bool negative = false;
    bool hasDigit = false;
    void reset() { value = 0; negative = false; hasDigit = false; }
    long signedValue() const { return negative ? -value : value; }
  };

  void toNum1(Output &out);                       // limpa tudo e pergunta o 1o numero
  void numberKey(char key, Output &out);          // tecla em Num1/Num2
  void finish(Output &out);                       // '=' em Num2: calcula e fala

  State st_ = State::Num1;
  Entry in_;
  long v1_ = 0;
  char op_ = 0;
};

}  // namespace calc
