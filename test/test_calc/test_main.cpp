// FASE 5 - testes da maquina de estados (Unity).
//   Na placa: pio test -e seeed_xiao_esp32s3 -f test_calc
//   No PC:    pio test -e native -f test_calc   (precisa de gcc no PATH)
#include <string.h>
#include <unity.h>
#include "calc.h"

using namespace calc;

static Calculator c;
static Output o;
static char got[1024];

// Liga a calculadora e aperta as teclas da sequencia; devolve so o que foi falado
// na ULTIMA tecla ("!" no inicio = sinalizou erro).
static const char *last(const char *keys) {
  c.begin(o);
  for (const char *k = keys; *k; k++) c.press(*k, o);
  got[0] = 0;
  if (o.error) strcat(got, "!");
  for (int i = 0; i < o.n; i++) {
    if (got[0]) strcat(got, " ");
    strcat(got, o.clips[i]);
  }
  return got;
}

void setUp() {}
void tearDown() {}

void test_boot() {
  c.begin(o);
  TEST_ASSERT_EQUAL_INT(2, o.n);
  TEST_ASSERT_EQUAL_STRING("f_ligada", o.clips[0]);
  TEST_ASSERT_EQUAL_STRING("f_primeiro", o.clips[1]);
  TEST_ASSERT_TRUE(c.state() == State::Num1);
}

void test_digitos_falam_o_digito() {
  TEST_ASSERT_EQUAL_STRING("7", last("7"));
  TEST_ASSERT_EQUAL_STRING("3", last("123"));
  TEST_ASSERT_EQUAL_STRING("0", last("0"));
}

void test_primeiro_numero_e_operacao() {
  TEST_ASSERT_EQUAL_STRING("200 e 70 e 3 f_operacao", last("273="));
  TEST_ASSERT_TRUE(c.state() == State::Op);
  TEST_ASSERT_EQUAL_INT(273, c.value1());
  TEST_ASSERT_EQUAL_STRING("mais f_segundo", last("5=+"));
  TEST_ASSERT_TRUE(c.state() == State::Num2);
  TEST_ASSERT_EQUAL_STRING("menos f_segundo", last("5=-"));    // '-' em Op = subtracao
}

void test_contas_inteiras() {
  TEST_ASSERT_EQUAL_STRING("2 mais 3 igual 5 f_primeiro", last("2=+3="));
  TEST_ASSERT_EQUAL_STRING("menos 1000 mais 1000 igual 0 f_primeiro", last("-1000=+1000="));
  TEST_ASSERT_EQUAL_STRING("900 e 90 e 9 vezes 900 e 90 e 9 igual 900 e 90 e 8 1000 e 1 f_primeiro",
                           last("999=*999="));
  TEST_ASSERT_EQUAL_STRING("menos 5 vezes menos 5 igual 20 e 5 f_primeiro", last("-5=*-5="));
  TEST_ASSERT_EQUAL_STRING("1000 vezes 1000 igual 1 milhao f_primeiro", last("1000=*1000="));
  TEST_ASSERT_EQUAL_STRING("3 menos 10 igual menos 7 f_primeiro", last("3=-10="));
  TEST_ASSERT_TRUE(c.state() == State::Num1);                  // volta ao inicio
}

void test_divisao() {
  TEST_ASSERT_EQUAL_STRING("10 dividido 3 igual 3 virgula 30 e 3 f_primeiro", last("10=/3="));
  TEST_ASSERT_EQUAL_STRING("10 dividido 2 igual 5 f_primeiro", last("10=/2="));
  TEST_ASSERT_EQUAL_STRING("1 dividido 20 igual 0 virgula 0 5 f_primeiro", last("1=/20="));
  TEST_ASSERT_EQUAL_STRING("menos 10 dividido 4 igual menos 2 virgula 5 f_primeiro", last("-10=/4="));
  TEST_ASSERT_EQUAL_STRING("1 dividido 300 igual 0 f_primeiro", last("1=/300="));   // 0,0033 -> 0
}

void test_divisao_por_zero() {
  TEST_ASSERT_EQUAL_STRING("! f_div0 f_primeiro", last("7=/0="));
  TEST_ASSERT_TRUE(c.state() == State::Num1);
}

