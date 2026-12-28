# BlindMath — Calculadora Assistiva por Voz e Braille (ESP32-S3)

Dispositivo embarcado de tecnologia assistiva desenvolvido em Engenharia da Computação (UFPA) para auxiliar pessoas com deficiência visual na execução de operações aritméticas. O projeto integra um **teclado físico com relevo em Braille impresso em 3D**, **feedback sonoro em tempo real em português (pt-BR)** via áudio digital I2S e **sinais táteis/sonoros via buzzer**.

---

## Principais Funcionalidades

* **Síntese numérica gramatical (pt-BR):** converte inteiros de até $\pm 1.000.000$ e resultados decimais (2 casas truncadas) em sequências contínuas de clipes WAV seguindo as regras do português (*"cem"* vs. *"cento e"*, *"mil e cem"* vs. *"mil duzentos e trinta"*, leitura de *"vírgula"*).
* **Áudio sem lacunas e interrompível:** fila de reprodução executada em task dedicada do **FreeRTOS** (Core 0), com parser de chunks RIFF e interrupção imediata da fala ao pressionar qualquer tecla — requisito essencial de usabilidade para usuários de leitores de tela.
* **Fluxo completo da calculadora:** entradas entre $-1000$ e $+1000$ com suporte a números negativos (`-` antes do 1º dígito), confirmação direta do 1º operando pelo operador (`2 + 3 =` ou `2 = + 3 =`), proteção contra divisão por zero, aviso instantâneo de limite excedido e tecla `C` (Limpar) ativa em qualquer estado.
* **Feedback de usabilidade:** clique sonoro de confirmação (2,5 kHz / 12 ms), beep de erro (400 Hz / 120 ms), repetição automática da instrução após 60 s de inatividade e controle de volume persistente em flash (padrão 70%).
* **Lógica desacoplada e testada:** módulos puros (`lib/numspeech` e `lib/calc`) cobertos por testes unitários com **Unity**, executáveis tanto na placa quanto no ambiente nativo (C++17).

---

## Arquitetura do Sistema

```text
[Teclado Tátil em Braille (16 teclas)]
                 │  (Pull-ups internos, ativo em nível baixo)
                 ▼
       [MCP23017 (I2C 0x20)] ──── SDA / SCL (Polling 100 Hz + Debounce) ────► [Seeed XIAO ESP32-S3]
                                                                               │   ├── Core 1: Keypad + FSM (lib/calc)
                                                                               │   ├── Core 0: Player I2S (FreeRTOS)
                                                                               │   └── Flash 8 MB: App (2 MB) + LittleFS (6 MB)
                                                                               │
                                              ┌──── I2S (BCLK, LRC, DIN) ──────┴────── LEDC PWM (GPIO 4) ────┐
                                              ▼                                                              ▼
                                        [MAX98357A]                                                  [PN2222A + Buzzer]
                                      (DAC + Amp Mono)                                              (Clique / Beep Erro)
                                              │
                                              ▼
                                        [Alto-falante]
```

### Stack e Decisões Técnicas

| Camada | Tecnologia / Decisão | Motivação |
| :--- | :--- | :--- |
| **Microcontrolador** | Seeed Studio XIAO ESP32-S3 | Dual-core, USB CDC nativa e 8 MB de Flash (`partitions.csv`: 2 MB app + 6 MB LittleFS). |
| **Build & Framework** | PlatformIO (`espressif32@~6.9.0`, Arduino Core 2.0.17) | Gestão reproduzível de ambientes (`seeed_xiao_esp32s3`, `smoke`, `libtest`, `native`). |
| **Pipeline de Áudio** | 54 clipes WAV (16 kHz, mono, 16-bit) gerados por `gTTS` + `ffmpeg` | Elimina estalos/lacunas de concatenação de frames MP3 e dispensa decodificação em tempo real (~1,8 MB no LittleFS). |
| **Saída de Voz** | Driver I2S legado (`driver/i2s.h`) + MAX98357A | Leitura por blocos de 1 KB percorrendo chunks RIFF, duplicação mono L/R e `i2s_zero_dma_buffer` ao fim da fila. |
| **Expansor de I/O** | MCP23017 (CJMCU-2317) via `Wire` (I2C `0x20`) | Driver próprio por polling a 10 ms, debounce de 2 leituras iguais e reconexão automática a cada 1 s. |
| **Qualidade** | Unity Test Framework | 6 grupos / 40 asserções em `test_numspeech` e 11 grupos em `test_calc`. |

---

## Mapa de Hardware (Pinout)

