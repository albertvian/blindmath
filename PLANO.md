# BlindMath — Plano de implementação

> **Este arquivo é a fonte de verdade do projeto.** Se a conversa acabar (tokens/contexto), abra um chat novo, anexe **só este arquivo** (+ o arquivo da fase atual, se precisar) e use o *Prompt de retomada* no fim.

## STATUS (atualize ao fim de cada fase)

| Fase | Descrição | Status |
|---|---|---|
| 0 | Esqueleto PlatformIO + mapa de hardware + smoke test | ✅ entregue (testar na placa) |
| 1 | Geração dos áudios (gTTS → WAV) + upload LittleFS | ⬜ |
| 2 | Player I2S (MAX98357A) com fila de clipes | ⬜ |
| 3 | Número → lista de clipes (lógica pura + testes no PC) | ⬜ |
| 4 | Teclado MCP23017 (debounce, eventos) | ⬜ |
| 5 | Máquina de estados da calculadora | ⬜ |
| 6 | Erros, buzzer, polimento (interromper fala, volume) | ⬜ |
| 7 | Checklist de aceitação | ⬜ |

**Fase atual:** 0 · **Último commit/tag:** —

---

## 1. Mapa de hardware (extraído do KiCad)

| Função | XIAO ESP32-S3 | GPIO | Destino |
|---|---|---|---|
| I2S LRC | D0 | 1 | MAX98357A LRC |
| I2S BCLK | D1 | 2 | MAX98357A BCLK |
| I2S DIN | D2 | 3 | MAX98357A DIN |
| Buzzer | D3 | 4 | R1 10 kΩ → base Q1 (PN2222A) → buzzer |
| I2C SDA | D4 | 5 | MCP23017 SDA |
| I2C SCL | D5 | 6 | MCP23017 SCL |

**Teclas** (16, todas ligadas ao GND → pull-up interno do MCP, ativas em nível baixo; INTA/INTB não ligados → usar *polling*):

| GPA0 | GPA1 | GPA2 | GPA3 | GPA4 | GPA5 | GPA6 | GPA7 |
|---|---|---|---|---|---|---|---|
| `+` | `9` | `8` | `7` | `4` | `5` | `6` | `-` |

| GPB0 | GPB1 | GPB2 | GPB3 | GPB4 | GPB5 | GPB6 | GPB7 |
|---|---|---|---|---|---|---|---|
| `/` | `=` | `C` (Limpar) | `0` | `*` | `3` | `2` | `1` |

Tudo isso está em `include/pins.h` (tabela `KEYMAP`).

### ⚠️ Pontos de atenção (verificar na bancada)
1. **Ordem dos pinos J2/J3 → GPA/GPB foi deduzida** da silkscreen do módulo (PA7…PA0 / PB0…PB7). O smoke test da Fase 0 imprime a tecla + bit; se algo vier trocado, corrija só o `KEYMAP`.
2. **Endereço I2C:** assumido `0x20` (A0–A2 em GND). O scanner da Fase 0 confirma.
3. **MAX98357A em 3,3 V** → volume baixo. Se faltar volume, alimente o Vin pelo 5 V (VBUS). `GAIN` está no GND (≈12 dB) e `SD` flutuando (mistura L+R ÷ 2, ok para mono).
4. **Buzzer “psv” (passivo)** → precisa de onda (usamos `ledcWriteTone`), não de nível DC. Se for do tipo magnético (bobina), adicione diodo de roda-livre em paralelo.
5. **PN2222A**: pinagem EBC no esquema; confira com o seu encapsulamento TO-92.

---

## 2. Decisões de projeto