void test_limite() {
  TEST_ASSERT_EQUAL_STRING("! f_limite f_primeiro", last("1001"));
  TEST_ASSERT_EQUAL_STRING("! f_limite f_primeiro", last("-1001"));
  TEST_ASSERT_EQUAL_STRING("0", last("1000"));                  // 1000 ainda vale
  // descarta e deixa digitar de novo:
  TEST_ASSERT_EQUAL_STRING("5 f_operacao", last("1001" "5="));
  TEST_ASSERT_EQUAL_STRING("! f_limite f_segundo", last("2=+5000"));
}

void test_limpar_em_cada_etapa() {
  TEST_ASSERT_EQUAL_STRING("f_limpo f_primeiro", last("C"));
  TEST_ASSERT_EQUAL_STRING("f_limpo f_primeiro", last("12C"));
  TEST_ASSERT_EQUAL_STRING("f_limpo f_primeiro", last("12=C"));
  TEST_ASSERT_EQUAL_STRING("f_limpo f_primeiro", last("12=+4C"));
  TEST_ASSERT_TRUE(c.state() == State::Num1);
  TEST_ASSERT_EQUAL_STRING("1 mais 2 igual 3 f_primeiro", last("9=*C1=+2="));   // conta nova depois do C
}

void test_igual_sem_numero() {
  TEST_ASSERT_EQUAL_STRING("f_primeiro", last("="));
  TEST_ASSERT_EQUAL_STRING("f_primeiro", last("-="));           // so o sinal
  TEST_ASSERT_EQUAL_STRING("f_segundo", last("4=+="));
  TEST_ASSERT_EQUAL_STRING("f_operacao", last("4=="));          // '=' na escolha da operacao
}

void test_operador_confirma_primeiro_numero() {
  TEST_ASSERT_EQUAL_STRING("200 e 70 e 3 mais f_segundo", last("273+"));
  TEST_ASSERT_TRUE(c.state() == State::Num2);
  TEST_ASSERT_EQUAL_INT(273, c.value1());
  TEST_ASSERT_EQUAL_STRING("5 menos f_segundo", last("5-"));              // '-' depois de digito = subtracao
  TEST_ASSERT_EQUAL_STRING("2 mais 3 igual 5 f_primeiro", last("2+3="));
  TEST_ASSERT_EQUAL_STRING("10 dividido 3 igual 3 virgula 30 e 3 f_primeiro", last("10/3="));
  TEST_ASSERT_EQUAL_STRING("menos 5 vezes menos 5 igual 20 e 5 f_primeiro", last("-5*-5="));
  TEST_ASSERT_EQUAL_STRING("3 menos menos 2 igual 5 f_primeiro", last("3--2="));  // 2o '-' = sinal do 2o numero
  TEST_ASSERT_EQUAL_STRING("! f_div0 f_primeiro", last("7/0="));
  TEST_ASSERT_EQUAL_STRING("f_limpo f_primeiro", last("4*C"));
}

void test_teclas_fora_de_hora() {
  TEST_ASSERT_EQUAL_STRING("!", last("+"));                     // operador sem numero
  TEST_ASSERT_EQUAL_STRING("!", last("-+"));                    // so o sinal + operador
  TEST_ASSERT_EQUAL_STRING("!", last("2+3+"));                  // operador durante o 2o numero
  TEST_ASSERT_EQUAL_STRING("!", last("2+3-"));                  // '-' depois de digito no 2o numero
  TEST_ASSERT_EQUAL_STRING("!", last("--"));                    // segundo sinal
  TEST_ASSERT_EQUAL_STRING("! f_operacao", last("5=7"));        // digito na escolha da operacao
  TEST_ASSERT_EQUAL_STRING("0 f_operacao", last("-0="));       // "-0" vira 0
}

int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_boot);
  RUN_TEST(test_digitos_falam_o_digito);
  RUN_TEST(test_primeiro_numero_e_operacao);
  RUN_TEST(test_contas_inteiras);
  RUN_TEST(test_divisao);
  RUN_TEST(test_divisao_por_zero);
  RUN_TEST(test_limite);
  RUN_TEST(test_limpar_em_cada_etapa);
  RUN_TEST(test_igual_sem_numero);
  RUN_TEST(test_operador_confirma_primeiro_numero);
  RUN_TEST(test_teclas_fora_de_hora);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
  delay(2000);
  runAll();
}
void loop() {}
#else
int main() { return runAll(); }
#endif