| Função | Pino XIAO ESP32-S3 | GPIO | Destino |
| :--- | :---: | :---: | :--- |
| **I2S LRC** | `D0` | `1` | MAX98357A `LRC` |
| **I2S BCLK** | `D1` | `2` | MAX98357A `BCLK` |
| **I2S DIN** | `D2` | `3` | MAX98357A `DIN` |
| **Buzzer** | `D3` | `4` | Resistor 10 kΩ → Base Q1 (`PN2222A`) → Buzzer passivo |
| **I2C SDA** | `D4` | `5` | MCP23017 `SDA` |
| **I2C SCL** | `D5` | `6` | MCP23017 `SCL` |

### Mapeamento das 16 Teclas no MCP23017 (`include/pins.h`)

| Porta A (`GPA0–GPA7`) | `GPA0` | `GPA1` | `GPA2` | `GPA3` | `GPA4` | `GPA5` | `GPA6` | `GPA7` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Tecla** | `1` | `2` | `3` | `*` | `0` | `C` | `=` | `/` |

| Porta B (`GPB0–GPB7`) | `GPB0` | `GPB1` | `GPB2` | `GPB3` | `GPB4` | `GPB5` | `GPB6` | `GPB7` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Tecla** | `6` | `-` | `5` | `4` | `7` | `8` | `9` | `+` |

---

## Máquina de Estados (`lib/calc`)

```text
BOOT ──► "BlindMath ligada!" ──► S_NUM1
  ├── S_NUM1: recebe dígitos / sinal '-' inicial → '=' (ou operador) → S_OP
  ├── S_OP:   recebe '+', '-', '*', '/' → anuncia operação → S_NUM2
  └── S_NUM2: recebe dígitos / sinal '-' inicial → '=' → narra "V1 op V2 igual R" → S_NUM1

Eventos globais:
  • 'C' (qualquer estado) ──► "Limpo" ──► S_NUM1
  • Entrada > 1000        ──► aviso de limite (descarta entrada e repete etapa)
  • Divisão por zero      ──► aviso de erro ──► S_NUM1
  • Inatividade (60 s)    ──► repete a instrução do estado atual
```

---

## Estrutura do Repositório

```text
blindmath/
├── data/               # 54 clipes de áudio WAV (16 kHz, mono, 16-bit) para LittleFS
├── include/            # Definições globais e mapa de pinos/teclas (pins.h)
├── lib/
│   ├── calc/           # Máquina de estados pura da calculadora
│   └── numspeech/      # Conversor numérico → sequência de clipes em pt-BR
├── src/                # Firmware principal (main.cpp, player, keypad, smoke.cpp)
├── test/               # Testes unitários Unity (test_numspeech e test_calc)
├── tools/              # Script Python (gerar_audios.py) usando gTTS + ffmpeg
├── partitions.csv      # Tabela de partições customizada (Flash 8 MB)
├── platformio.ini      # Ambientes de build, upload, diagnóstico e testes
└── PLANO.md            # Diário de engenharia, bancada e fases de implementação
```

---

## Como Reproduzir

### Pré-requisitos
* [PlatformIO](https://platformio.org/) (CLI ou extensão VS Code)
* Python 3 + `gTTS` + `ffmpeg` *(apenas se desejar regenerar os áudios em `data/`)*

### 1. (Opcional) Gerar os clipes de áudio
```bash
pip install gTTS
python tools/gerar_audios.py
```

### 2. Gravar o sistema de arquivos (LittleFS) e o firmware
```bash
pio run -t uploadfs
pio run -t upload
pio device monitor
```
> **Dica:** no monitor serial (`115200` baud), é possível simular teclas (ex.: `10/3=`, `-5*-5=`, `C`), ajustar o volume (`v0`..`v100`), disparar sonda de áudio (`p`), consultar estatísticas (`i`) ou parar a fala (`s`).

### 3. Executar testes unitários e diagnósticos
```bash
# Testes na placa (XIAO ESP32-S3)
pio test -e seeed_xiao_esp32s3 -f test_numspeech
pio test -e seeed_xiao_esp32s3 -f test_calc

# Testes da lógica pura no PC (requer gcc/g++ no PATH)
pio test -e native

# Firmware de diagnóstico de bancada (I2C, ADC pull-up, MCP23017, LittleFS)
pio run -e smoke -t upload
```

---

## Equipe e Contribuição

Projeto desenvolvido em equipe no 1º semestre de Engenharia da Computação na Universidade Federal do Pará (UFPA).

* **Atuação de Alef Santos:** `[descreva aqui em 1–2 frases exatamente o que você fez — ex.: prototipagem de hardware/teclas Braille 3D, validação em bancada, lógica/testes ou documentação técnica do projeto]`.
