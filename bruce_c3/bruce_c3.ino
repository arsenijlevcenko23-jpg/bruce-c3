#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

#define TFT_CS    7
#define TFT_DC    3
#define TFT_RST   2
#define TFT_MOSI  6
#define TFT_SCLK  4

#define JOY_X     0
#define JOY_Y     1
#define JOY_SW    10

#define C_BG      0x0000
#define C_BRUCE   0x981F
#define C_PINK    0xF813
#define C_DARK    0x18E3
#define C_WHITE   0xFFFF
#define C_GREEN   0x07E0
#define C_CYAN    0x07FF
#define C_YELLOW  0xFFE0

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);

enum State { STATE_CAROUSEL, STATE_SUBMENU, STATE_APP };
State currentState = STATE_CAROUSEL;

int mainIndex = 0;
int subIndex = 0;
int currentTheme = 0;
uint16_t accentColor = C_BRUCE;

const int MAIN_COUNT = 5;
const char* mainTitles[MAIN_COUNT] = {
  "Wi-Fi",
  "Bluetooth",
  "Радио / ИК",
  "Утилиты",
  "Настройки"
};

String utf8rus(String source) {
  int i, k;
  String target;
  unsigned char n;
  char m[2] = { '0', '\0' };
  k = source.length();
  i = 0;
  while (i < k) {
    n = source[i];
    i++;
    if (n >= 0xC0) {
      switch (n) {
        case 0xD0: {
          n = source[i]; i++;
          if (n == 0x81) { n = 0xF0; break; }
          if (n >= 0x90 && n <= 0xBF) n = n - 0x10;
          break;
        }
        case 0xD1: {
          n = source[i]; i++;
          if (n == 0x91) { n = 0xF1; break; }
          if (n >= 0x80 && n <= 0x8F) n = n + 0x60;
          break;
        }
      }
    }
    m[0] = n;
    target = target + String(m);
  }
  return target;
}

void printRus(String text) {
  tft.print(utf8rus(text));
}

int rusLen(String text) {
  return utf8rus(text).length();
}

void drawStatusBar() {
  int w = tft.width();
  tft.fillRect(0, 0, w, 16, C_DARK);
  tft.drawFastHLine(0, 16, w, accentColor);

  tft.setTextColor(accentColor);
  tft.setTextSize(1);
  tft.setCursor(4, 4);
  printRus("БРЮС");

  unsigned long sec = millis() / 1000;
  int mins = (sec / 60) % 60;
  int secs = sec % 60;
  tft.setTextColor(C_WHITE);
  tft.setCursor(w / 2 - 14, 4);
  if (mins < 10) tft.print("0");
  tft.print(mins);
  tft.print(":");
  if (secs < 10) tft.print("0");
  tft.print(secs);

  int bx = w - 22;
  tft.drawRect(bx, 4, 16, 8, C_WHITE);
  tft.fillRect(bx + 16, 6, 2, 4, C_WHITE);
  tft.fillRect(bx + 2, 6, 12, 4, C_GREEN);
}

void drawIcon(int index, int cx, int cy) {
  tft.drawRoundRect(cx - 26, cy - 22, 52, 44, 8, accentColor);
  tft.drawRoundRect(cx - 25, cy - 21, 50, 42, 7, C_PINK);

  if (index == 0) {
    tft.fillCircle(cx, cy + 10, 3, C_WHITE);
    tft.drawCircle(cx, cy + 10, 9, accentColor);
    tft.drawCircle(cx, cy + 10, 15, C_PINK);
    tft.drawCircle(cx, cy + 10, 21, C_WHITE);
    tft.fillRect(cx - 22, cy + 11, 44, 10, C_BG);
  } 
  else if (index == 1) {
    tft.drawLine(cx, cy - 14, cx, cy + 14, C_CYAN);
    tft.drawLine(cx, cy - 14, cx + 9, cy - 6, C_CYAN);
    tft.drawLine(cx + 9, cy - 6, cx - 8, cy + 7, C_CYAN);
    tft.drawLine(cx, cy + 14, cx + 9, cy + 6, C_CYAN);
    tft.drawLine(cx + 9, cy + 6, cx - 8, cy - 7, C_CYAN);
  } 
  else if (index == 2) {
    for (int r = 5; r <= 17; r += 6) {
      tft.drawCircle(cx, cy, r, C_YELLOW);
    }
    tft.fillCircle(cx, cy, 2, C_PINK);
  } 
  else if (index == 3) {
    tft.drawRect(cx - 12, cy - 10, 24, 20, C_GREEN);
    tft.setCursor(cx - 8, cy - 4);
    tft.setTextColor(C_GREEN);
    tft.print(">_");
  } 
  else if (index == 4) {
    tft.drawCircle(cx, cy, 10, C_WHITE);
    tft.drawCircle(cx, cy, 4, accentColor);
    tft.drawLine(cx - 14, cy, cx + 14, cy, C_WHITE);
    tft.drawLine(cx, cy - 14, cx, cy + 14, C_WHITE);
  }
}

