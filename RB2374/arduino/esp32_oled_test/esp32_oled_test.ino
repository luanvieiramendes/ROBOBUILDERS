/*
 * ============================================================
 *  ESP32 + OLED 0.96" (SSD1306) - Teste de hardware
 *  Projeto: RB2374
 *  Porta: COM7
 *
 *  Testes executados:
 *   - Comunicacao serial (CP2102)
 *   - OLED I2C: detecta SDA/SCL e endereco automaticamente
 *   - CPU, flash, heap, MAC e SDK
 *   - WiFi: scan das redes
 *   - LED onboard (GPIO2) e botao BOOT (GPIO0)
 *   - Padroes de video do OLED
 *
 *  Pinagens I2C usadas por essas placas:
 *   - LilyGo / TTGO / Heltec .......... SDA=4,  SCL=15, RST=16
 *   - ESP32-WROOM32D-OLED096 .......... SDA=5,  SCL=4
 *   - ESP32 DevKit + OLED externo ..... SDA=21, SCL=22
 *
 *  O sketch testa essas combinacoes automaticamente.
 *
 *  Bibliotecas (Arduino IDE):
 *   - Adafruit SSD1306
 *   - Adafruit GFX Library
 *   - Adafruit BusIO
 * ============================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <stdarg.h>

// ------------------------- Configuracao -------------------------
#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_RST_PIN    16      // GPIO16 na maioria dessas placas
#define LED_PIN         2       // LED onboard da maioria dos ESP32
#define BOOT_BTN_PIN    0       // botao BOOT
#define SERIAL_BAUD     115200
#define I2C_CLOCK       400000

// Algumas Heltec WiFi Kit 32 usam GPIO21 como chave de energia do
// OLED (Vext). Descomente a linha abaixo se o OLED nao for achado.
// #define OLED_VEXT_PIN 21

// ---------------------- Estruturas e globais --------------------
struct I2CPair {
  uint8_t sda;
  uint8_t scl;
  const char *name;
};

static const I2CPair I2C_CANDIDATES[] = {
    {5, 4, "ESP32-WROOM32D-OLED096 (esta placa)"},
    {4, 15, "LilyGo/TTGO/Heltec"},
    {4, 5, "ESP32-WROOM32D (trocado)"},
    {21, 22, "ESP32 padrao"},
    {22, 21, "ESP32 padrao (trocado)"},
    {15, 4, "TTGO (trocado)"},
};

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RST_PIN);

bool oledOk = false;
uint8_t oledAddr = 0;
int8_t oledSda = -1;
int8_t oledScl = -1;

int16_t wifiCount = -1;
char wifiBestSsid[33] = "--";
int32_t wifiBestRssi = 0;

char macStr[18] = "--";
char macPlain[13] = "--";
char chipModel[24] = "ESP32";

uint8_t screenPage = 0;
uint32_t lastPageSwitch = 0;
uint32_t lastPageRefresh = 0;
uint32_t lastHeartbeat = 0;

bool bootPressed = false;
bool lastBootReading = HIGH;
uint32_t bootChangedAt = 0;

String serialCmd;

// --------------------------- Utilidades -------------------------
void formatUptime(char *buf, size_t len) {
  uint32_t total = millis() / 1000UL;
  uint32_t h = total / 3600UL;
  uint32_t m = (total / 60UL) % 60UL;
  uint32_t s = total % 60UL;
  snprintf(buf, len, "%02lu:%02lu:%02lu", (unsigned long)h,
           (unsigned long)m, (unsigned long)s);
}

void oledPrintf(int16_t x, int16_t y, const char *fmt, ...) {
  char buf[48];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  display.setCursor(x, y);
  display.print(buf);
}

void readMac() {
  uint8_t mac[6] = {0, 0, 0, 0, 0, 0};
  WiFi.macAddress(mac);

  bool allZero = true;
  for (uint8_t i = 0; i < 6; i++) {
    if (mac[i] != 0) {
      allZero = false;
    }
  }

  // Fallback caso o WiFi ainda nao tenha inicializado o MAC.
  if (allZero) {
    uint64_t id = ESP.getEfuseMac();
    for (uint8_t i = 0; i < 6; i++) {
      mac[i] = (uint8_t)((id >> (8 * i)) & 0xFF);
    }
  }

  snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
           (unsigned)mac[0], (unsigned)mac[1], (unsigned)mac[2],
           (unsigned)mac[3], (unsigned)mac[4], (unsigned)mac[5]);
  snprintf(macPlain, sizeof(macPlain), "%02X%02X%02X%02X%02X%02X",
           (unsigned)mac[0], (unsigned)mac[1], (unsigned)mac[2],
           (unsigned)mac[3], (unsigned)mac[4], (unsigned)mac[5]);
}

void blinkLed(uint8_t times) {
  for (uint8_t i = 0; i < times; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(120);
    digitalWrite(LED_PIN, LOW);
    delay(120);
  }
}

void pulseOledReset() {
#ifdef OLED_VEXT_PIN
  pinMode(OLED_VEXT_PIN, OUTPUT);
  digitalWrite(OLED_VEXT_PIN, LOW);
  delay(100);
#endif

  if (OLED_RST_PIN < 0) {
    return;
  }

  pinMode(OLED_RST_PIN, OUTPUT);
  digitalWrite(OLED_RST_PIN, HIGH);
  delay(10);
  digitalWrite(OLED_RST_PIN, LOW);
  delay(20);
  digitalWrite(OLED_RST_PIN, HIGH);
  delay(50);
}

// ------------------------- Barramento I2C -----------------------
bool scanBus(uint8_t sda, uint8_t scl, uint8_t &addr) {
  Wire.begin(sda, scl);
  Wire.setClock(100000);
  delay(5);

  uint8_t found = 0;
  uint8_t other = 0;

  for (uint8_t a = 0x08; a <= 0x77; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      if (a == 0x3C || a == 0x3D) {
        found = a;
      } else if (other == 0) {
        other = a;
      }
    }
    if ((a & 0x0F) == 0x0F) {
      yield();
    }
  }

  Wire.end();

  if (other) {
    Serial.printf("    outro dispositivo em 0x%02X\n", other);
  }
  if (found) {
    addr = found;
  }
  return found != 0;
}

bool detectOled(bool verbose) {
  for (size_t i = 0; i < sizeof(I2C_CANDIDATES) / sizeof(I2C_CANDIDATES[0]);
       i++) {
    const I2CPair &c = I2C_CANDIDATES[i];

    if (verbose) {
      Serial.printf("  SDA=GPIO%u SCL=GPIO%u (%s)... ", (unsigned)c.sda,
                    (unsigned)c.scl, c.name);
    }

    uint8_t addr = 0;
    if (!scanBus(c.sda, c.scl, addr)) {
      if (verbose) {
        Serial.println("sem resposta");
      }
      continue;
    }

    if (verbose) {
      Serial.printf("OLED em 0x%02X\n", addr);
    }

    oledSda = (int8_t)c.sda;
    oledScl = (int8_t)c.scl;
    oledAddr = addr;

    // Reabre o barramento nos pinos encontrados. O ultimo parametro
    // "false" impede a biblioteca de chamar Wire.begin() sem pinos.
    Wire.begin(oledSda, oledScl);
    Wire.setClock(I2C_CLOCK);

    if (display.begin(SSD1306_SWITCHCAPVCC, oledAddr, true, false)) {
      display.clearDisplay();
      display.display();
      oledOk = true;
      return true;
    }

    Serial.println("    dispositivo respondeu, mas o SSD1306 nao inicializou");
    Wire.end();
  }

  oledOk = false;
  return false;
}

// --------------------------- Interface --------------------------
void drawHeader(const char *title, const char *right) {
  display.fillRect(1, 1, SCREEN_WIDTH - 2, 11, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK);
  display.setTextSize(1);
  display.setCursor(4, 3);
  display.print(title);

  if (right) {
    int16_t w = (int16_t)strlen(right) * 6;
    display.setCursor(SCREEN_WIDTH - 5 - w, 3);
    display.print(right);
  }

  display.setTextColor(SSD1306_WHITE);
}

void drawStatusPage() {
  char uptime[20];
  formatUptime(uptime, sizeof(uptime));

  display.clearDisplay();
  display.drawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  drawHeader("ESP32 OLED TEST", "1/3");

  oledPrintf(4, 15, "I2C: 0x%02X", oledAddr);
  oledPrintf(4, 25, "SDA%u  SCL%u", (unsigned)oledSda, (unsigned)oledScl);
  oledPrintf(4, 35, "WiFi: %d redes", (int)wifiCount);
  oledPrintf(4, 45, "RAM: %lu KB",
             (unsigned long)(ESP.getFreeHeap() / 1024UL));
  oledPrintf(4, 55, "Uptime: %s", uptime);

  display.display();
}

void drawSystemPage() {
  char sdk[16];
  snprintf(sdk, sizeof(sdk), "%s", ESP.getSdkVersion());

  display.clearDisplay();
  display.drawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  drawHeader("SISTEMA", "2/3");

  display.setCursor(4, 15);
  display.print(chipModel);
  oledPrintf(4, 25, "Cores: %u @ %lu MHz", (unsigned)ESP.getChipCores(),
             (unsigned long)ESP.getCpuFreqMHz());
  oledPrintf(4, 35, "Flash: %lu MB",
             (unsigned long)(ESP.getFlashChipSize() / (1024UL * 1024UL)));
  oledPrintf(4, 45, "SDK: %s", sdk);
  oledPrintf(4, 55, "MAC: %s", macPlain);

  display.display();
}

void drawVideoPage() {
  uint16_t pct = (uint16_t)((millis() / 50UL) % 101UL);

  display.clearDisplay();
  display.drawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  drawHeader("TESTE DE VIDEO", "3/3");

  // Barra de progresso
  display.drawRect(4, 16, 120, 11, SSD1306_WHITE);
  uint16_t fill = (uint16_t)((pct * 116UL) / 100UL);
  if (fill > 0) {
    display.fillRect(6, 18, fill, 7, SSD1306_WHITE);
  }
  oledPrintf(4, 31, "Progresso: %u%%", (unsigned)pct);

  // Quadrado animado
  uint16_t x = (uint16_t)(4 + ((millis() / 20UL) % 116UL));
  display.fillRect(x, 43, 8, 8, SSD1306_WHITE);
  display.drawFastHLine(4, 52, 120, SSD1306_WHITE);

  oledPrintf(4, 55, "BOOT: %s", bootPressed ? "PRESSIONADO" : "solto");

  display.display();
}

void drawScanScreen(uint8_t step) {
  static const char spinner[] = "|/-\\";

  display.clearDisplay();
  display.drawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  drawHeader("TESTE DE WIFI", "WiFi");

  display.setCursor(4, 18);
  display.print("Escaneando redes...");

  display.setTextSize(2);
  display.setCursor(60, 31);
  display.print(spinner[step & 3]);
  display.setTextSize(1);

  display.setCursor(4, 52);
  display.print("Aguarde ~5 segundos");
  display.display();
}

void drawPage() {
  if (!oledOk) {
    return;
  }

  switch (screenPage) {
    case 0:
      drawStatusPage();
      break;
    case 1:
      drawSystemPage();
      break;
    default:
      drawVideoPage();
      break;
  }
}

void initDisplayUi() {
  display.setRotation(0);
  display.setTextWrap(false);
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.clearDisplay();
  display.display();
}

void oledBootTest() {
  display.clearDisplay();
  display.drawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  display.fillRect(2, 2, SCREEN_WIDTH - 4, 11, SSD1306_WHITE);

  display.setTextColor(SSD1306_BLACK);
  display.setCursor(4, 4);
  display.print("TESTE DE HARDWARE");

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(34, 22);
  display.print("ESP32");

  display.setTextSize(1);
  display.setCursor(28, 44);
  display.print("OLED SSD1306");
  display.setCursor(22, 54);
  display.print("Projeto RB2374");
  display.display();
  delay(1500);

  // Teste de todos os pixels
  display.fillScreen(SSD1306_WHITE);
  display.display();
  delay(250);
  display.fillScreen(SSD1306_BLACK);
  display.display();
  delay(250);
  display.invertDisplay(true);
  delay(300);
  display.invertDisplay(false);

  display.clearDisplay();
  display.display();
}

// ---------------------------- WiFi ------------------------------
bool scanWiFi() {
  Serial.println();
  Serial.println("=== Teste de WiFi ===");
  Serial.println("Escaneando redes...");

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);

  int16_t res = WiFi.scanNetworks(true, true);  // async, inclui ocultas
  if (res == WIFI_SCAN_FAILED) {
    Serial.println("Falha ao iniciar o scan de WiFi.");
    wifiCount = -1;
    return false;
  }

  uint8_t step = 0;
  while ((res = WiFi.scanComplete()) == WIFI_SCAN_RUNNING) {
    if (oledOk) {
      drawScanScreen(step++);
    }
    delay(100);
    yield();
  }

  if (res < 0) {
    Serial.printf("Scan de WiFi falhou (codigo %d).\n", (int)res);
    wifiCount = -1;
    return false;
  }

  wifiCount = res;
  Serial.printf("Redes encontradas: %d\n", (int)wifiCount);

  wifiBestSsid[0] = '\0';
  wifiBestRssi = -127;

  int shown = wifiCount < 10 ? wifiCount : 10;
  for (int i = 0; i < shown; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) {
      ssid = "<oculta>";
    }

    Serial.printf("  %2d) %-32s RSSI %4d dBm  canal %2d  %s\n", i + 1,
                  ssid.c_str(), (int)WiFi.RSSI(i), (int)WiFi.channel(i),
                  WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "aberta"
                                                           : "protegida");

    if (ssid != "<oculta>" && wifiBestSsid[0] == '\0') {
      snprintf(wifiBestSsid, sizeof(wifiBestSsid), "%s", ssid.c_str());
      wifiBestRssi = WiFi.RSSI(i);
    }
  }

  if (wifiCount > shown) {
    Serial.printf("  ... e mais %d redes\n", wifiCount - shown);
  }

  if (wifiBestSsid[0] == '\0') {
    snprintf(wifiBestSsid, sizeof(wifiBestSsid), "(nenhuma)");
  }

  Serial.printf("Rede mais forte: %s (%ld dBm)\n", wifiBestSsid,
                (long)wifiBestRssi);
  WiFi.scanDelete();
  return true;
}

// ------------------------ Serial / comandos ---------------------
void printHelp() {
  Serial.println("Comandos disponiveis:");
  Serial.println("  h/? - esta ajuda");
  Serial.println("  i   - re-escanear I2C e reinicializar o OLED");
  Serial.println("  w   - re-escanear redes WiFi");
  Serial.println("  b   - piscar o LED onboard");
  Serial.println("  d   - executar padroes de teste no display");
  Serial.println("  s   - imprimir status");
  Serial.println("  r   - reiniciar o ESP32");
}

void printStatus() {
  Serial.println("--- STATUS ---");
  Serial.printf("Uptime: %lu s\n", (unsigned long)(millis() / 1000UL));
  Serial.printf("Heap livre: %lu bytes\n", (unsigned long)ESP.getFreeHeap());

  Serial.printf("OLED: %s", oledOk ? "OK" : "nao encontrado");
  if (oledOk) {
    Serial.printf(" (0x%02X, SDA=%d, SCL=%d)", oledAddr, (int)oledSda,
                  (int)oledScl);
  }
  Serial.println();

  Serial.printf("WiFi: %d redes, mais forte: %s (%ld dBm)\n", (int)wifiCount,
                wifiBestSsid, (long)wifiBestRssi);
  Serial.printf("BOOT: %s\n", bootPressed ? "pressionado" : "solto");
}

void displayPatternTest() {
  if (!oledOk) {
    Serial.println("OLED nao disponivel.");
    return;
  }

  Serial.println("Executando padroes de teste no OLED...");

  display.clearDisplay();
  display.drawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  display.drawCircle(64, 32, 20, SSD1306_WHITE);
  display.drawLine(0, 0, 127, 63, SSD1306_WHITE);
  display.drawLine(0, 63, 127, 0, SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(22, 24);
  display.print("OLED");
  display.display();
  delay(2000);

  display.invertDisplay(true);
  delay(300);
  display.invertDisplay(false);

  display.fillScreen(SSD1306_WHITE);
  display.display();
  delay(250);
  display.fillScreen(SSD1306_BLACK);
  display.display();
  delay(250);

  display.clearDisplay();
  display.display();
  Serial.println("Padroes de teste concluidos.");
}

void rescanI2C() {
  Serial.println("Re-escaneando I2C...");
  oledOk = false;
  Wire.end();
  delay(50);

  pulseOledReset();

  if (detectOled(true)) {
    initDisplayUi();
    screenPage = 0;
    drawPage();
    Serial.println("OLED reinicializado.");
  } else {
    Serial.println("OLED nao encontrado no re-scan.");
  }
}

void handleSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();

    if (c == '\r') {
      continue;
    }

    if (c == '\n') {
      serialCmd.trim();
      if (serialCmd.length() > 0) {
        char cmd = (char)tolower(serialCmd[0]);
        switch (cmd) {
          case 'h':
          case '?':
            printHelp();
            break;
          case 'i':
            rescanI2C();
            break;
          case 'w':
            scanWiFi();
            if (oledOk) {
              screenPage = 0;
              lastPageSwitch = millis();
              drawPage();
            }
            break;
          case 'b':
            blinkLed(5);
            Serial.println("LED: 5 piscadas.");
            break;
          case 'd':
            displayPatternTest();
            break;
          case 's':
            printStatus();
            break;
          case 'r':
            Serial.println("Reiniciando...");
            delay(200);
            ESP.restart();
            break;
          default:
            Serial.printf("Comando '%c' desconhecido. Use 'h' para ajuda.\n",
                          cmd);
            break;
        }
      }
      serialCmd = "";
    } else if (serialCmd.length() < 32) {
      serialCmd += c;
    }
  }
}

void pollButton() {
  bool raw = digitalRead(BOOT_BTN_PIN);

  if (raw != lastBootReading) {
    lastBootReading = raw;
    bootChangedAt = millis();
  }

  if (millis() - bootChangedAt > 30) {
    bool pressed = (raw == LOW);
    if (pressed && !bootPressed) {
      bootPressed = true;
      Serial.println("BOOT pressionado!");
    } else if (!pressed && bootPressed) {
      bootPressed = false;
      Serial.println("BOOT solto.");
    }
  }
}

// ----------------------------- Setup ----------------------------
void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(300);

  Serial.println();
  Serial.println("==============================================");
  Serial.println(" ESP32 + OLED 0.96\" - Teste de hardware");
  Serial.println(" Projeto RB2374 - Porta COM7");
  Serial.println("==============================================");

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  pinMode(BOOT_BTN_PIN, INPUT_PULLUP);

  snprintf(chipModel, sizeof(chipModel), "%s", ESP.getChipModel());

  uint16_t chipRev = ESP.getChipRevision();
  char revText[8];
  if (chipRev >= 100) {
    snprintf(revText, sizeof(revText), "%u.%u", chipRev / 100, chipRev % 100);
  } else {
    snprintf(revText, sizeof(revText), "%u", chipRev);
  }

  Serial.printf("Chip: %s rev %s, %u core(s) @ %lu MHz\n", chipModel, revText,
                (unsigned)ESP.getChipCores(),
                (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("Flash: %lu MB\n",
                (unsigned long)(ESP.getFlashChipSize() / (1024UL * 1024UL)));
  Serial.printf("ESP-IDF: %s\n", ESP.getSdkVersion());
  Serial.printf("Heap livre: %lu bytes\n", (unsigned long)ESP.getFreeHeap());

  WiFi.mode(WIFI_STA);
  readMac();
  Serial.printf("MAC WiFi: %s\n", macStr);

  Serial.println();
  Serial.println("Resetando o OLED...");
  pulseOledReset();

  Serial.println("Procurando OLED SSD1306 no barramento I2C...");
  if (detectOled(true)) {
    Serial.printf("OLED OK: endereco 0x%02X, SDA=GPIO%d, SCL=GPIO%d\n",
                  oledAddr, (int)oledSda, (int)oledScl);
    initDisplayUi();
    oledBootTest();
  } else {
    Serial.println("OLED NAO encontrado. Teste continua apenas via serial.");
    Serial.println("Verifique os pinos SDA/SCL e o endereco 0x3C/0x3D.");
  }

  Serial.println();
  Serial.println("Testando LED onboard (GPIO2)...");
  blinkLed(3);
  Serial.println("LED: piscou 3 vezes (se a placa tiver LED em GPIO2).");

  Serial.println("Botao BOOT (GPIO0): pressione para testar.");

  if (scanWiFi()) {
    Serial.printf("WiFi OK: %d redes. Mais forte: %s (%ld dBm)\n",
                  (int)wifiCount, wifiBestSsid, (long)wifiBestRssi);
  } else {
    Serial.println("WiFi: falha no scan.");
  }

  if (oledOk) {
    screenPage = 0;
    lastPageSwitch = millis();
    lastPageRefresh = millis();
    drawPage();
  }

  Serial.println();
  Serial.println("Teste inicial concluido.");
  Serial.println("Comandos: h=ajuda i=I2C w=WiFi b=LED d=display s=status r=reset");
  Serial.println();
}

// ----------------------------- Loop -----------------------------
void loop() {
  uint32_t now = millis();

  handleSerial();
  pollButton();

  if (oledOk) {
    if (now - lastPageSwitch >= 5000UL) {
      lastPageSwitch = now;
      screenPage = (screenPage + 1) % 3;
      lastPageRefresh = now;
      drawPage();
    } else {
      uint32_t interval = (screenPage == 2) ? 100UL : 1000UL;
      if (now - lastPageRefresh >= interval) {
        lastPageRefresh = now;
        drawPage();
      }
    }
  }

  if (now - lastHeartbeat >= 5000UL) {
    lastHeartbeat = now;
    Serial.printf("[%lu s] heap=%lu WiFi=%d OLED=%s BOOT=%s\n",
                  (unsigned long)(now / 1000UL),
                  (unsigned long)ESP.getFreeHeap(), (int)wifiCount,
                  oledOk ? "OK" : "OFF",
                  bootPressed ? "PRESS" : "solto");
  }

  delay(10);
}
