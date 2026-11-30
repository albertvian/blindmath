#include "calc.h"

#include "numspeech.h"

namespace calc {
namespace {

const char *const DIGIT[10] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};

void add(Output &o, const char *clip) {
  if (o.n < OUT_MAX) o.clips[o.n++] = clip;
}

void addNumber(Output &o, long v) {
  int k = numspeech::numberToClips(v, o.clips + o.n, OUT_MAX - o.n);
  if (k > 0) o.n += k;
}

void addResult(Output &o, long centi) {
  int k = numspeech::resultToClips(centi, o.clips + o.n, OUT_MAX - o.n);
  if (k > 0) o.n += k;
}

const char *opClip(char op) {
  switch (op) {
    case '+': return "mais";
    case '-': return "menos";
    case '*': return "vezes";
    default:  return "dividido";
  }
}

bool isOp(char k) { return k == '+' || k == '-' || k == '*' || k == '/'; }

}  // namespace

void Calculator::begin(Output &out) {
  out.clear();
  add(out, "f_ligada");
  toNum1(out);
}

void Calculator::toNum1(Output &out) {
  st_ = State::Num1;
  in_.reset();
  v1_ = 0;
  op_ = 0;
  add(out, "f_primeiro");
}

void Calculator::press(char key, Output &out) {
  out.clear();
  if (key == 'C') {                                  // Limpar: vale em qualquer estado
    add(out, "f_limpo");
    toNum1(out);
    return;
  }
  if (st_ == State::Op) {
    if (isOp(key)) {
      op_ = key;
      add(out, opClip(key));
      add(out, "f_segundo");
      st_ = State::Num2;
      in_.reset();
    } else {                                         // digito ou '=': repete a pergunta
      out.error = key != '=';
      add(out, "f_operacao");
    }
    return;
  }
  numberKey(key, out);
}

void Calculator::numberKey(char key, Output &out) {
  const char *prompt = st_ == State::Num1 ? "f_primeiro" : "f_segundo";

  if (key >= '0' && key <= '9') {
    long v = in_.value * 10 + (key - '0');
    if (v > LIMIT) {                                 // passou de 1000: descarta e repete
      out.error = true;
      add(out, "f_limite");
      add(out, prompt);
      in_.reset();
      return;
    }
    in_.value = v;
    in_.hasDigit = true;
    add(out, DIGIT[key - '0']);
    return;
  }
  if (st_ == State::Num1 && in_.hasDigit && isOp(key)) {   // operador confirma o 1o numero
    v1_ = in_.signedValue();
    op_ = key;
    addNumber(out, v1_);
    add(out, opClip(key));
    add(out, "f_segundo");
    st_ = State::Num2;
    in_.reset();
    return;
  }
  if (key == '-' && !in_.hasDigit && !in_.negative) {   // sinal so antes do 1o digito
    in_.negative = true;
    add(out, "menos");
    return;
  }
  if (key == '=') {
    if (!in_.hasDigit) {                             // nada digitado: repete a pergunta
      add(out, prompt);
      return;
    }
    if (st_ == State::Num1) {
      v1_ = in_.signedValue();
      addNumber(out, v1_);
      add(out, "f_operacao");
      st_ = State::Op;
      in_.reset();
    } else {
      finish(out);
    }
    return;
  }
  out.error = true;                                  // operador fora de hora, 2o '-', etc.
}

void Calculator::finish(Output &out) {
  long v2 = in_.signedValue();
  if (op_ == '/' && v2 == 0) {
    out.error = true;
    add(out, "f_div0");
    toNum1(out);
    return;
  }
  long centi;
  switch (op_) {
    case '+': centi = (v1_ + v2) * 100; break;
    case '-': centi = (v1_ - v2) * 100; break;
    case '*': centi = v1_ * v2 * 100; break;
    default:  centi = v1_ * 100 / v2; break;         // 2 casas, truncado em direcao a zero
  }
  addNumber(out, v1_);
  add(out, opClip(op_));
  addNumber(out, v2);
  add(out, "igual");
  addResult(out, centi);
  toNum1(out);
}

}  // namespace calc