| Tema | Decisão | Motivo |
|---|---|---|
| Formato do áudio | **WAV 16 kHz, mono, 16 bit** (gerado do MP3 do gTTS com `ffmpeg`) | Concatenar MP3 gera estalos/lacunas (frames, ID3) e exige decoder. WAV é só `read()` → I2S, sem lacunas. ~55 clipes ≈ 1,5 MB (partição tem ~6 MB). Dá para voltar a MP3 depois, se quiser. |
| Armazenamento | LittleFS em partição própria (`partitions.csv`: app 2 MB + 6 MB dados), `pio run -t uploadfs` | Flash de 8 MB |
| Plataforma | `espressif32@~6.9.0` (Arduino core 2.0.x) + driver I2S legado | Estável, API simples |
| Teclado | MCP23017 lido por *polling* a ~100 Hz, debounce por software (2 leituras iguais), driver próprio sobre `Wire` | Sem dependências, INT não ligado |
| Fala | Fila de clipes tocada por uma task FreeRTOS; **apertar uma tecla interrompe a fala atual** | Essencial para usabilidade de quem usa leitor de voz |
| Sinal negativo | Tecla `-` **antes do primeiro dígito** = número negativo. Na etapa “Selecione a operação”, `-` = subtração | Só existe uma tecla `-` |
| Entrada | Até 4 dígitos + sinal; se passar de 1000 → “fora do limite”, descarta a entrada e repete a pergunta | Escopo −1000…1000 |
| Erros | Divisão por zero → fala o erro e volta ao item 3 (como `Limpar`) | Pedido do fluxo |
| Vocabulário (~55 clipes) | `0–19`, `20…90`, `100`(cem), `cento`, `200…900`, `1000`(mil), `milhao`, `e`, `menos`, `mais`, `vezes`, `dividido`, `igual`, `virgula` + frases `f_*` | Montagem por regra gramatical do pt-BR |

### ❓ Decisões em aberto (valem o default se você não responder)
- **Limite vale para o resultado?** Entradas são −1000…1000, mas `1000 × 1000 = 1.000.000`. *Default:* o resultado pode ir até ±1.000.000, falado por extenso (“mil novecentos e noventa e oito”).
- **Divisão não exata** (10 ÷ 3). *Default:* 2 casas decimais, truncadas, falado com “vírgula” (“três vírgula trinta e três”).
- **Tecla `=` sem digitar nada:** *Default:* repete “Digite o primeiro/segundo número”.

---

## 3. Fluxo (máquina de estados)

```
BOOT ─► fala f_ligada ─► S_NUM1
S_NUM1:  fala f_primeiro; dígito → fala o dígito; '-' no início → sinal; '=' → fala valor + f_operacao → S_OP
S_OP:    + - * / → fala a operação → fala f_segundo → S_NUM2
S_NUM2:  igual a S_NUM1; '=' → fala "V1 op V2 igual R" → volta a S_NUM1
Qualquer estado: 'C' → fala f_limpo → S_NUM1
Erros: >1000 → f_limite (repete etapa) · ÷0 → f_div0 → S_NUM1
```

Regras do pt-BR para a montagem dos números (Fase 3): `100`=“cem”, `101–199`=“cento e …”; unidade/dezena após centena leva “e” (“duzentos **e** setenta **e** três”); `mil` + resto: “mil **e** cem”, “mil **e** cinquenta”, mas “mil duzentos e trinta” (sem “e” após o mil quando o resto tem centena + dezena/unidade).

---

## 4. Fases (cada uma cabe em uma conversa curta)

> Para cada fase: **peça só o necessário**, rode o critério de aceite, faça `git commit` e marque ✅ acima.

### Fase 0 — Esqueleto *(entregue)*
- **Arquivos:** `platformio.ini`, `partitions.csv`, `include/pins.h`, `src/main.cpp` (smoke test), `tools/gerar_audios.py`.
- **Aceite:** `pio run -t upload` + monitor serial mostra: LittleFS, scan I2C (`0x20`), `MCP23017 configurado`, beep no boot, e cada tecla impressa com o caractere certo.
- **Se falhar:** me mande o log serial inteiro.

