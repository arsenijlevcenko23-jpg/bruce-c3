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

// Аппаратный SPI (в 5 раз быстрее, убирает зависания на полном экране)
Adafruit_ST7735 tft = Adafruit_ST7735(&SPI, TFT_CS, TFT_DC, TFT_RST);
WebServer server(80);

// Буфер под полный экран ST7735 (160x128)
#define MAX_W 160
#define MAX_H 128
uint16_t frameBuffer[MAX_W * MAX_H];

unsigned long idleTimer = 0;
bool idleVisible = false;

void drawIdleScreen() {
  tft.fillScreen(0x0000);
  tft.fillRect(0, 0, 160, 18, 0x18E3);
  tft.fillRoundRect(4, 3, 18, 12, 3, 0xF800);
  tft.fillTriangle(11, 6, 11, 12, 16, 9, 0xFFFF);
  tft.setTextColor(0xFFFF);
  tft.setTextSize(1);
  tft.setCursor(26, 5);
  tft.print("Stream Ready v4");

  tft.drawRect(18, 24, 124, 72, 0x4208);
  tft.setTextColor(0x07E0);
  tft.setCursor(6, 106);

  if (WiFi.status() == WL_CONNECTED) {
    tft.print("IP: ");
    tft.print(WiFi.localIP());
  } else {
    tft.print("AP: 192.168.4.1");
  }

  idleTimer = millis();
  idleVisible = true;
}

