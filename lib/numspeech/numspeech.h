#pragma once
// FASE 3 - Numero -> lista de clipes de audio (pt-BR). Logica pura, sem Arduino.
// Cada clipe e o nome de um arquivo /<nome>.wav gerado por tools/gerar_audios.py:
//   "0".."19", "20".."90", "100" (cem), "cento", "200".."900", "1000" (mil), "milhao",
//   "e", "menos", "virgula".

namespace numspeech {

constexpr long MAX_ABS = 1000000L;   // maior |resultado| possivel: 1000 x 1000
constexpr int  MAX_CLIPS = 24;       // folga para o pior caso (ex.: -999.999,99)

// Monta os clipes de um inteiro em [-1.000.000, 1.000.000].
// Retorna quantos clipes escreveu em out, ou -1 se n estiver fora do limite ou nao couber em max.
//   273  -> "200" "e" "70" "e" "3"         (duzentos e setenta e tres)
//   1250 -> "1000" "200" "e" "50"          (mil duzentos e cinquenta)
//   -5   -> "menos" "5"
int numberToClips(long n, const char **out, int max);

// Monta os clipes de um resultado com 2 casas decimais, dado em centesimos (valor x 100).
// Zeros a direita da parte decimal sao omitidos; parte decimal nula nao e falada.
//   333  -> "3" "virgula" "30" "e" "3"     (tres virgula trinta e tres)
//   5    -> "0" "virgula" "0" "5"          (zero virgula zero cinco)
//   250  -> "2" "virgula" "5"              (dois virgula cinco)
//   -50  -> "menos" "0" "virgula" "5"
int resultToClips(long centi, const char **out, int max);

}  // namespace numspeech