void drawCarousel() {
  tft.fillScreen(C_BG);
  drawStatusBar();

  int w = tft.width();
  int h = tft.height();
  int cx = w / 2;
  int cy = h / 2 - 4;

  tft.fillTriangle(10, cy, 18, cy - 7, 18, cy + 7, accentColor);
  tft.fillTriangle(w - 10, cy, w - 18, cy - 7, w - 18, cy + 7, accentColor);

  drawIcon(mainIndex, cx, cy);

  tft.setTextSize(2);
  tft.setTextColor(C_WHITE);
  int titleW = rusLen(mainTitles[mainIndex]) * 12;
  tft.setCursor(cx - titleW / 2, cy + 28);
  printRus(mainTitles[mainIndex]);

  int startDots = cx - (MAIN_COUNT * 10) / 2;
  for (int i = 0; i < MAIN_COUNT; i++) {
    if (i == mainIndex) {
      tft.fillCircle(startDots + i * 10 + 4, h - 8, 3, C_PINK);
    } else {
      tft.drawCircle(startDots + i * 10 + 4, h - 8, 2, C_DARK);
    }
  }
}

void drawSubmenu() {
  tft.fillScreen(C_BG);
  drawStatusBar();

  const char* items[4];
  int count = 3;

  if (mainIndex == 0) {
    items[0] = "Поиск сетей Wi-Fi";
    items[1] = "График каналов";
    items[2] = "< Назад";
  } else if (mainIndex == 1) {
    items[0] = "Поиск Bluetooth";
    items[1] = "Радар сигналов";
    items[2] = "< Назад";
  } else if (mainIndex == 2) {
    items[0] = "ИК / Радио модули";
    items[1] = "Тест частоты";
    items[2] = "< Назад";
  } else if (mainIndex == 3) {
    items[0] = "Генератор паролей";
    items[1] = "Фонарик экрана";
    items[2] = "О системе ESP32";
    items[3] = "< Назад";
    count = 4;
  } else {
    items[0] = "Цвет темы меню";
    items[1] = "О прошивке Брюс";
    items[2] = "< Назад";
  }

  tft.setTextSize(1);
  tft.setTextColor(C_PINK);
  tft.setCursor(6, 20);
  tft.print(">> ");
  printRus(mainTitles[mainIndex]);

  for (int i = 0; i < count; i++) {
    int y = 34 + i * 20;
    if (i == subIndex) {
      tft.fillRoundRect(4, y - 3, tft.width() - 8, 17, 4, accentColor);
      tft.setTextColor(C_WHITE);
    } else {
      tft.setTextColor(0xBDF7);
    }
    tft.setCursor(10, y + 1);
    printRus(items[i]);
  }
}

void waitExit() {
  tft.setTextSize(1);
  tft.setTextColor(C_PINK);
  tft.setCursor(6, tft.height() - 10);
  printRus("[Нажми стик = Назад]");
  delay(300);
  while (digitalRead(JOY_SW) == HIGH) {
    delay(20);
  }
  delay(250);
  currentState = STATE_SUBMENU;
  drawSubmenu();
}