### Fase 1 — Áudios
- **Arquivos:** `tools/gerar_audios.py` (já pronto), `data/*.wav`.
- **Passos:** `pip install gTTS` → instalar ffmpeg → `python tools/gerar_audios.py` → ouvir alguns WAV no PC (conferir corte de silêncio e volume) → `pio run -t uploadfs`.
- **Aceite:** ~55 arquivos em `data/`, total < 5 MB; o smoke test lista todos no boot.
- **Risco:** o TTS fala palavras soltas com entonação “final de frase”. Se soar picotado, ajustamos o texto (ex.: sem pontuação) ou o corte de silêncio no `ffmpeg`.

### Fase 2 — Player de áudio
- **Arquivos novos:** `src/audio.h/.cpp` — `audio::begin()`, `audio::say(const char* const* clips, n)` (enfileira), `audio::stop()`, `audio::busy()`.
- **Detalhes:** I2S legado (`driver/i2s.h`), 16 kHz, 16 bit, **duplicar a amostra nos dois canais**; ler o WAV por blocos de 1 KB (pular cabeçalho de 44 bytes, validar o formato); abrir o próximo clipe sem pausa; task em núcleo separado.
- **Aceite:** ao ligar, toca “BlindMath ligada!”; uma sequência `1000 + 200 + e + 70 + e + 3` sai contínua, sem estalo.

### Fase 3 — Número → clipes (lógica pura)
- **Arquivos novos:** `src/numspeech.h/.cpp` — `int numberToClips(long n, const char** out, int max)` e `int resultToClips(...)` (com vírgula); `test/test_numspeech/test_main.cpp` (Unity, `pio test -e native`).
- **Aceite:** testes para 0, 7, 10, 15, 20, 21, 100, 101, 110, 200, 273, 999, 1000, −5, −1000, 1100, 1250, 1998, 1000000 e decimais (3,33 · 0,05).
- **Vantagem:** roda no PC, sem placa → barato e rápido de depurar.

### Fase 4 — Teclado
- **Arquivos novos:** `src/keypad.h/.cpp` — `keypad::begin()`, `bool keypad::poll(char &key)` (evento de **pressionar**, com debounce).
- **Aceite:** sem repetição ao segurar; sem “fantasma” ao apertar duas teclas; 16 teclas corretas.

### Fase 5 — Máquina de estados
- **Arquivos novos:** `src/calc.h/.cpp` (estados, entrada, aritmética com `long`/divisão com 2 casas); `main.cpp` vira só `setup/loop`.
- **Aceite:** executar todo o fluxo da seção 3, inclusive `Limpar` em cada etapa.

### Fase 6 — Polimento
- Interromper fala ao apertar tecla; beep curto de confirmação e beep de erro no buzzer; timeout de inatividade (opcional); volume (ganho digital em software); reduzir ruído no boot do amplificador.
- **Aceite:** uso contínuo por 10 min sem travar nem repetir áudio.

### Fase 7 — Aceitação
Checklist manual: `−1000+1000`, `999×999`, `7÷0`, `1001` (limite), `10÷3`, `−5×−5`, `Limpar` em cada passo, 3 ligar/desligar seguidos.

---

## 5. Economia de tokens (boas práticas)
1. **Uma fase por conversa.** Anexe este `PLANO.md` + apenas os arquivos tocados pela fase.
2. **Nunca reenvie o ZIP do KiCad** — o mapa de hardware já está na seção 1.
3. Ao reportar erro, mande **só o trecho relevante** do log (ou as ~30 linhas em torno do erro).
4. Peça **diffs/arquivos inteiros pequenos** (módulos curtos: `audio`, `keypad`, `numspeech`, `calc`).
5. Faça `git commit` por fase; escreva o commit no campo “Último commit” do STATUS.

## 6. Prompt de retomada (copie e cole em um chat novo)

```
Estou desenvolvendo o BlindMath (calculadora assistiva por voz, XIAO ESP32-S3,
PlatformIO/Arduino). Anexei o PLANO.md, que contém o mapa de hardware, as decisões
e o STATUS. Continue da fase marcada como "Fase atual". Antes de codar, releia as
seções 1–3 do plano. Entregue apenas os arquivos da fase, e ao fim me diga o que
atualizar no STATUS.
```
