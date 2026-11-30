// FASE 3 - testes de numspeech (Unity).
//   Na placa: pio test -e seeed_xiao_esp32s3 -f test_numspeech
//   No PC:    pio test -e native -f test_numspeech   (precisa de gcc/MinGW no PATH)
#include <string.h>
#include <unity.h>
#include "numspeech.h"

using namespace numspeech;

static char got[256];

static const char *joined(int n, const char **c) {
  got[0] = 0;
  if (n < 0) { strcpy(got, "<erro>"); return got; }
  for (int i = 0; i < n; i++) {
    if (i) strcat(got, " ");
    strcat(got, c[i]);
  }
  return got;
}

static const char *num(long v) {
  const char *c[MAX_CLIPS];
  return joined(numberToClips(v, c, MAX_CLIPS), c);
}

static const char *res(long centi) {
  const char *c[MAX_CLIPS];
  return joined(resultToClips(centi, c, MAX_CLIPS), c);
}

void setUp() {}
void tearDown() {}

void test_unidades_e_dezenas() {
  TEST_ASSERT_EQUAL_STRING("0", num(0));
  TEST_ASSERT_EQUAL_STRING("7", num(7));
  TEST_ASSERT_EQUAL_STRING("10", num(10));
  TEST_ASSERT_EQUAL_STRING("15", num(15));
  TEST_ASSERT_EQUAL_STRING("20", num(20));
  TEST_ASSERT_EQUAL_STRING("20 e 1", num(21));
  TEST_ASSERT_EQUAL_STRING("90 e 9", num(99));
}

void test_centenas() {
  TEST_ASSERT_EQUAL_STRING("100", num(100));                // cem
  TEST_ASSERT_EQUAL_STRING("cento e 1", num(101));
  TEST_ASSERT_EQUAL_STRING("cento e 10", num(110));
  TEST_ASSERT_EQUAL_STRING("200", num(200));
  TEST_ASSERT_EQUAL_STRING("200 e 70 e 3", num(273));
  TEST_ASSERT_EQUAL_STRING("900 e 90 e 9", num(999));
}

void test_milhares() {
  TEST_ASSERT_EQUAL_STRING("1000", num(1000));                    // mil
  TEST_ASSERT_EQUAL_STRING("1000 e 100", num(1100));              // mil e cem
  TEST_ASSERT_EQUAL_STRING("1000 e 50", num(1050));               // mil e cinquenta
  TEST_ASSERT_EQUAL_STRING("1000 e 1", num(1001));
  TEST_ASSERT_EQUAL_STRING("1000 200 e 50", num(1250));           // mil duzentos e cinquenta
  TEST_ASSERT_EQUAL_STRING("1000 900 e 90 e 8", num(1998));
  TEST_ASSERT_EQUAL_STRING("2 1000", num(2000));                  // dois mil
  TEST_ASSERT_EQUAL_STRING("2 1000 e 300", num(2300));            // dois mil e trezentos
  TEST_ASSERT_EQUAL_STRING("100 1000", num(100000));              // cem mil
  TEST_ASSERT_EQUAL_STRING("cento e 1 1000", num(101000));        // cento e um mil
  TEST_ASSERT_EQUAL_STRING("900 e 90 e 8 1000 e 1", num(998001)); // ...oito mil e um
  TEST_ASSERT_EQUAL_STRING("900 e 90 e 9 1000 900 e 90 e 9", num(999999));
}

void test_milhao_e_negativos() {
  TEST_ASSERT_EQUAL_STRING("1 milhao", num(1000000));
  TEST_ASSERT_EQUAL_STRING("menos 5", num(-5));
  TEST_ASSERT_EQUAL_STRING("menos 1000", num(-1000));
  TEST_ASSERT_EQUAL_STRING("menos 1 milhao", num(-1000000));
}

void test_limites() {
  const char *c[MAX_CLIPS];
  TEST_ASSERT_EQUAL_INT(-1, numberToClips(1000001, c, MAX_CLIPS));
  TEST_ASSERT_EQUAL_INT(-1, numberToClips(-1000001, c, MAX_CLIPS));
  TEST_ASSERT_EQUAL_INT(-1, numberToClips(273, c, 3));          // buffer pequeno demais
  TEST_ASSERT_EQUAL_INT(5, numberToClips(273, c, 5));           // cabe exatamente
}

void test_decimais() {
  TEST_ASSERT_EQUAL_STRING("3 virgula 30 e 3", res(333));       // 10 / 3
  TEST_ASSERT_EQUAL_STRING("0 virgula 0 5", res(5));            // 0,05
  TEST_ASSERT_EQUAL_STRING("2 virgula 5", res(250));            // 2,50 -> dois virgula cinco
  TEST_ASSERT_EQUAL_STRING("7", res(700));                      // exato: sem virgula
  TEST_ASSERT_EQUAL_STRING("menos 0 virgula 5", res(-50));
  TEST_ASSERT_EQUAL_STRING("menos 3 virgula 30 e 3", res(-333));
  TEST_ASSERT_EQUAL_STRING("<erro>", res(100000001));           // 1.000.000,01 fora do limite
}

int runAll() {
  UNITY_BEGIN();
  RUN_TEST(test_unidades_e_dezenas);
  RUN_TEST(test_centenas);
  RUN_TEST(test_milhares);
  RUN_TEST(test_milhao_e_negativos);
  RUN_TEST(test_limites);
  RUN_TEST(test_decimais);
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
  delay(2000);   // USB nativa: da tempo do PC reabrir a porta serial
  runAll();
}
void loop() {}
#else
int main() { return runAll(); }
#endif