const char* webApp = R"rawliteral(
<!DOCTYPE html>
<html lang="ru">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>ESP32 Video Stream v4</title>
  <style>
    body { background: #0f0f0f; color: #fff; font-family: sans-serif; margin: 0; padding: 12px; text-align: center; }
    .header { color: #ff0033; font-size: 20px; font-weight: bold; margin-bottom: 10px; }
    .card { background: #1e1e1e; border-radius: 12px; padding: 14px; max-width: 420px; margin: 0 auto 12px auto; }
    input[type=text] { width: 92%; padding: 10px; border-radius: 8px; border: 1px solid #444; background: #111; color: #fff; margin-bottom: 10px; font-size: 14px; }
    button { background: #ff0033; color: #fff; border: none; padding: 11px; border-radius: 8px; font-size: 14px; font-weight: bold; cursor: pointer; width: 100%; margin-bottom: 8px; }
    button.sec { background: #333; }
    button.stop { background: #b71c1c; }
    button.fs { background: #1565c0; }
    button.base { background: #2e7d32; }
    .row { display: flex; gap: 8px; }
    .row button { width: 50%; }
    .slider-box { text-align: left; margin: 10px 0; background: #141414; padding: 10px; border-radius: 8px; }
    .slider-box label { display: flex; justify-content: space-between; font-size: 13px; color: #ddd; margin-bottom: 4px; }
    input[type=range] { width: 100%; accent-color: #ff0033; }
    iframe, video { width: 100%; border-radius: 8px; margin-top: 8px; background: #000; }
    #stat { font-size: 13px; color: #00e676; margin-top: 6px; font-weight: bold; }
  </style>
</head>
<body>
  <div class="header">▶ YouTube / VK -> ESP32</div>

  <div class="card">
    <input type="text" id="vidUrl" placeholder="Ссылка на YouTube, VK Видео или .mp4">
    <div class="row">
      <button onclick="loadOnlineVideo()">1. Открыть в окне</button>
      <button class="sec" onclick="openDirectTab()">Открыть в ВК/YT</button>
    </div>
    <div id="playerBox"></div>
    <br>
    <div class="row">
      <button class="fs" id="fsBtn" onclick="toggleFullscreen()">Экран: В окне</button>
      <button class="stop" onclick="stopStream()">⏹ Стоп видео</button>
    </div>
    <button class="sec" onclick="startScreenShare()">2. Транслировать экран на ESP32</button>
    <div id="stat">Готово к работе</div>
  </div>

  <div class="card">
    <div style="font-size:14px; font-weight:bold; color:#fff; margin-bottom:6px;">⚙ Настройки потока</div>
    <div class="slider-box">
      <label><span>Лимит кадров в сек (FPS):</span><b id="fpsVal">12 FPS</b></label>
      <input type="range" id="fpsRange" min="1" max="25" value="12" oninput="updateSliders()">
    </div>
    <div class="slider-box">
      <label><span>Качество (детализация):</span><b id="qualVal">100% (Чётко)</b></label>
      <input type="range" id="qualRange" min="1" max="3" value="3" oninput="updateSliders()">
    </div>
    <button class="base" onclick="applyBasePreset()">⚡ Базовая настройка (без лагов)</button>
  </div>

  <div class="card">
    <div style="font-size:13px; color:#ccc; margin-bottom:8px;">Видео с телефона (максимальный FPS):</div>
    <input type="file" id="vidFile" accept="video/*" onchange="playLocalVideo()">
    <video id="localVid" controls playsinline loop style="display:none;"></video>
  </div>

  <div class="card">
    <div style="font-size:13px; color:#ccc; margin-bottom:8px;">Онлайн обновление прошивки (.bin):</div>
    <form id="otaForm">
      <input type="file" id="otaFile" name="update" accept=".bin" required><br><br>
      <button class="sec" type="button" onclick="uploadOTA()">Прошить по Wi-Fi</button>
    </form>
    <div id="otaStat" style="font-size:12px; color:#ffeb3b; margin-top:6px;"></div>
  </div>

  <canvas id="cnv" width="120" height="68" style="display:none;"></canvas>

  <script>
    let streaming = false;
    let isFullscreen = false;
    let currentVideoEl = null;
    let activeStream = null;
    let targetFps = 12;
    let qualityLevel = 3; // 1 = низкое (быстро), 2 = среднее, 3 = 100%

    const cnv = document.getElementById('cnv');
    const ctx = cnv.getContext('2d', { willReadFrequently: true });

    function updateSliders() {
      targetFps = parseInt(document.getElementById('fpsRange').value);
      qualityLevel = parseInt(document.getElementById('qualRange').value);
      document.getElementById('fpsVal').innerText = targetFps + ' FPS';
      const qNames = { 1: '50% (Супер-скорость)', 2: '75% (Баланс)', 3: '100% (Чётко)' };
      document.getElementById('qualVal').innerText = qNames[qualityLevel];
    }

    function applyBasePreset() {
      document.getElementById('fpsRange').value = 10;
      document.getElementById('qualRange').value = 2;
      updateSliders();
      if (isFullscreen) toggleFullscreen();
      document.getElementById('stat').innerText = 'Применена базовая настройка (10 FPS, баланс)!';
    }

    function toggleFullscreen() {
      isFullscreen = !isFullscreen;
      document.getElementById('fsBtn').innerText = isFullscreen ? 'Экран: На весь (160x128)' : 'Экран: В окне (120x68)';
    }

    async function stopStream() {
      streaming = false;
      if (currentVideoEl) currentVideoEl.pause();
      if (activeStream) {
        activeStream.getTracks().forEach(t => t.stop());
        activeStream = null;
      }
      document.getElementById('stat').innerText = 'Трансляция остановлена';
      try { await fetch('/stop'); } catch (e) {}
    }

    function openDirectTab() {
      let url = document.getElementById('vidUrl').value.trim();
      if (!url) { alert('Вставь ссылку!'); return; }
      window.open(url, '_blank');
    }

    function loadOnlineVideo() {
      let url = document.getElementById('vidUrl').value.trim();
      let box = document.getElementById('playerBox');
      if (!url) { alert('Вставь ссылку!'); return; }

      // 1. Прямая ссылка .mp4 / .webm
      if (url.match(/\.(mp4|webm|ogg)(\?.*)?$/i)) {
        stopStream();
        box.innerHTML = `<video id="netVid" src="${url}" crossorigin="anonymous" controls autoplay playsinline loop></video>`;
        let v = document.getElementById('netVid');
        currentVideoEl = v;
        v.onplay = () => { streaming = true; sendVideoElement(v); };
        document.getElementById('stat').innerText = 'Запуск прямого потока...';
        return;
      }

      // 2. YouTube
      let ytMatch = url.match(/(?:v=|\/embed\/|\/shorts\/|youtu\.be\/)([0-9A-Za-z_-]{11})/);
      if (ytMatch) {
        let id = ytMatch[1];
        let ytSrc = 'https://' + 'youtube-nocookie.com' + id + '?autoplay=1&playsinline=1&rel=0';
        box.innerHTML = `<iframe height="210" src="${ytSrc}" frameborder="0" allow="autoplay; encrypted-media; fullscreen" allowfullscreen></iframe>`;
        document.getElementById('stat').innerText = 'YouTube открыт! Если не грузит — жми "Открыть в ВК/YT".';
        return;
      }

      // 3. VK Видео (поддержка любых форматов ссылок vk.com и vkvideo.ru)
      let vkMatch = url.match(/(?:video|clip)(-?\d+)_(\d+)/);
      if (vkMatch) {
        let oid = vkMatch[1];
        let id = vkMatch[2];
        let vkSrc = 'https://' + 'vk.com' + oid + '&id=' + id + '&hd=1&autoplay=1';
        box.innerHTML = `<iframe height="210" src="${vkSrc}" frameborder="0" allow="autoplay; encrypted-media; fullscreen" allowfullscreen></iframe>`;
        document.getElementById('stat').innerText = 'VK Видео открыто! Если автор закрыл плеер — жми "Открыть в ВК/YT".';
        return;
      }

      alert('Не распознана ссылка! Вставь ссылку на YouTube, VK Видео или прямой .mp4 файл.');
    }

    function playLocalVideo() {
      let file = document.getElementById('vidFile').files[0];
      if (!file) return;
      stopStream();
      setTimeout(() => {
        let vid = document.getElementById('localVid');
        vid.style.display = 'block';
        vid.src = URL.createObjectURL(file);
        currentVideoEl = vid;
        vid.play();
        streaming = true;
        sendVideoElement(vid);
      }, 150);
    }

    async function startScreenShare() {
      try {
        if (!navigator.mediaDevices || !navigator.mediaDevices.getDisplayMedia) {
          throw new Error('Not supported');
        }
        stopStream();
        let stream = await navigator.mediaDevices.getDisplayMedia({ video: true });
        activeStream = stream;
        let vid = document.createElement('video');
        vid.srcObject = stream;
        await vid.play();
        currentVideoEl = vid;
        streaming = true;
        sendVideoElement(vid);
      } catch (e) {
        document.getElementById('stat').innerText = 'Браузер телефона запрещает захват экрана — выбери файл ниже!';
      }
    }

    async function sendVideoElement(vid) {
      let frames = 0;
      let t0 = performance.now();

      while (streaming) {
        let frameStart = performance.now();

        if (vid.paused || vid.ended) {
          await new Promise(r => setTimeout(r, 100));
          continue;
        }

        // Расчёт разрешения с учётом настройки качества
        let outW = isFullscreen ? 160 : 120;
        let outH = isFullscreen ? 128 : 68;
        let scale = qualityLevel === 1 ? 0.5 : (qualityLevel === 2 ? 0.75 : 1.0);
        let capW = Math.round(outW * scale);
        let capH = Math.round(outH * scale);

        if (cnv.width !== outW || cnv.height !== outH) {
          cnv.width = outW;
          cnv.height = outH;
        }

        // Рисуем в уменьшенном размере для скорости и растягиваем на холст
        ctx.imageSmoothingEnabled = (qualityLevel > 1);
        ctx.drawImage(vid, 0, 0, capW, capH);
        if (scale < 1.0) {
          ctx.drawImage(cnv, 0, 0, capW, capH, 0, 0, outW, outH);
        }

        let img = ctx.getImageData(0, 0, outW, outH).data;
        let buf = new Uint8Array(outW * outH * 2);
        let j = 0;

        for (let i = 0; i < img.length; i += 4) {
          let rgb565 = ((img[i] & 0xF8) << 8) | ((img[i + 1] & 0xFC) << 3) | (img[i + 2] >> 3);
          buf[j++] = (rgb565 >> 8) & 0xFF;
          buf[j++] = rgb565 & 0xFF;
        }

        const controller = new AbortController();
        const timeoutId = setTimeout(() => controller.abort(), 350);

        try {
          let endpoint = isFullscreen ? '/frame_fs' : '/frame';
          await fetch(endpoint, { method: 'POST', body: buf, signal: controller.signal });
          clearTimeout(timeoutId);
          frames++;

          let dt = (performance.now() - t0) / 1000;
          if (dt >= 1.0) {
            document.getElementById('stat').innerText = 'Трансляция (' + outW + 'x' + outH + '): ' + Math.round(frames / dt) + ' FPS';
            frames = 0;
            t0 = performance.now();
          }
        } catch (err) {
          clearTimeout(timeoutId);
        }

        // Выдерживаем заданный пользователем лимит FPS
        let minDelay = 1000 / targetFps;
        let elapsed = performance.now() - frameStart;
        let waitTime = Math.max(10, minDelay - elapsed);
        await new Promise(r => setTimeout(r, waitTime));
      }
    }

    function uploadOTA() {
      let file = document.getElementById('otaFile').files[0];
      if (!file) { alert('Выбери .bin файл!'); return; }
      stopStream();
      let formData = new FormData();
      formData.append('update', file);
      let xhr = new XMLHttpRequest();
      xhr.open('POST', '/update', true);
      xhr.upload.onprogress = (e) => {
        if (e.lengthComputable) {
          let pct = Math.round((e.loaded / e.total) * 100);
          document.getElementById('otaStat').innerText = 'Загрузка прошивки: ' + pct + '%';
        }
      };
      xhr.onload = () => {
        document.getElementById('otaStat').innerText = xhr.responseText;
        if (xhr.status === 200) setTimeout(() => location.reload(), 4000);
      };
      xhr.send(formData);
    }
  </script>
</body>
</html>
)rawliteral";

void handleFrame(int w, int h, int x, int y) {
  idleVisible = false; // Как только пошло видео, отключаем таймер заставки
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    if (body.length() == w * h * 2) {
      const uint8_t* raw = (const uint8_t*)body.c_str();
      for (int i = 0; i < w * h; i++) {
        frameBuffer[i] = (raw[i * 2] << 8) | raw[i * 2 + 1];
      }
      tft.drawRGBBitmap(x, y, frameBuffer, w, h);
    }
  }
  server.send(200, "text/plain", "OK");
}

void setup() {
  // Запускаем аппаратный SPI на твоих пинах (SCLK=4, MOSI=6)
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_BLACKTAB);
  tft.setSPISpeed(40000000); // 40 МГц — максимальная скорость экрана
  tft.setRotation(1);
  tft.fillScreen(0x0000);

  tft.setTextColor(0xFFE0);
  tft.setTextSize(1);
  tft.setCursor(6, 10);
  tft.print("Connecting to Phone...");
  tft.setCursor(6, 24);
  tft.print(wifi_ssid);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.begin(wifi_ssid, wifi_pass);

  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 30) {
    delay(500);
    tft.print(".");
    tries++;
  }

  if (WiFi.status() != WL_CONNECTED) {
    WiFi.mode(WIFI_AP);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    WiFi.softAP("MINI-YOUTUBE", "12345678");
  }

  drawIdleScreen();

  server.on("/", HTTP_GET, []() { server.send(200, "text/html", webApp); });

  server.on("/frame", HTTP_POST, []() {
    handleFrame(120, 68, 20, 26);
  });

  server.on("/frame_fs", HTTP_POST, []() {
    handleFrame(160, 128, 0, 0);
  });

  server.on("/stop", HTTP_GET, []() {
    drawIdleScreen();
    server.send(200, "text/plain", "STOPPED");
  });

  server.on("/update", HTTP_POST, []() {
    server.send(200, "text/plain", Update.hasError() ? "Error" : "OK! Rebooting...");
    delay(1000);
    ESP.restart();
  }, []() {
    HTTPUpload& upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) {
      idleVisible = false;
      tft.fillScreen(0x0000);
      tft.setCursor(10, 50);
      tft.setTextColor(0xFFE0);
      tft.print("Updating OTA...");
      Update.begin(UPDATE_SIZE_UNKNOWN);
    } else if (upload.status == UPLOAD_FILE_WRITE) {
      Update.write(upload.buf, upload.currentSize);
    } else if (upload.status == UPLOAD_FILE_END) {
      Update.end(true);
    }
  });

  server.begin();
}

void loop() {
  server.handleClient();

  // Через 30 секунд после подключения убираем текст с экраном и IP
  if (idleVisible && (millis() - idleTimer >= 30000)) {
    tft.fillScreen(0x0000);
    idleVisible = false;
  }

  yield();
}
