# ESP32 + OLED 0.96" — Teste de Hardware (RB2374)

Documentação do firmware de teste para a placa ESP32 com display OLED integrado,
conectada à porta serial **COM7**.

> **Status:** validado em 09/11/2026. O firmware foi compilado, gravado pela
> COM7 e executado na placa. O OLED foi detectado e inicializado, as telas foram
> exibidas, o scan WiFi funcionou e os comandos seriais responderam.

---

## Conteúdo

1. [Visão geral](#visão-geral)
2. [Hardware validado](#hardware-validado)
3. [Estrutura do projeto](#estrutura-do-projeto)
4. [Requisitos](#requisitos)
5. [Início rápido](#início-rápido)
6. [O que o firmware testa](#o-que-o-firmware-testa)
7. [Como o firmware funciona](#como-o-firmware-funciona)
8. [Telas do OLED](#telas-do-oled)
9. [Comandos seriais](#comandos-seriais)
10. [Saída serial de referência](#saída-serial-de-referência)
11. [Configurações](#configurações)
12. [Solução de problemas](#solução-de-problemas)
13. [Ambiente de validação](#ambiente-de-validação)
14. [Checklist de validação](#checklist-de-validação)
15. [Manutenção e extensão](#manutenção-e-extensão)
16. [Observações e limitações](#observações-e-limitações)
17. [Referências](#referências)

---

## Visão geral

Este projeto valida o funcionamento da placa ESP32 com OLED 0.96" integrado.
O firmware executa uma sequência de testes de hardware e mantém uma interface
de diagnóstico no display e no monitor serial.

O principal diferencial é a **detecção automática do barramento I2C do OLED**.
Essas placas são vendidas em várias versões com pinagens diferentes; em vez de
exigir a configuração manual, o firmware testa as combinações mais comuns e
identifica onde o display está conectado.

### Recursos testados

- Comunicação serial USB (CP2102)
- Detecção e inicialização do display SSD1306
- Escrita e padrões de vídeo no OLED
- Informações do chip, memória, flash e MAC
- Scan de redes WiFi 2.4 GHz
- LED onboard (GPIO2, quando presente)
- Botão BOOT (GPIO0, quando presente)
- Comandos de diagnóstico pelo monitor serial

---

## Hardware validado

| Item | Valor |
|---|---|
| Placa | ESP32-WROOM32D-OLED096 (genérica ou equivalente) |
| MCU | ESP32-D0WD-V3, revisão 3.1 |
| Núcleos / clock | 2 núcleos @ 240 MHz |
| Flash | 4 MB |
| RAM disponível no build | 320 KB |
| WiFi | 802.11 b/g/n, 2.4 GHz |
| Conversor USB-serial | CP2102 |
| Porta no Windows | **COM7** |
| MAC WiFi | `D4:E9:F4:E8:00:20` |
| Display | OLED 0.96", controlador SSD1306, 128x64 |
| Endereço I2C do display | **0x3C** |
| SDA do display | **GPIO5** |
| SCL do display | **GPIO4** |
| Reset do display | Não identificado no esquema; o firmware usa GPIO16 por compatibilidade |
| LED onboard | Previsto no GPIO2; depende da placa |
| Botão BOOT | GPIO0 |

> A pinagem do OLED foi confirmada pelo próprio firmware durante o teste:
> `SDA=GPIO5 SCL=GPIO4 ... OLED em 0x3C`.

### Variantes de pinagem suportadas

O firmware testa automaticamente as seguintes combinações:

| Placa / variante | SDA | SCL | Reset |
|---|---|---|---|
| ESP32-WROOM32D-OLED096 (esta placa) | GPIO5 | GPIO4 | — |
| LilyGo / TTGO / Heltec | GPIO4 | GPIO15 | GPIO16 |
| ESP32 DevKit + OLED externo | GPIO21 | GPIO22 | — |

A ordem de teste coloca a pinagem desta placa primeiro. As demais combinações
são verificadas em seguida.

---

## Estrutura do projeto

```
RB2374/
├── platformio.ini                      # placa, porta COM7 e bibliotecas
├── src/
│   └── main.cpp                        # projeto PlatformIO
├── arduino/
│   └── esp32_oled_test/
│       └── esp32_oled_test.ino         # sketch para Arduino IDE
├── .gitignore                          # ignora a pasta .pio
└── README.md                           # esta documentação
```

`src/main.cpp` e `arduino/esp32_oled_test/esp32_oled_test.ino` são equivalentes.
Use o primeiro no PlatformIO e o segundo no Arduino IDE. Se alterar um deles,
mantenha o outro em sincronia.

---

## Requisitos

### Hardware

- Placa ESP32 com OLED integrado
- Cabo USB com linhas de dados
- Porta USB livre no computador
- Driver **CP210x** instalado (o Windows reconhece a placa como `COM7`)

### Software

Para PlatformIO:

- PlatformIO Core 6.x ou superior
- Extensão PlatformIO IDE para VS Code (opcional)

Para Arduino IDE:

- Arduino IDE 2.x
- Pacote **esp32 by Espressif Systems**
- Bibliotecas:
  - Adafruit SSD1306
  - Adafruit GFX Library
  - Adafruit BusIO

### Rede

O scan WiFi não é necessário para o teste do display, mas é executado
automaticamente no boot. Ele lista as redes 2.4 GHz visíveis e **não precisa de
senha**, pois não se conecta a nenhuma rede.

---

## Início rápido

### PlatformIO

Na pasta do projeto:

```powershell
cd C:\Users\LuanMendes\Desktop\ROBOBUILDERS\RB2374
pio run -t upload
pio device monitor
```

Em um único comando:

```powershell
pio run -t upload -t monitor
```

O `platformio.ini` já está configurado para a placa e a porta:

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino

upload_port = COM7
monitor_port = COM7

monitor_speed = 115200
monitor_filters = esp32_exception_decoder, time

lib_deps =
    adafruit/Adafruit SSD1306
    adafruit/Adafruit GFX Library
    adafruit/Adafruit BusIO
```

As bibliotecas são baixadas automaticamente na primeira compilação.

Para sair do monitor serial, use `Ctrl + C`.

### Arduino IDE

1. Instale o pacote **esp32 by Espressif Systems** pelo Boards Manager.
2. Selecione a placa **ESP32 Dev Module**.
3. Selecione a porta **COM7**.
4. Instale as bibliotecas pelo Library Manager:
   - **Adafruit SSD1306**
   - **Adafruit GFX Library**
   - **Adafruit BusIO**
5. Abra o sketch:
   ```
   arduino/esp32_oled_test/esp32_oled_test.ino
   ```
6. Clique em **Upload**.
7. Abra o **Serial Monitor** em **115200 baud**.

> **Sketch muito grande:** selecione em *Tools → Partition Scheme* a opção
> **Huge APP (3MB No OTA/1MB SPIFFS)**.
>
> **Falha no upload:** feche o Serial Monitor e o PlatformIO, tente a velocidade
> de **460800** e, se necessário, segure o botão **BOOT** durante o início do
> upload.

---

## O que o firmware testa

| Teste | Como é feito | Resultado esperado |
|---|---|---|
| Serial | Envia informações do chip e do sistema a 115200 baud | Texto legível no monitor |
| Chip | Lê modelo, revisão, núcleos, clock, flash e heap | Dados coerentes com a placa |
| MAC | Lê o MAC da interface WiFi | Endereço no formato `AA:BB:CC:DD:EE:FF` |
| I2C | Varre endereços e pares SDA/SCL candidatos | OLED encontrado em `0x3C` ou `0x3D` |
| OLED | Inicializa o SSD1306 e executa teste de pixels | Splash, telas e padrões visíveis |
| WiFi | Inicia scan assíncrono e lista as redes | Lista de redes 2.4 GHz |
| LED | Pisca o GPIO2 três vezes no boot | LED pisca, se existir na placa |
| BOOT | Lê o GPIO0 com pull-up | Estado muda ao pressionar o botão |
| Comandos | Interpreta letras enviadas pelo serial | Ações de diagnóstico executadas |

---

## Como o firmware funciona

### Fluxo de inicialização

```
setup()
  ├─ Serial.begin(115200)
  ├─ Lê chip, flash, heap e MAC
  ├─ Configura LED e botão BOOT
  ├─ Pulsa o reset do OLED (GPIO16)
  ├─ Detecta o OLED (pares SDA/SCL + endereço 0x3C/0x3D)
  ├─ Inicializa o SSD1306
  ├─ Executa splash e teste de pixels
  ├─ Pisca o LED onboard
  └─ Faz o scan WiFi

loop()
  ├─ Processa comandos do serial
  ├─ Lê o botão BOOT
  ├─ Alterna as telas do OLED a cada 5 s
  └─ Envia heartbeat ao serial a cada 5 s
```

### Detecção automática do OLED

1. O firmware pulsa o GPIO16 (reset) antes de procurar o display.
2. Para cada par `(SDA, SCL)` da lista `I2C_CANDIDATES`:
   - abre o barramento com `Wire.begin(sda, scl)`;
   - varre os endereços I2C de `0x08` a `0x77`;
   - considera display apenas os endereços `0x3C` e `0x3D`;
   - registra outros dispositivos encontrados, sem confundi-los com o OLED.
3. Ao encontrar o endereço correto:
   - reabre o barramento nos pinos detectados;
   - chama `display.begin(..., periphBegin = false)` para a biblioteca não
     reconfigurar os pinos;
   - inicializa o SSD1306 e segue para o teste visual.

Se nenhum display for encontrado, o firmware continua funcionando e todos os
testes restantes ficam disponíveis pelo serial.

### Loop principal

- A cada **5 segundos** a tela do OLED muda entre `1/3`, `2/3` e `3/3`.
- As telas de status são atualizadas a cada **1 segundo**.
- A tela de vídeo é atualizada a cada **100 ms** para animar a barra e o quadrado.
- A cada **5 segundos** o firmware imprime uma linha de heartbeat no serial.
- Os comandos do serial são processados a cada passagem do `loop()`.

---

## Telas do OLED

### Tela 1/3 — Status

```
┌──────────────────────────────┐
│ ESP32 OLED TEST         1/3  │
│                              │
│ I2C: 0x3C                    │
│ SDA5  SCL4                   │
│ WiFi: 8 redes                │
│ RAM: 224 KB                  │
│ Uptime: 00:00:35             │
└──────────────────────────────┘
```

Mostra o endereço e os pinos do OLED, a quantidade de redes encontradas, a
memória livre e o tempo desde o boot.

### Tela 2/3 — Sistema

```
┌──────────────────────────────┐
│ SISTEMA                 2/3  │
│                              │
│ ESP32-D0WD-V3                │
│ Cores: 2 @ 240 MHz           │
│ Flash: 4 MB                  │
│ SDK: v5.5.5                  │
│ MAC: D4E9F4E80020            │
└──────────────────────────────┘
```

Mostra o modelo do chip, núcleos, clock, flash, versão do ESP-IDF e MAC
compacto.

### Tela 3/3 — Teste de vídeo

```
┌──────────────────────────────┐
│ TESTE DE VIDEO          3/3  │
│ ┌──────────────────────────┐ │
│ │████████████████          │ │
│ └──────────────────────────┘ │
│ Progresso: 73%               │
│          ■                   │
│ BOOT: solto                  │
└──────────────────────────────┘
```

Exercita a atualização do display com barra de progresso, quadrado animado e
indicação do botão BOOT.

---

## Comandos seriais

Digite uma letra e pressione **Enter**:

| Comando | Ação |
|---|---|
| `h` ou `?` | Exibe a ajuda |
| `i` | Reescaneia o I2C e reinicializa o OLED |
| `w` | Reescaneia as redes WiFi |
| `b` | Pisca o LED onboard 5 vezes |
| `d` | Executa os padrões de teste do display |
| `s` | Imprime o status atual |
| `r` | Reinicia o ESP32 |

Exemplo:

```text
>>> s
--- STATUS ---
Uptime: 26 s
Heap livre: 229904 bytes
OLED: OK (0x3C, SDA=5, SCL=4)
WiFi: 9 redes, mais forte: ROBOBUILDERS (-44 dBm)
BOOT: solto
```

---

## Saída serial de referência

A saída abaixo foi capturada durante a validação. A quantidade e os nomes das
redes WiFi variam conforme o ambiente.

```text
==============================================
 ESP32 + OLED 0.96" - Teste de hardware
 Projeto RB2374 - Porta COM7
==============================================
Chip: ESP32-D0WD-V3 rev 3.1, 2 core(s) @ 240 MHz
Flash: 4 MB
ESP-IDF: v5.5.5
Heap livre: 284260 bytes
MAC WiFi: D4:E9:F4:E8:00:20

Resetando o OLED...
Procurando OLED SSD1306 no barramento I2C...
  SDA=GPIO5 SCL=GPIO4 (ESP32-WROOM32D-OLED096 (esta placa))... OLED em 0x3C
OLED OK: endereco 0x3C, SDA=GPIO5, SCL=GPIO4

Testando LED onboard (GPIO2)...
LED: piscou 3 vezes (se a placa tiver LED em GPIO2).
Botao BOOT (GPIO0): pressione para testar.

=== Teste de WiFi ===
Escaneando redes...
Redes encontradas: 8
   1) Painel-Config                    RSSI  -54 dBm  canal  8  protegida
   2) ROBOBUILDERS                     RSSI  -56 dBm  canal  8  protegida
   3) <oculta>                         RSSI  -60 dBm  canal  8  protegida
   ...
Rede mais forte: Painel-Config (-54 dBm)
WiFi OK: 8 redes. Mais forte: Painel-Config (-54 dBm)

Teste inicial concluido.
Comandos: h=ajuda i=I2C w=WiFi b=LED d=display s=status r=reset

[6 s] heap=229904 WiFi=8 OLED=OK BOOT=solto
[11 s] heap=229904 WiFi=8 OLED=OK BOOT=solto
```

O heap livre cai depois do scan WiFi porque a pilha de rede aloca buffers.
Esse comportamento é normal.

---

## Configurações

As opções ficam no início de `src/main.cpp` e do arquivo `.ino`:

| Macro | Valor padrão | Descrição |
|---|---:|---|
| `SCREEN_WIDTH` | 128 | Largura do display em pixels |
| `SCREEN_HEIGHT` | 64 | Altura do display; use 32 para OLED 128x32 |
| `OLED_RST_PIN` | 16 | Pino de reset do OLED; use `-1` se não existir |
| `LED_PIN` | 2 | GPIO do LED onboard |
| `BOOT_BTN_PIN` | 0 | GPIO do botão BOOT |
| `SERIAL_BAUD` | 115200 | Velocidade do monitor serial |
| `I2C_CLOCK` | 400000 | Clock do barramento I2C após a detecção |
| `OLED_VEXT_PIN` | desativado | Descomente e use 21 em placas Heltec com Vext |

### Exemplos de alteração

**Display de 128x32:**

```cpp
#define SCREEN_HEIGHT 32
```

**Placa Heltec com alimentação do OLED no GPIO21:**

```cpp
#define OLED_VEXT_PIN 21
```

**Placa sem pino de reset do OLED:**

```cpp
#define OLED_RST_PIN -1
```

**Nova pinagem I2C:**

Acrescente uma entrada à lista:

```cpp
static const I2CPair I2C_CANDIDATES[] = {
    {5, 4, "ESP32-WROOM32D-OLED096 (esta placa)"},
    // ...
    {18, 19, "Minha placa personalizada"},
};
```

A ordem da lista define a ordem dos testes. Coloque a pinagem conhecida no
início para acelerar o boot.

> Se você usa os dois arquivos (`main.cpp` e `.ino`), aplique a mesma alteração
> nos dois.

---

## Solução de problemas

| Sintoma | Causa provável | Solução |
|---|---|---|
| `pio` não é reconhecido | PlatformIO não instalado ou fora do PATH | Instale o PlatformIO Core ou use a extensão do VS Code |
| COM7 não aparece | Driver CP210x ausente, cabo sem dados ou porta diferente | Instale o driver, troque o cabo e verifique `pio device list` |
| Upload não conecta | Monitor serial aberto ou placa fora do modo de gravação | Feche o monitor/IDE, segure **BOOT** e tente novamente |
| Upload falha em 921600 | Cabo ou conversor instável | Use **460800** ou **115200** |
| OLED não encontrado | Pinagem diferente, Vext desligado ou reset incorreto | Veja o log, ative `OLED_VEXT_PIN` ou ajuste `OLED_RST_PIN` |
| OLED encontrado, mas tela apagada | Reset, contraste ou alimentação | Verifique o log, o pino de reset e a alimentação do display |
| Tela cortada ou embaralhada | `SCREEN_HEIGHT` incorreto ou controlador diferente | Use 32 para 128x32; confirme se o controlador é SSD1306 |
| Scan WiFi retorna 0 redes | Nenhuma rede 2.4 GHz no alcance | Aproxime-se do roteador e execute `w` novamente |
| LED não pisca | A placa não tem LED no GPIO2 | Não é falha do teste de OLED/WiFi; confira o esquema da placa |
| BOOT não é detectado | Placa sem botão BOOT ou botão em outro GPIO | Ajuste `BOOT_BTN_PIN` ou ignore esse teste |
| Texto ilegível no serial | Baud incorreto ou outro programa usando a porta | Use 115200 e feche outros monitores |
| "Sketch too big" no Arduino IDE | Partição de aplicação pequena | Selecione **Huge APP (3MB No OTA/1MB SPIFFS)** |

---

## Ambiente de validação

| Item | Versão / valor |
|---|---|
| Data da validação | 09/11/2026 |
| Sistema | Windows (win32) |
| PlatformIO Core | 6.1.19 |
| Plataforma Espressif 32 | 8.0.0 |
| Framework Arduino-ESP32 | 3.3.12 |
| ESP-IDF | 5.5.5 |
| Adafruit SSD1306 | 2.5.17 |
| Adafruit GFX Library | 1.13.0 |
| Adafruit BusIO | 1.17.4 |
| Placa no PlatformIO | `esp32dev` (ESP32 Dev Module) |
| Porta | COM7 |
| Velocidade de upload | 460800 baud |
| Uso de RAM | 14,5% (47.416 bytes de 327.680) |
| Uso de flash | 76,3% (1.000.604 bytes de 1.310.720) |

---

## Checklist de validação

- [x] Compilação pelo PlatformIO
- [x] Upload pela COM7
- [x] Boot e saída serial a 115200 baud
- [x] Leitura de chip, flash, heap e MAC
- [x] Detecção do OLED em `0x3C`
- [x] Pinagem I2C confirmada: SDA GPIO5 / SCL GPIO4
- [x] Inicialização do SSD1306
- [x] Exibição das três telas no OLED
- [x] Teste de pixels (branco, preto e inversão)
- [x] Scan de redes WiFi
- [x] Comando `s` (status)
- [x] Comando `i` (re-scan I2C e reinicialização do OLED)
- [x] Comando `d` (padrões de vídeo)
- [x] Comando `w` (re-scan WiFi)
- [ ] LED do GPIO2 — depende de a placa possuir esse LED
- [ ] Botão BOOT — não foi pressionado durante a validação automatizada

---

## Manutenção e extensão

### Adicionar uma nova tela

1. Crie uma função `drawMinhaTela()` seguindo o padrão de `drawStatusPage()`.
2. Adicione o caso no `switch` de `drawPage()`.
3. Ajuste a quantidade de telas na rotação (`% 3`) e nos indicadores `1/3`,
   `2/3`, `3/3`.

### Alterar o tempo de troca de tela

No `loop()`, ajuste:

```cpp
if (now - lastPageSwitch >= 5000UL) {
```

O valor está em milissegundos.

### Adicionar um comando serial

1. Inclua o novo `case` em `handleSerial()`.
2. Implemente a função correspondente.
3. Atualize a tabela de comandos neste README e a função `printHelp()`.

### Adicionar suporte a outro display

- Para controladores **SH1106**, use a biblioteca Adafruit SH110X ou U8g2.
- Para displays maiores, ajuste `SCREEN_WIDTH` e `SCREEN_HEIGHT` e o endereço
  I2C.
- Para displays SPI, a inicialização e o barramento precisam ser alterados.

### Manter os dois arquivos sincronizados

Sempre que alterar `src/main.cpp`, replique a mudança em
`arduino/esp32_oled_test/esp32_oled_test.ino` (ou vice-versa). A validação
automática do projeto compila o `main.cpp`; o `.ino` foi testado pelo conversor
de sketch do PlatformIO e deve ser compilado também no Arduino IDE antes de
uma entrega.

---

## Observações e limitações

- O scan WiFi é **passivo**: o firmware não se conecta a nenhuma rede e não
  armazena credenciais.
- O teste do LED é opcional. Muitas placas ESP32 com OLED não possuem LED
  onboard no GPIO2.
- O firmware pulsa o GPIO16 como reset do OLED por compatibilidade com as
  variantes TTGO/Heltec. Nesta placa o display funcionou com essa configuração.
  Se o GPIO16 for usado por outro periférico, defina `OLED_RST_PIN` como `-1`.
- A varredura I2C testa diversos pinos. Se você conectar outros dispositivos
  nesses pinos, remova da lista as combinações que não devem ser tocadas.
- O firmware ocupa cerca de 76% da partição padrão de aplicação. Para incluir
  mais recursos, use uma partição maior (por exemplo, **Huge APP**).
- O display desta placa é SSD1306 128x64. Um display 128x32 exige
  `SCREEN_HEIGHT 32`; um controlador SH1106 exige outra biblioteca.
- O código foi validado em um ambiente com redes 2.4 GHz visíveis. Ambientes
  sem redes 2.4 GHz podem fazer o scan retornar zero, o que não indica falha de
  hardware.

---

## Referências

- [Adafruit SSD1306](https://github.com/adafruit/Adafruit_SSD1306)
- [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library)
- [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO)
- [PlatformIO Documentation](https://docs.platformio.org/)
- [Arduino-ESP32 Documentation](https://docs.espressif.com/projects/arduino-esp32/)
- [ESP32-WROOM32D OLED pinout](https://www.espboards.dev/esp32/esp32-wroom-32d-oled/)

---

*Projeto RB2374 — documentação do teste de hardware ESP32 + OLED.*