void appWifiScan() {
  tft.fillScreen(C_BG);
  drawStatusBar();
  tft.setCursor(6, 24);
  tft.setTextColor(C_YELLOW);
  printRus("Сканирую Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  int n = WiFi.scanNetworks();

  tft.fillScreen(C_BG);
  drawStatusBar();
  int maxLines = (tft.height() - 32) / 13;

  if (n == 0) {
    tft.setCursor(6, 26);
    tft.setTextColor(C_WHITE);
    printRus("Сети не найдены");
  } else {
    for (int i = 0; i < n && i < maxLines; i++) {
      int y = 22 + i * 13;
      tft.setCursor(4, y);
      tft.setTextColor(C_WHITE);
      String name = WiFi.SSID(i);
      if (name.length() > 12) name = name.substring(0, 12);
      tft.print(name);

      tft.setCursor(tft.width() - 56, y);
      tft.setTextColor(C_CYAN);
      tft.print(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "O" : "*");

      tft.setCursor(tft.width() - 44, y);
      tft.setTextColor(WiFi.RSSI(i) > -65 ? C_GREEN : C_YELLOW);
      tft.print(WiFi.RSSI(i));
      tft.print("dB");
    }
  }
  waitExit();
}

void appChannelGraph() {
  tft.fillScreen(C_BG);
  drawStatusBar();
  tft.setCursor(6, 22);
  tft.setTextColor(C_CYAN);
  printRus("Каналы Wi-Fi (1-13):");

  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  int chCount[14] = {0};

  for (int i = 0; i < n; i++) {
    int ch = WiFi.channel(i);
    if (ch >= 1 && ch <= 13) chCount[ch]++;
  }

  int baseLine = tft.height() - 24;
  int barW = (tft.width() - 20) / 13;

  for (int c = 1; c <= 13; c++) {
    int x = 10 + (c - 1) * barW;
    int hBar = chCount[c] * 14;
    if (hBar > baseLine - 38) hBar = baseLine - 38;
    if (hBar < 2) hBar = 2;

    tft.fillRect(x, baseLine - hBar, barW - 2, hBar, chCount[c] > 0 ? C_PINK : C_DARK);
    tft.setCursor(x, baseLine + 3);
    tft.setTextColor(C_WHITE);
    tft.print(c % 10);
  }
  waitExit();
}

void appBleScan() {
  tft.fillScreen(C_BG);
  drawStatusBar();
  tft.setCursor(6, 24);
  tft.setTextColor(C_CYAN);
  printRus("Поиск BLE (3 сек)...");

  BLEDevice::init("");
  BLEScan* pScan = BLEDevice::getScan();
  pScan->setActiveScan(true);
  BLEScanResults* res = pScan->start(3, false);

  tft.fillScreen(C_BG);
  drawStatusBar();
  int count = res->getCount();
  tft.setCursor(6, 20);
  tft.setTextColor(C_GREEN);
  printRus("Найдено BLE: ");
  tft.print(count);

  int maxLines = (tft.height() - 44) / 13;
  for (int i = 0; i < count && i < maxLines; i++) {
    BLEAdvertisedDevice dev = res->getDevice(i);
    tft.setCursor(6, 34 + i * 13);
    tft.setTextColor(C_WHITE);
    String mac = dev.getAddress().toString().c_str();
    tft.print(mac.substring(9));
    tft.setTextColor(C_YELLOW);
    tft.print(" ");
    tft.print(dev.getRSSI());
    tft.print("dBm");
  }
  pScan->clearResults();
  waitExit();
}

void appRadar() {
  tft.fillScreen(C_BG);
  drawStatusBar();
  int cx = tft.width() / 2;
  int cy = tft.height() / 2 + 4;
  int maxR = min(cx, cy) - 18;

  for (int r = 10; r <= maxR; r += 11) {
    tft.drawCircle(cx, cy, r, C_GREEN);
  }
  tft.drawLine(cx - maxR, cy, cx + maxR, cy, C_GREEN);
  tft.drawLine(cx, cy - maxR, cx, cy + maxR, C_GREEN);

  tft.setTextSize(1);
  tft.setTextColor(C_PINK);
  tft.setCursor(6, tft.height() - 10);
  printRus("[Нажми стик = Назад]");
  delay(300);

  while (digitalRead(JOY_SW) == HIGH) {
    int rx = random(cx - maxR + 4, cx + maxR - 4);
    int ry = random(cy - maxR + 4, cy + maxR - 4);
    tft.fillCircle(rx, ry, 2, C_YELLOW);
    delay(200);
    tft.fillCircle(rx, ry, 2, C_BG);
  }
  delay(250);
  currentState = STATE_SUBMENU;
  drawSubmenu();
}

void appPassGen() {
  tft.fillScreen(C_BG);
  drawStatusBar();
  const char charset[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!@#$%";
  String pass = "";
  for (int i = 0; i < 12; i++) {
    pass += charset[random(0, sizeof(charset) - 1)];
  }
  tft.setCursor(6, 28);
  tft.setTextColor(C_CYAN);
  printRus("Надёжный пароль:");
  tft.drawRoundRect(6, 44, tft.width() - 12, 28, 4, accentColor);
  tft.setCursor(12, 54);
  tft.setTextColor(C_GREEN);
  tft.print(pass);
  waitExit();
}

void appDeviceInfo() {
  tft.fillScreen(C_BG);
  drawStatusBar();
  tft.setTextColor(C_WHITE);
  tft.setCursor(6, 24); printRus("Прошивка: БРЮС-C3");
  tft.setCursor(6, 38); printRus("Плата: ESP32-C3 Mini");
  tft.setCursor(6, 52); printRus("ОЗУ своб: "); tft.print(ESP.getFreeHeap() / 1024); printRus(" КБ");
  tft.setCursor(6, 66); printRus("Память: "); tft.print(ESP.getFlashChipSize() / 1048576); printRus(" МБ");
  tft.setCursor(6, 80); tft.print("MAC: "); tft.print(WiFi.macAddress().substring(9));
  waitExit();
}

void launchApp() {
  currentState = STATE_APP;
  if (mainIndex == 0) {
    if (subIndex == 0) appWifiScan();
    else if (subIndex == 1) appChannelGraph();
    else { currentState = STATE_CAROUSEL; drawCarousel(); }
  } 
  else if (mainIndex == 1) {
    if (subIndex == 0) appBleScan();
    else if (subIndex == 1) appRadar();
    else { currentState = STATE_CAROUSEL; drawCarousel(); }
  } 
  else if (mainIndex == 2) {
    if (subIndex == 0 || subIndex == 1) {
      tft.fillScreen(C_BG);
      drawStatusBar();
      tft.setCursor(6, 28); tft.setTextColor(C_YELLOW);
      printRus("Подключите ИК-диод");
      tft.setCursor(6, 44); tft.setTextColor(C_WHITE);
      printRus("или модуль CC1101");
      waitExit();
    } else { currentState = STATE_CAROUSEL; drawCarousel(); }
  } 
  else if (mainIndex == 3) {
    if (subIndex == 0) appPassGen();
    else if (subIndex == 1) {
      tft.fillScreen(C_WHITE);
      delay(300);
      while (digitalRead(JOY_SW) == HIGH) delay(20);
      delay(250);
      currentState = STATE_SUBMENU;
      drawSubmenu();
    }
    else if (subIndex == 2) appDeviceInfo();
    else { currentState = STATE_CAROUSEL; drawCarousel(); }
  } 
  else if (mainIndex == 4) {
    if (subIndex == 0) {
      currentTheme = (currentTheme + 1) % 3;
      if (currentTheme == 0) accentColor = C_BRUCE;
      else if (currentTheme == 1) accentColor = C_GREEN;
      else accentColor = 0xF800;
      currentState = STATE_SUBMENU;
      drawSubmenu();
    } else if (subIndex == 1) {
      tft.fillScreen(C_BG);
      drawStatusBar();
      tft.setCursor(6, 28); tft.setTextColor(accentColor);
      printRus("БРЮС РУС ВЕРСИЯ");
      tft.setCursor(6, 44); tft.setTextColor(C_WHITE);
      printRus("ESP32-C3 + ST7735");
      waitExit();
    } else { currentState = STATE_CAROUSEL; drawCarousel(); }
  }
}

void bootAnimation() {
  tft.fillScreen(C_BG);
  int cx = tft.width() / 2;
  int cy = tft.height() / 2;

  tft.setTextSize(2);
  tft.setTextColor(accentColor);
  tft.setCursor(cx - 24, cy - 16);
  printRus("БРЮС");

  tft.setTextSize(1);
  tft.setTextColor(C_PINK);
  tft.setCursor(cx - 42, cy + 6);
  printRus("РУССКАЯ ВЕРСИЯ");

  for (int i = 0; i <= 100; i += 5) {
    tft.drawRect(cx - 50, cy + 22, 100, 6, C_WHITE);
    tft.fillRect(cx - 48, cy + 24, (96 * i) / 100, 2, C_GREEN);
    delay(25);
  }
}

void setup() {
  pinMode(JOY_SW, INPUT_PULLUP);
  randomSeed(analogRead(0));

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.cp437(true);

  bootAnimation();
  drawCarousel();
}

void loop() {
  int xVal = analogRead(JOY_X);
  int yVal = analogRead(JOY_Y);
  bool click = (digitalRead(JOY_SW) == LOW);

  if (currentState == STATE_CAROUSEL) {
    if (xVal < 1000) {
      mainIndex = (mainIndex - 1 + MAIN_COUNT) % MAIN_COUNT;
      drawCarousel();
      delay(200);
    } else if (xVal > 3000) {
      mainIndex = (mainIndex + 1) % MAIN_COUNT;
      drawCarousel();
      delay(200);
    } else if (click) {
      subIndex = 0;
      currentState = STATE_SUBMENU;
      drawSubmenu();
      delay(250);
    }
  } 
  else if (currentState == STATE_SUBMENU) {
    int maxSub = (mainIndex == 3) ? 4 : 3;
    if (yVal < 1000) {
      subIndex = (subIndex - 1 + maxSub) % maxSub;
      drawSubmenu();
      delay(180);
    } else if (yVal > 3000) {
      subIndex = (subIndex + 1) % maxSub;
      drawSubmenu();
      delay(180);
    } else if (click) {
      delay(200);
      launchApp();
    }
  }
}
