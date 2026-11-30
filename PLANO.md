# BlindMath — Plano de implementação

> **Este arquivo é a fonte de verdade do projeto.** Se a conversa acabar (tokens/contexto), abra um chat novo, anexe **só este arquivo** (+ o arquivo da fase atual, se precisar) e use o *Prompt de retomada* no fim.

## STATUS (atualize ao fim de cada fase)

| Fase | Descrição | Status |
|---|---|---|
| 0 | Esqueleto PlatformIO + mapa de hardware + smoke test | ✅ LittleFS, I2C, MCP 0x20 **na placa** e **16/16 teclas corretas**. Pendente só o beep (buzzer sem alimentação, §1.1 #6) |
| 1 | Geração dos áudios (gTTS → WAV) + upload LittleFS | ✅ 54 WAV (1,8 MB) gravados; LittleFS 2,0/6,2 MB; smoke test lista todos |
| 2 | Player I2S (MAX98357A) com fila de clipes | ✅ `src/player.*` (renomeado de `audio.*`: conflitava com o `Audio.h` da lib). Calculadora ouvida na placa. Volume `v0..v100` (padrão 70 %), sonda `p`. Teste independente com a lib ESP32-audioI2S: `pio run -e libtest -t upload` |
| 3 | Número → lista de clipes (lógica pura + testes) | ✅ 6/6 testes (40 asserções) passando na XIAO |
| 4 | Teclado MCP23017 (debounce, eventos) | ✅ `src/keypad` (polling 10 ms, debounce, evento só ao apertar, reconexão automática); testado com as teclas reais |
| 5 | Máquina de estados da calculadora | ✅ `lib/calc` (11/11 testes) **integrada** no `main.cpp`: teclado/serial → calc → áudio; fluxo completo conferido pelo log. Ouvida na placa |
| 6 | Erros, buzzer, polimento (interromper fala, volume) | 🟡 feito: clique de confirmação (2,5 kHz/12 ms) e beep de erro (400 Hz/120 ms) ouvidos; fala interrompida pela tecla; pergunta repetida após 60 s sem uso; volume salvo na flash (padrão **70 %**: acima disso estoura com o MAX em 3V3); I2S iniciado antes de tudo no boot; comando `i` (estatísticas). **Falta:** teste de 10 min (`stress.py` pelo serial) e ouvir o estalo no boot |
| 7 | Checklist de aceitação | ⬜ |

**Fase atual:** 6 (polimento) → 7 (aceitação) · **Último commit/tag:** ver `git log`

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

**Teclas** (16, todas ligadas ao GND → pull-up interno do MCP, ativas em nível baixo; INTA/INTB não ligados → usar *polling*).
Mapa refeito a partir da netlist + pinagem do módulo CJMCU-2317 (fileira longa: `PA7..PA0,GND,VCC | PB0..PB7,GND,VCC`; o módulo fica invertido na placa → **J3 = VCC,GND,PA0..PA7** e **J2 = VCC,GND,PB7..PB0**). ✅ **Confirmado nas 16 teclas reais.**

| GPA0 | GPA1 | GPA2 | GPA3 | GPA4 | GPA5 | GPA6 | GPA7 |
|---|---|---|---|---|---|---|---|
| `1` | `2` | `3` | `*` | `0` | `C` (Limpar) | `=` | `/` |

| GPB0 | GPB1 | GPB2 | GPB3 | GPB4 | GPB5 | GPB6 | GPB7 |
|---|---|---|---|---|---|---|---|
| `6` | `-` | `5` | `4` | `7` | `8` | `9` | `+` |

Tudo isso está em `include/pins.h` (tabela `KEYMAP`).

**Módulo MCP23017 (CJMCU-2317), conector curto de 7 pinos**, a partir do pad quadrado: `VCC GND SCL SDA RST ITA ITB` (J5 numerado ao contrário: 7=VCC, 6=GND, 5=SCL, 4=SDA, 3=RST). O módulo tem pull-ups de 4,7 kΩ no I2C.

### 1.1 Resultado da bancada (Fase 0) — o que já foi encontrado
| # | Problema | Situação |
|---|---|---|
| 1 | Driver do Zadig/libwdi (`oem77.inf`) na interface serial da XIAO → sem porta COM | ✅ removido; XIAO = **COM5** |
| 2 | **XIAO e MAX98357A montados em soquetes trocados** (D5 caía num GND do MAX) | ✅ corrigido. o MAX ficou no soquete da XIAO e **sobreviveu** (tocou na Fase 2) |
| 3 | **RST do MCP23017 sem ligação** (J5 pino 3 vazio) → chip preso em reset | ✅ fio RST→VCC no módulo |
| 4 | Jumper Dupont do SCL partido | ✅ trocado. Com 5 fios fora da placa o MCP respondeu em **0x20** |
| 5 | **Soquete J5 sem contato** em SDA/SCL (e provavelmente GND) | ✅ após mudanças no hardware o MCP responde na placa (0x20) e lê as 16 teclas sem falha de I2C |
| 6 | **Buzzer sem alimentação**: BZ1 entre GND e coletor do Q1 | ✅ beep ouvido na placa (corrigir também no esquemático da próxima PCB: `+` no 3V3, `−` no coletor) |
| 7 | XIAO D5 testada fora da placa | ✅ pino bom |
| 8 | **Soquete J1 (MAX98357A) sem contato** — o som só sai apertando o módulo | 🟡 provisório: segurar o módulo ou ligar por jumpers. **Definitivo:** ressoldar os pinos de J1/J2/J3/J5 (pads com alívio térmico pedem mais tempo de ferro) ou trocar por soquetes de pino torneado / soldar os módulos |

**Correções para a próxima versão da PCB (KiCad):** J5 pino 3 (RST) → +3.3V · `+` do BZ1 → +3.3V/VBUS · J3 pino 1 usa símbolo `+3V3` (rede separada de `+3.3V`, ficou desligado) · `.kicad_pcb` atual tem 17 trilhas desconectadas e J2/J3 sobrepostos (~0,5 mm fora do passo do módulo) · isolação de 0,5 mm até o cobre de GND é apertada para placa caseira (usar 0,8–1 mm) · considerar soldar o módulo em vez de usar soquete.

### ⚠️ Pontos de atenção (verificar na bancada)
1. **`KEYMAP`** ✅ confirmado (16/16).
2. **Endereço I2C:** `0x20` ✅ confirmado.
3. **MAX98357A em 3,3 V** → volume baixo. Se faltar volume, alimente o Vin pelo 5 V (VBUS). `GAIN` está no GND (≈12 dB) e `SD` flutuando (mistura L+R ÷ 2, ok para mono).
4. **Buzzer “psv” (passivo)** → precisa de onda (usamos `ledcWriteTone`), não de nível DC. Se for do tipo magnético (bobina), adicione diodo de roda-livre em paralelo. **Hoje não toca: falta alimentação (§1.1 #6).**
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
- **Decisões tomadas na Fase 5** (casos que o fluxo não definia):
  - Limite: avisa **na hora** em que o número passa de 1000 (não espera o `=`), descarta a entrada e repete a pergunta. 1000 é aceito.
  - **Operador confirma o 1º número** (pedido do usuário, 30/11): `2 + 3 =` funciona igual a `2 = + 3 =`; fala “V1 op” + “Digite o segundo número”. `-` antes de qualquer dígito continua sendo sinal (`-5 * -5 =`, `3 - -2 =`).
  - Teclas fora de hora não falam nada e marcam erro (beep na Fase 6): operador sem número digitado, operador durante o 2º número (não encadeia contas), segundo `-`.
  - Dígito na etapa “Selecione a operação” → erro + repete “Selecione a operação”; `=` nessa etapa só repete a pergunta.
  - Depois do resultado (ou de ÷0) volta a S_NUM1 e já fala “Digite o primeiro número”.
  - Resultado falado como “V1 op V2 igual R”; “-0” vira 0.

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

### Fase 0 — Esqueleto *(em bancada — ver §1.1)*
- **Arquivos:** `platformio.ini`, `partitions.csv`, `include/pins.h`, `src/main.cpp` (smoke test), `tools/gerar_audios.py`.
- **Aceite:** `pio run -t upload` + monitor serial mostra: LittleFS, scan I2C (`0x20`), `MCP23017 configurado`, beep no boot, e cada tecla impressa com o caractere certo.
- **O smoke test virou ferramenta de diagnóstico** (útil sem multímetro): espera o monitor abrir (USB nativa), imprime `vivo` a cada 2 s, mede SDA/SCL com ADC (com/sem pull-up), teste cruzado de curto SDA↔SCL, scan que não trava, e — se o MCP não responder — um **testador de contato em tempo real** (pull-down interno: `OK` = o pull-up de 4,7 kΩ do módulo está ligado à linha) que reconfigura o MCP sozinho quando ele aparece.
- **Monitor serial:** a USB nativa reseta e reabre a porta; use `pio device monitor` e aperte **R** na XIAO se não aparecer o boot.
- **Se falhar:** me mande o log serial inteiro.

### Fase 1 — Áudios *(✅ concluída)*
- **Arquivos:** `tools/gerar_audios.py` (já pronto), `data/*.wav`.
- **Pré-requisito:** ffmpeg instalado via `winget install Gyan.FFmpeg` (fica em `%LOCALAPPDATA%\Microsoft\WinGet\Packages\Gyan.FFmpeg_...\bin`). **Não precisa do Python do python.org:** dá para usar o Python do PlatformIO num venv: `~/.platformio/python3/python.exe -m venv venv` → `venv\Scripts\pip install gTTS` → `venv\Scripts\python tools/gerar_audios.py` (com o ffmpeg no PATH).
- **Passos:** `pip install gTTS` → instalar ffmpeg → `python tools/gerar_audios.py` → ouvir alguns WAV no PC (conferir corte de silêncio e volume) → `pio run -t uploadfs`.
- **Aceite:** ~55 arquivos em `data/`, total < 5 MB; o smoke test lista todos no boot.
- **Resultado (30/11):** 54 clipes, todos 16 kHz/mono/16 bit, silêncio de início/fim < 0,1 s, picos de volume parecidos (15–28 k). Mais curto: `e` (0,39 s); mais longo: `f_limite` (4,3 s).
- **Risco:** o TTS fala palavras soltas com entonação “final de frase”. Se soar picotado, ajustamos o texto (ex.: sem pontuação) ou o corte de silêncio no `ffmpeg`.

### Fase 2 — Player de áudio *(✅ concluída: calculadora ouvida na placa)*
- **Arquivos novos:** `src/audio.h/.cpp` — `audio::begin()`, `audio::say(const char* const* clips, n)` (enfileira), `audio::stop()`, `audio::busy()`.
- **Detalhes:** I2S legado (`driver/i2s.h`), 16 kHz, 16 bit, **duplicar a amostra nos dois canais**; ler o WAV por blocos de 1 KB **percorrendo os chunks RIFF** (o ffmpeg insere `LIST`: os dados começam no byte **78**, não 44), validando formato; abrir o próximo clipe sem pausa; task no núcleo 0 (o `loop()` roda no 1); `tx_desc_auto_clear` + `i2s_zero_dma_buffer` no fim da fila (sem zumbido); `stop()` por contador de geração (descarta o clipe atual no próximo bloco).
- **Implementado:** `src/audio.h/.cpp` — `begin()`, `say(clips, n)`, `say(clip)`, `sayNumber(n)`, `sayResult(centi)` (usam `numspeech`), `stop()`, `busy()`, `setVolume(0..100)`, `testTone(ms)` (onda quadrada 1 kHz, independe dos WAV), `errors()`.
- **Teste pelo monitor serial** (`pio device monitor`, sem precisar do teclado): digite `273`, `-5`, `3,33`, `1000000` (fala o número), um nome de clipe (`f_limite`), `t` (tom 60 s), `s` (parar), `v50` (volume 50 %). No boot: tom de 2 s → “BlindMath ligada!” → “mil duzentos e setenta e três”.
- **Medido:** `273` = 3,6 s (soma dos clipes ≈ 3,7 s), `-1000` = 1,3 s (≈ 1,4 s) → I2S consumindo na taxa certa.
- **Aceite:** ao ligar, toca “BlindMath ligada!”; uma sequência `1000 + 200 + e + 70 + e + 3` sai contínua, sem estalo.

### Fase 3 — Número → clipes (lógica pura) *(✅ concluída — 6/6 testes passando na placa)*
- **Arquivos:** `lib/numspeech/numspeech.h/.cpp` (em `lib/` e não em `src/`: assim o PlatformIO compila o módulo tanto no firmware quanto nos testes, na placa e no PC) e `test/test_numspeech/test_main.cpp` (Unity, 6 grupos / 40 asserções).
- **API** (`namespace numspeech`): `int numberToClips(long n, const char** out, int max)` e `int resultToClips(long centi, const char** out, int max)` — `centi` = resultado × 100 (2 casas, já truncado pela calculadora). Retornam o nº de clipes ou **−1** se fora de ±1.000.000 ou se não couber em `max` (`MAX_CLIPS = 24` sempre basta).
- **Regras implementadas:** `100`=cem, `101–199`=cento e…; “e” entre centena/dezena/unidade; `mil` sem “um”; “e” depois do mil só se o resto < 100 ou for centena redonda (*mil e cem*, *dois mil e trezentos*, *mil duzentos e trinta*); `1000000` = “um milhão”; negativo = “menos …”. Decimais: zeros à direita omitidos (*2,50 → dois vírgula cinco*), `0,05 → zero vírgula zero cinco`, `3,33 → três vírgula trinta e três`, parte decimal nula não é falada.
- **Como rodar:**
  - **Na placa** (só precisa da XIAO no USB): `pio test -e seeed_xiao_esp32s3 -f test_numspeech`
  - **No PC:** `pio test -e native -f test_numspeech` — precisa de gcc no PATH (MinGW-w64/MSYS2). Obs.: neste PC o código compila com `zig c++`, mas o **Smart App Control do Windows bloqueia rodar o .exe** de teste → use a placa.
- **Aceite:** todos os testes passando (0, 7, 10, 15, 20, 21, 99, 100, 101, 110, 200, 273, 999, 1000, 1001, 1050, 1100, 1250, 1998, 2000, 2300, 100000, 101000, 998001, 999999, 1000000, −5, −1000, −1000000, limites/buffer e decimais 3,33 · 0,05 · 2,50 · 7,00 · −0,50 · −3,33).

### Fase 4 — Teclado *(✅ concluída)*
- **Arquivos:** `src/keypad.h/.cpp` — `keypad::begin()`, `bool keypad::poll(char &key)` (evento de **pressionar**, debounce de 2 leituras a cada 10 ms, várias teclas juntas = um evento por tecla, teclas já apertadas na conexão não contam), `keypad::online()`; se o MCP cair, tenta reconfigurar a cada 1 s.
- **Aceite:** sem repetição ao segurar; sem “fantasma” ao apertar duas teclas; 16 teclas corretas.

### Fase 5 — Máquina de estados *(✅ concluída — falta só validar com som)*
- **Arquivos:** `lib/calc/calc.h/.cpp` (lógica pura, como o numspeech: `Calculator::begin(out)` e `press(key, out)` devolvem os clipes a falar em `Output` + flag `error` para o beep) e `test/test_calc/test_main.cpp`. `src/main.cpp` agora é a aplicação: tecla → `audio::stop()` → `calc.press()` → `audio::say()` + beep de erro (não bloqueante). O log serial mostra cada tecla e a fala gerada; **dá para simular o teclado digitando no monitor** (ex.: `10/3=`, `-5*-5=`, `C`; `x` = `*`) e usar `t`/`s`/`vNN`. O diagnóstico da Fase 0 foi para `src/smoke.cpp` → `pio run -e smoke -t upload`.
- **Aceite:** executar todo o fluxo da seção 3, inclusive `Limpar` em cada etapa.
- **Testes (`pio test -e seeed_xiao_esp32s3 -f test_calc`):** boot, dígitos, 1º número/operação, contas inteiras (−1000+1000, 999×999, −5×−5, 1000×1000, 3−10), divisão (10÷3, 10÷2, 1÷20, −10÷4, 1÷300), ÷0, limite (1001, −1001, 1000, 5000 no 2º número), Limpar em cada etapa, `=` sem número, teclas fora de hora.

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
