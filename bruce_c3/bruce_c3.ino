#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

// Данные твоей точки доступа на телефоне:
const char* wifi_ssid = "Galaxy A16";
const char* wifi_pass = "12345678";

// Пины красного экрана 1.8" ST7735
#define TFT_CS    7
#define TFT_DC    3
#define TFT_RST   2
#define TFT_MOSI  6
#define TFT_SCLK  4

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);
WebServer server(80);

// Размер кадра 120x68
#define FRAME_W 120
#define FRAME_H 68
uint16_t frameBuffer[FRAME_W * FRAME_H];

const char* webApp = R"rawliteral(
<!DOCTYPE html>
<html lang="ru">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>YouTube -> ESP32 Stream</title>
  <style>
    body { background: #0f0f0f; color: #fff; font-family: sans-serif; margin: 0; padding: 12px; text-align: center; }
    .header { color: #ff0033; font-size: 20px; font-weight: bold; margin-bottom: 10px; }
    .card { background: #1e1e1e; border-radius: 12px; padding: 14px; max-width: 420px; margin: 0 auto 12px auto; }
    input[type=text] { width: 92%; padding: 10px; border-radius: 8px; border: 1px solid #444; background: #111; color: #fff; margin-bottom: 10px; font-size: 14px; }
    button { background: #ff0033; color: #fff; border: none; padding: 12px; border-radius: 8px; font-size: 14px; font-weight: bold; cursor: pointer; width: 100%; margin-bottom: 8px; }
    button.sec { background: #333; }
    iframe, video { width: 100%; border-radius: 8px; margin-top: 8px; background: #000; }
    #stat { font-size: 12px; color: #00e676; margin-top: 6px; }
  </style>
</head>
<body>
  <div class="header">▶ YouTube -> Экран ESP32</div>

  <div class="card">
    <input type="text" id="ytUrl" placeholder="Вставь ссылку на YouTube">
    <button onclick="loadYT()">1. Запустить YouTube со звуком</button>
    <div id="playerBox"></div>
    <br>
    <button class="sec" onclick="startScreenShare()">2. Транслировать на экран ESP32</button>
    <div id="stat">Готово к работе</div>
  </div>

  <div class="card">
    <div style="font-size:12px; color:#aaa; margin-bottom:6px;">Или видео с телефона (максимальный FPS):</div>
    <input type="file" id="vidFile" accept="video/*" onchange="playLocalVideo()">
    <video id="localVid" controls playsinline style="display:none;"></video>
  </div>

  <div class="card">
    <div style="font-size:12px; color:#aaa; margin-bottom:6px;">Обновление прошивки по Wi-Fi (.bin):</div>
    <form method="POST" action="/update" enctype="multipart/form-data">
      <input type="file" name="update" accept=".bin" required><br><br>
      <button class="sec" type="submit">Прошить по Wi-Fi</button>
    </form>
  </div>

  <canvas id="cnv" width="120" height="68" style="display:none;"></canvas>

  <script>
    let streaming = false;
    const cnv = document.getElementById('cnv');
    const ctx = cnv.getContext('2d', { willReadFrequently: true });

    function extractID(url) {
      let m = url.match(/(?:v=|\/|youtu\.be\/|shorts\/)([0-9A-Za-z_-]{11})/);
      return m ? m[1] : null;
    }

    function loadYT() {
      let url = document.getElementById('ytUrl').value;
      let id = extractID(url);
      if (!id) { alert('Неверная ссылка на YouTube!'); return; }
      document.getElementById('playerBox').innerHTML =
        `<iframe height="200" src="https://youtube.com{id}?autoplay=1&playsinline=1" frameborder="0" allow="autoplay; encrypted-media" allowfullscreen></iframe>`;
      document.getElementById('stat').innerText = 'Ролик запущен! Нажми кнопку 2 для передачи на экран.';
    }

    function playLocalVideo() {
      let file = document.getElementById('vidFile').files[0];
      if (!file) return;
      let vid = document.getElementById('localVid');
      vid.style.display = 'block';
      vid.src = URL.createObjectURL(file);
      vid.play();
      streaming = true;
      sendVideoElement(vid);
    }

    async function startScreenShare() {
      try {
        let stream = await navigator.mediaDevices.getDisplayMedia({ video: true });
        let vid = document.createElement('video');
        vid.srcObject = stream;
        await vid.play();
        streaming = true;
        sendVideoElement(vid);
      } catch (e) {
        document.getElementById('stat').innerText = 'Выбери видеофайл ниже для прямой трансляции!';
      }
    }

    async function sendVideoElement(vid) {
      let frames = 0;
      let t0 = performance.now();
      while (streaming && !vid.paused && !vid.ended) {
        ctx.drawImage(vid, 0, 0, 120, 68);
        let img = ctx.getImageData(0, 0, 120, 68).data;
        let buf = new Uint8Array(120 * 68 * 2);
        let j = 0;
        for (let i = 0; i < img.length; i += 4) {
          let rgb565 = ((img[i] & 0xF8) << 8) | ((img[i + 1] & 0xFC) << 3) | (img[i + 2] >> 3);
          buf[j++] = (rgb565 >> 8) & 0xFF;
          buf[j++] = rgb565 & 0xFF;
        }
        try {
          await fetch('/frame', { method: 'POST', body: buf });
          frames++;
          let dt = (performance.now() - t0) / 1000;
          if (dt >= 1.0) {
            document.getElementById('stat').innerText = 'Трансляция: ' + Math.round(frames / dt) + ' FPS';
            frames = 0;
            t0 = performance.now();
          }
        } catch (err) {}
      }
    }
  </script>
</body>
</html>
)rawliteral";

void setup() {
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(0x0000);

  tft.setTextColor(0xFFE0);
  tft.setTextSize(1);
  tft.setCursor(6, 10);
  tft.print("Connecting to Phone...");
  tft.setCursor(6, 24);
  tft.print(wifi_ssid);

  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm); // Исправление для антенны ESP32-C3 SuperMini
  WiFi.begin(wifi_ssid, wifi_pass);

  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 30) {
    delay(500);
    tft.print(".");
    tries++;
  }

  tft.fillScreen(0x0000);
  tft.fillRect(0, 0, 160, 18, 0x18E3);
  tft.fillRoundRect(4, 3, 18, 12, 3, 0xF800);
  tft.fillTriangle(11, 6, 11, 12, 16, 9, 0xFFFF);
  tft.setTextColor(0xFFFF);
  tft.setCursor(26, 5);
  tft.print("YouTube Ready");

  tft.drawRect(18, 24, 124, 72, 0x4208);
  tft.setTextColor(0x07E0);
  tft.setCursor(6, 106);

  if (WiFi.status() == WL_CONNECTED) {
    tft.print("Open: http://");
    tft.print(WiFi.localIP());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    WiFi.softAP("MINI-YOUTUBE", "12345678");
    tft.print("AP: 192.168.4.1");
  }

  server.on("/", HTTP_GET, []() { server.send(200, "text/html", webApp); });

  server.on("/frame", HTTP_POST, []() {
    if (server.hasArg("plain")) {
      String body = server.arg("plain");
      if (body.length() == FRAME_W * FRAME_H * 2) {
        const uint8_t* raw = (const uint8_t*)body.c_str();
        for (int i = 0; i < FRAME_W * FRAME_H; i++) {
          frameBuffer[i] = (raw[i * 2] << 8) | raw[i * 2 + 1];
        }
        tft.drawRGBBitmap(20, 26, frameBuffer, FRAME_W, FRAME_H);
      }
    }
    server.send(200, "text/plain", "OK");
  });

  server.on("/update", HTTP_POST, []() {
    server.send(200, "text/plain", Update.hasError() ? "Error" : "OK! Rebooting...");
    delay(1000);
    ESP.restart();
  }, []() {
    HTTPUpload& upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) Update.begin(UPDATE_SIZE_UNKNOWN);
    else if (upload.status == UPLOAD_FILE_WRITE) Update.write(upload.buf, upload.currentSize);
    else if (upload.status == UPLOAD_FILE_END) Update.end(true);
  });

  server.begin();
}

void loop() {
  server.handleClient();
}
