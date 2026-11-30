#!/usr/bin/env python3
"""Gera data/*.wav (16 kHz, mono, 16 bit) a partir do Google TTS (gTTS).

Uso:  pip install gTTS   (e ter o ffmpeg no PATH)
      python tools/gerar_audios.py            # baixa o que falta e converte
      python tools/gerar_audios.py --force    # refaz tudo

Os MP3 originais ficam em tools/mp3/ (cache). O firmware le /<nome>.wav do LittleFS.
Obs: WAV em vez de MP3 porque concatenar MP3 gera falhas (frames/ID3) e exige decoder.
"""
import pathlib
import subprocess
import sys

from gtts import gTTS

ROOT = pathlib.Path(__file__).resolve().parent.parent
MP3, OUT = ROOT / "tools" / "mp3", ROOT / "data"
MP3.mkdir(parents=True, exist_ok=True)
OUT.mkdir(exist_ok=True)

CLIPS = {}
for i, t in enumerate(("zero um dois três quatro cinco seis sete oito nove dez onze doze treze "
                       "catorze quinze dezesseis dezessete dezoito dezenove").split()):
    CLIPS[str(i)] = t
for n, t in zip(range(20, 100, 10),
                "vinte trinta quarenta cinquenta sessenta setenta oitenta noventa".split()):
    CLIPS[str(n)] = t
CLIPS["100"] = "cem"          # 100 exato
CLIPS["cento"] = "cento"      # 101..199
for n, t in zip(range(200, 1000, 100),
                ("duzentos trezentos quatrocentos quinhentos seiscentos "
                 "setecentos oitocentos novecentos").split()):
    CLIPS[str(n)] = t
CLIPS.update({
    "1000": "mil", "milhao": "milhão",
    "e": "e", "menos": "menos", "mais": "mais", "vezes": "vezes",
    "dividido": "dividido por", "igual": "é igual a", "virgula": "vírgula",
    # frases fixas
    "f_ligada": "BlindMath ligada!",
    "f_primeiro": "Digite o primeiro número",
    "f_segundo": "Digite o segundo número",
    "f_operacao": "Selecione a operação",
    "f_limite": "Valor fora do limite. Use de menos mil a mil",
    "f_div0": "Não é possível dividir por zero",
    "f_limpo": "Limpo",
})

# Corta silencio no inicio/fim (para a concatenacao soar natural) e normaliza volume.
FILTER = ("silenceremove=start_periods=1:start_threshold=-50dB:start_silence=0.02,areverse,"
          "silenceremove=start_periods=1:start_threshold=-50dB:start_silence=0.02,areverse,"
          "loudnorm=I=-16:TP=-1.5:LRA=11")

force = "--force" in sys.argv
total = 0
for name, text in CLIPS.items():
    mp3, wav = MP3 / f"{name}.mp3", OUT / f"{name}.wav"
    if force or not mp3.exists():
        print(f"TTS  {name:10s} <- {text!r}")
        gTTS(text, lang="pt", tld="com.br").save(str(mp3))
    if force or not wav.exists():
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", str(mp3), "-af", FILTER,
                        "-ar", "16000", "-ac", "1", "-c:a", "pcm_s16le", str(wav)], check=True)
    total += wav.stat().st_size

print(f"\n{len(CLIPS)} clipes, {total / 1024:.0f} KB (limite da particao: ~6000 KB)")
