#include "numspeech.h"

namespace numspeech {
namespace {

const char *const UNITS[20] = {"0",  "1",  "2",  "3",  "4",  "5",  "6",  "7",  "8",  "9",
                               "10", "11", "12", "13", "14", "15", "16", "17", "18", "19"};
const char *const TENS[10] = {nullptr, nullptr, "20", "30", "40", "50", "60", "70", "80", "90"};
const char *const HUNDREDS[10] = {nullptr, "cento", "200", "300", "400",
                                  "500",   "600",   "700", "800", "900"};

struct Out {
  const char **buf;
  int max, n;
  bool ok;
  void add(const char *c) {
    if (n < max) buf[n++] = c;
    else ok = false;
  }
};

// 1..99
void below100(int v, Out &o) {
  if (v < 20) { o.add(UNITS[v]); return; }
  o.add(TENS[v / 10]);
  if (v % 10) { o.add("e"); o.add(UNITS[v % 10]); }
}

// 1..999  ("cem" so quando e exatamente 100; 101..199 = "cento e ...")
void below1000(int v, Out &o) {
  if (v == 100) { o.add("100"); return; }
  if (v >= 100) {
    o.add(HUNDREDS[v / 100]);
    if (v % 100) o.add("e");
  }
  if (v % 100) below100(v % 100, o);
}

// 0..1.000.000
void positive(long v, Out &o) {
  if (v == 0) { o.add("0"); return; }
  if (v == 1000000L) { o.add("1"); o.add("milhao"); return; }
  int thousands = (int)(v / 1000), rest = (int)(v % 1000);
  if (thousands) {
    if (thousands > 1) below1000(thousands, o);   // "mil", nunca "um mil"
    o.add("1000");
    // "e" depois do mil so quando o resto e < 100 ou centena redonda:
    // "mil e cinquenta", "mil e cem", "dois mil e trezentos", mas "mil duzentos e trinta"
    if (rest && (rest < 100 || rest % 100 == 0)) o.add("e");
  }
  if (rest) below1000(rest, o);
}

}  // namespace

int numberToClips(long n, const char **out, int max) {
  if (n < -MAX_ABS || n > MAX_ABS) return -1;
  Out o{out, max, 0, true};
  if (n < 0) o.add("menos");
  positive(n < 0 ? -n : n, o);
  return o.ok ? o.n : -1;
}

int resultToClips(long centi, const char **out, int max) {
  long a = centi < 0 ? -centi : centi;
  long ip = a / 100;
  int frac = (int)(a % 100);
  if (ip > MAX_ABS || (ip == MAX_ABS && frac)) return -1;
  Out o{out, max, 0, true};
  if (centi < 0) o.add("menos");
  positive(ip, o);
  if (frac) {
    o.add("virgula");
    if (frac % 10 == 0) o.add(UNITS[frac / 10]);         // ,50 -> "cinco"
    else if (frac < 10) { o.add("0"); o.add(UNITS[frac]); }  // ,05 -> "zero cinco"
    else below100(frac, o);                               // ,33 -> "trinta e tres"
  }
  return o.ok ? o.n : -1;
}

}  // namespace numspeech
