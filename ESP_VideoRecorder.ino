
#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include "esp_http_server.h"
#include "SD_MMC.h"

// AI Thinker ESP32-CAM pins
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// Enter your Wi-Fi credentials
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

const char* AP_SSID = "SimonCam";
const char* AP_PASS = "YOUR_AP_PASSWORD";

IPAddress local_IP(192, 168, 1, 9);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress primaryDNS(8, 8, 8, 8);
IPAddress secondaryDNS(8, 8, 4, 4);

WebServer server(80);
httpd_handle_t streamHttpd = nullptr;

bool wifiConnected = false;
bool sdPresent = false;
bool vFlipState = false;
bool hMirrorState = false;
String currentResolution = "VGA";
int currentBrightness = 0;
int currentContrast = 0;
int currentSaturation = 0;
int currentGain = 8;
bool autoGain = true;

File videoFile;
File indexFile;
volatile bool recording = false;
unsigned long lastRecordFrame = 0;
String currentVideoPath;
String currentIndexPath;
uint32_t aviFrameCount = 0;
uint32_t aviMoviBytes = 0;
uint32_t aviMaxFrameBytes = 0;
uint32_t aviRiffSizeOffset = 0;
uint32_t aviMainFramesOffset = 0;
uint32_t aviMainBufferOffset = 0;
uint32_t aviStreamFramesOffset = 0;
uint32_t aviStreamBufferOffset = 0;
uint32_t aviMoviSizeOffset = 0;
uint32_t aviMoviTypeOffset = 0;

bool initCamera()
{
  // Zero-initialize fields that vary across camera library versions.
  camera_config_t config = {};

  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;

  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;

  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;

  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_VGA;
  config.jpeg_quality = 12;
  config.fb_count = 2;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    return false;
  }

  return true;
}

void startNetwork(bool forceAP = false)
{
  WiFi.disconnect(true);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  delay(200);

  if (forceAP) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    wifiConnected = false;
    Serial.println("Manual AP mode started.");
    Serial.print("Connect to SimonCam, then open http://");
    Serial.println(WiFi.softAPIP());
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.config(local_IP, gateway, subnet, primaryDNS, secondaryDNS);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to Wi-Fi");
  for (int i = 0; i < 30 && WiFi.status() != WL_CONNECTED; ++i) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  wifiConnected = (WiFi.status() == WL_CONNECTED);

  if (!wifiConnected) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.println("Router unavailable; automatically started SimonCam AP.");
    Serial.print("Connect to SimonCam, then open http://");
    Serial.println(WiFi.softAPIP());
  } else {
    Serial.print("Connected. Open http://");
    Serial.println(WiFi.localIP());
  }
}
{
  WiFi.mode(WIFI_STA);
  WiFi.config(local_IP, gateway, subnet, primaryDNS, secondaryDNS);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to Wi-Fi");
  for (int i = 0; i < 30 && WiFi.status() != WL_CONNECTED; ++i) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  wifiConnected = (WiFi.status() == WL_CONNECTED);

  if (!wifiConnected) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.println("Wi-Fi unavailable; started SimonCam access point.");
    Serial.print("Connect to SimonCam, then open http://");
    Serial.println(WiFi.softAPIP());
  } else {
    Serial.print("Connected. Open http://");
    Serial.println(WiFi.localIP());
  }
}

void initSD()
{
  sdPresent = SD_MMC.begin();
  Serial.println(sdPresent ? "SD card OK" : "SD card unavailable");
}

String nextFileName(const char* prefix, const char* extension)
{
  char path[32];
  for (unsigned int i = 1; i <= 9999; ++i) {
    snprintf(path, sizeof(path), "/%s%04u%s", prefix, i, extension);
    if (!SD_MMC.exists(path)) return String(path);
  }
  return String();
}

bool aviWriteFourCC(File& file, const char* value)
{
  return file.write(reinterpret_cast<const uint8_t*>(value), 4) == 4;
}

bool aviWriteU16(File& file, uint16_t value)
{
  uint8_t bytes[2] = {
    static_cast<uint8_t>(value & 0xff),
    static_cast<uint8_t>((value >> 8) & 0xff)
  };
  return file.write(bytes, sizeof(bytes)) == sizeof(bytes);
}

bool aviWriteU32(File& file, uint32_t value)
{
  uint8_t bytes[4] = {
    static_cast<uint8_t>(value & 0xff),
    static_cast<uint8_t>((value >> 8) & 0xff),
    static_cast<uint8_t>((value >> 16) & 0xff),
    static_cast<uint8_t>((value >> 24) & 0xff)
  };
  return file.write(bytes, sizeof(bytes)) == sizeof(bytes);
}

bool aviPatchU32(File& file, uint32_t offset, uint32_t value)
{
  if (!file.seek(offset)) return false;
  return aviWriteU32(file, value);
}

bool writeAviHeader(uint16_t width, uint16_t height)
{
  if (!aviWriteFourCC(videoFile, "RIFF")) return false;
  aviRiffSizeOffset = videoFile.position();
  if (!aviWriteU32(videoFile, 0) || !aviWriteFourCC(videoFile, "AVI ")) return false;

  if (!aviWriteFourCC(videoFile, "LIST")) return false;
  uint32_t hdrlSizeOffset = videoFile.position();
  if (!aviWriteU32(videoFile, 0)) return false;
  uint32_t hdrlPayloadStart = videoFile.position();
  if (!aviWriteFourCC(videoFile, "hdrl")) return false;

  if (!aviWriteFourCC(videoFile, "avih") || !aviWriteU32(videoFile, 56)) return false;
  if (!aviWriteU32(videoFile, 200000) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0x10)) return false;
  aviMainFramesOffset = videoFile.position();
  if (!aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 1)) return false;
  aviMainBufferOffset = videoFile.position();
  if (!aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, width) ||
      !aviWriteU32(videoFile, height) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0)) return false;

  if (!aviWriteFourCC(videoFile, "LIST")) return false;
  uint32_t strlSizeOffset = videoFile.position();
  if (!aviWriteU32(videoFile, 0)) return false;
  uint32_t strlPayloadStart = videoFile.position();
  if (!aviWriteFourCC(videoFile, "strl") ||
      !aviWriteFourCC(videoFile, "strh") ||
      !aviWriteU32(videoFile, 56) ||
      !aviWriteFourCC(videoFile, "vids") ||
      !aviWriteFourCC(videoFile, "MJPG") ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU16(videoFile, 0) ||
      !aviWriteU16(videoFile, 0) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 1) ||
      !aviWriteU32(videoFile, 5) ||
      !aviWriteU32(videoFile, 0)) return false;

  aviStreamFramesOffset = videoFile.position();
  if (!aviWriteU32(videoFile, 0)) return false;
  aviStreamBufferOffset = videoFile.position();
  if (!aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0xffffffff) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU16(videoFile, 0) ||
      !aviWriteU16(videoFile, 0) ||
      !aviWriteU16(videoFile, width) ||
      !aviWriteU16(videoFile, height) ||
      !aviWriteFourCC(videoFile, "strf") ||
      !aviWriteU32(videoFile, 40) ||
      !aviWriteU32(videoFile, 40) ||
      !aviWriteU32(videoFile, width) ||
      !aviWriteU32(videoFile, height) ||
      !aviWriteU16(videoFile, 1) ||
      !aviWriteU16(videoFile, 24) ||
      !aviWriteFourCC(videoFile, "MJPG") ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0) ||
      !aviWriteU32(videoFile, 0)) return false;

  uint32_t strlEnd = videoFile.position();
  if (!aviPatchU32(videoFile, strlSizeOffset, strlEnd - strlPayloadStart) ||
      !aviPatchU32(videoFile, hdrlSizeOffset, strlEnd - hdrlPayloadStart) ||
      !videoFile.seek(strlEnd)) return false;

  if (!aviWriteFourCC(videoFile, "LIST")) return false;
  aviMoviSizeOffset = videoFile.position();
  if (!aviWriteU32(videoFile, 4)) return false;
  aviMoviTypeOffset = videoFile.position();
  if (!aviWriteFourCC(videoFile, "movi")) return false;
  return videoFile.position() == 224;
}

void finishRecording()
{
  recording = false;
  if (!videoFile) {
    if (indexFile) indexFile.close();
    return;
  }

  videoFile.flush();
  if (indexFile) {
    indexFile.flush();
    indexFile.seek(0);
  }

  if (aviFrameCount > 0 && indexFile) {
    aviWriteFourCC(videoFile, "idx1");
    aviWriteU32(videoFile, aviFrameCount * 16);

    uint8_t buffer[512];
    while (indexFile.available()) {
      size_t count = indexFile.read(buffer, sizeof(buffer));
      if (count == 0 || videoFile.write(buffer, count) != count) break;
    }

    uint32_t finalSize = videoFile.position();
    aviPatchU32(videoFile, aviRiffSizeOffset, finalSize - 8);
    aviPatchU32(videoFile, aviMainFramesOffset, aviFrameCount);
    aviPatchU32(videoFile, aviMainBufferOffset, aviMaxFrameBytes);
    aviPatchU32(videoFile, aviStreamFramesOffset, aviFrameCount);
    aviPatchU32(videoFile, aviStreamBufferOffset, aviMaxFrameBytes);
    aviPatchU32(videoFile, aviMoviSizeOffset, aviMoviBytes + 4);
    videoFile.flush();
    Serial.printf("AVI finalized: %s, %lu frames\n",
                  currentVideoPath.c_str(),
                  (unsigned long)aviFrameCount);
  } else {
    Serial.println("No complete frames recorded; removing empty AVI");
    videoFile.close();
    if (indexFile) indexFile.close();
    SD_MMC.remove(currentVideoPath);
    SD_MMC.remove(currentIndexPath);
    return;
  }

  videoFile.close();
  if (indexFile) indexFile.close();
  SD_MMC.remove(currentIndexPath);
}

String sliderControl(const char* id, const char* label, int minValue, int maxValue, int value)
{
  String control = "<div class='adjust'><label for='";
  control += id;
  control += "'>";
  control += label;
  control += ": <span id='";
  control += id;
  control += "Value'>";
  control += String(value);
  control += "</span></label><input type='range' id='";
  control += id;
  control += "' min='";
  control += String(minValue);
  control += "' max='";
  control += String(maxValue);
  control += "' value='";
  control += String(value);
  control += "' oninput='adjustCam(\"";
  control += id;
  control += "\",this.value)'></div>";
  return control;
}

String buildPage()
{
  String ip = wifiConnected
    ? WiFi.localIP().toString()
    : WiFi.softAPIP().toString();

  String html;
  html.reserve(3000);

  html += F(
    "<!doctype html><html><head>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>ESP_VideoRecorder</title><style>"
    "body{background:#111;color:#fff;font:16px Arial;margin:12px}"
    "button{border:0;border-radius:8px;color:white;padding:12px;margin:4px;background:#333}"
    ".row{display:flex;gap:6px}.row button{flex:1}"
    "img{display:block;width:100%;height:auto;object-fit:contain;margin:10px auto;border-radius:8px}"
    ".start{background:#287a36}.stop{background:#b3261e}.snap{background:#1565c0;width:100%}.selected{background:#ffb300!important;color:#111;font-weight:bold;box-shadow:0 0 0 3px white}"
    ".adjust{margin:12px 4px}.adjust label{display:block;margin:8px 0 3px}.adjust input{width:100%}.autogain{display:flex!important;align-items:center;gap:8px}.autogain input{width:auto!important}"
    "</style></head><body><h2>ESP_VideoRecorder</h2><p>"
  );

  html += sdPresent ? F("SD OK") : F("SD unavailable");
  html += wifiConnected ? F(" | Router Wi-Fi") : F(" | SimonCam AP");
  html += F("</p><div class='row'>"
            "<button onclick=\"switchWifi('router')\">USE ROUTER WI-FI</button>"
            "<button onclick=\"switchWifi('ap')\">USE CAMERA AP</button>"
            "</div><div class='row'>"
            "<button class='start' onclick='startStream()'>START</button>"
            "<button class='stop' onclick='stopStream()'>STOP</button>"
            "</div>"
            "<img id='video' alt='Camera stream unavailable'>"
            "<button class='snap' onclick=\"location.href='/snapshot'\">PHOTO TO SD</button>"
            "<div class='row'>"
            "<button class='start' onclick='recordStart()'>START RECORDING</button>"
            "<button class='stop' onclick='recordStop()'>STOP RECORDING</button>"
            "</div><button onclick=\"location.href='/files'\">VIEW SD FILES</button>"
            "<div class='row'>"
            "<button onclick=\"location.href='/vflip'\">V-FLIP</button>"
            "<button onclick=\"location.href='/mirror'\">MIRROR</button>"
            "</div><div class='row'>"
            "<button id='res-QVGA' onclick=\"location.href='/resolution?r=QVGA'\">QVGA</button>"
            "<button id='res-VGA' onclick=\"location.href='/resolution?r=VGA'\">VGA</button>"
            "<button id='res-SVGA' onclick=\"location.href='/resolution?r=SVGA'\">SVGA</button>"
            "<button id='res-HD' onclick=\"location.href='/resolution?r=HD'\">HD</button>"
            "</div><script>"
            "const streamUrl='http://");

  html += ip;
  html += F(
    ":81/stream';"
    "function startStream(){document.getElementById('video').src=streamUrl;}"
    "function stopStream(){document.getElementById('video').removeAttribute('src');}"
    "function recordStart(){fetch('/record?start=1').then(r=>r.text()).then(alert);}"
    "function recordStop(){fetch('/record?start=0').then(r=>r.text()).then(alert);}"
    "function switchWifi(mode){"
    "const message=mode==='ap'?'Switching to SimonCam AP. Reconnect to that Wi-Fi and open http://192.168.4.1':'Switching to router Wi-Fi; automatic AP fallback remains enabled.';"
    "alert(message);fetch('/wifi?mode='+mode);"
    "}"
    "let adjustTimer;"
    "function adjustCam(key,value){"
    "document.getElementById(key+'Value').textContent=value;"
    "if(key==='gain')document.getElementById('autoGain').checked=false;"
    "clearTimeout(adjustTimer);"
    "adjustTimer=setTimeout(()=>fetch('/settings?'+key+'='+encodeURIComponent(value)),120);"
    "}"
    "function setAutoGain(enabled){fetch('/settings?auto='+(enabled?1:0));}"
    "startStream();</script></body></html>"
  );

  String controls = "<h3>Image adjustments</h3>";
  controls += sliderControl("brightness", "Brightness", -2, 2, currentBrightness);
  controls += sliderControl("contrast", "Contrast", -2, 2, currentContrast);
  controls += sliderControl("saturation", "Saturation", -2, 2, currentSaturation);
  controls += sliderControl("gain", "Gain (manual)", 0, 30, currentGain);
  controls += String("<label class='autogain'><input type='checkbox' id='autoGain' ") +
              (autoGain ? "checked" : "") +
              " onchange='setAutoGain(this.checked)'>Automatic gain</label>";
  html.replace("</div><script>", String("</div>") + controls + "<script>");

  String selectedScript = String("startStream();document.getElementById('res-") +
                          currentResolution +
                          "').classList.add('selected');</script></body></html>";
  html.replace("startStream();</script></body></html>", selectedScript);

  return html;
}

void handleRoot()
{
  server.send(200, "text/html; charset=utf-8", buildPage());
}

void handleSnapshot()
{
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    server.send(500, "text/plain", "Camera capture failed");
    return;
  }

  if (sdPresent) {
    String photoPath = nextFileName("PHOTO", ".JPG");
    if (photoPath.length() > 0) {
      File photo = SD_MMC.open(photoPath, FILE_WRITE);
      if (photo) {
        size_t saved = photo.write(fb->buf, fb->len);
        photo.close();
        Serial.printf("Photo saved: %s (%u bytes)\n",
                      photoPath.c_str(), (unsigned int)saved);
      } else {
        Serial.printf("Could not create photo: %s\n", photoPath.c_str());
      }
    }
  }

  WiFiClient client = server.client();
  server.setContentLength(fb->len);
  server.send(200, "image/jpeg", "");

  size_t written = client.write(fb->buf, fb->len);
  if (written != fb->len) {
    Serial.println("Snapshot send was incomplete");
  }

  esp_camera_fb_return(fb);
}

void handleRecord()
{
  if (!sdPresent) {
    server.send(503, "text/plain", "SD card is unavailable");
    return;
  }

  if (server.arg("start") == "1") {
    if (recording) {
      server.send(200, "text/plain", "Recording is already running");
      return;
    }

    currentVideoPath = nextFileName("VIDEO", ".AVI");
    if (currentVideoPath.length() == 0) {
      server.send(507, "text/plain", "No free recording filename");
      return;
    }

    currentIndexPath = currentVideoPath;
    currentIndexPath.replace(".AVI", ".IDX");

    videoFile = SD_MMC.open(currentVideoPath, FILE_WRITE);
    indexFile = SD_MMC.open(currentIndexPath, FILE_WRITE);
    if (!videoFile || !indexFile) {
      if (videoFile) videoFile.close();
      if (indexFile) indexFile.close();
      SD_MMC.remove(currentVideoPath);
      SD_MMC.remove(currentIndexPath);
      server.send(500, "text/plain", "Could not create AVI and index files");
      return;
    }

    uint16_t width = 640;
    uint16_t height = 480;
    if (currentResolution == "QVGA") { width = 320; height = 240; }
    else if (currentResolution == "SVGA") { width = 800; height = 600; }
    else if (currentResolution == "HD") { width = 1280; height = 720; }

    aviFrameCount = 0;
    aviMoviBytes = 0;
    aviMaxFrameBytes = 0;
    if (!writeAviHeader(width, height)) {
      videoFile.close();
      indexFile.close();
      SD_MMC.remove(currentVideoPath);
      SD_MMC.remove(currentIndexPath);
      server.send(500, "text/plain", "Could not write AVI header");
      return;
    }

    lastRecordFrame = 0;
    recording = true;
    Serial.printf("AVI recording started: %s\n", currentVideoPath.c_str());
    server.send(200, "text/plain", String("AVI recording started: ") + currentVideoPath);
    return;
  }

  if (!recording) {
    server.send(200, "text/plain", "No recording is running");
    return;
  }

  finishRecording();
  server.send(200, "text/plain", "AVI recording finalized. Download it from VIEW SD FILES.");
}

void recordFrameIfDue()
{
  if (!recording || !videoFile || !indexFile) return;
  unsigned long now = millis();
  if (now - lastRecordFrame < 200) return;
  lastRecordFrame = now;

  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Recording frame capture failed");
    return;
  }

  uint32_t frameSize = fb->len;
  uint32_t frameStart = videoFile.position();
  uint32_t frameOffset = frameStart - aviMoviTypeOffset;
  uint8_t pad = frameSize & 1;

  bool ok = aviWriteFourCC(videoFile, "00dc") &&
            aviWriteU32(videoFile, frameSize) &&
            videoFile.write(fb->buf, frameSize) == frameSize;
  if (ok && pad) {
    uint8_t zero = 0;
    ok = videoFile.write(&zero, 1) == 1;
  }

  esp_camera_fb_return(fb);

  if (ok) {
    ok = aviWriteFourCC(indexFile, "00dc") &&
         aviWriteU32(indexFile, 0x10) &&
         aviWriteU32(indexFile, frameOffset) &&
         aviWriteU32(indexFile, frameSize);
  }

  if (!ok) {
    Serial.println("AVI or index write failed; stopping recording");
    finishRecording();
    return;
  }

  aviMoviBytes += 8 + frameSize + pad;
  ++aviFrameCount;
  if (frameSize > aviMaxFrameBytes) aviMaxFrameBytes = frameSize;

  if (videoFile.position() > 0xF0000000UL) {
    Serial.println("AVI reached the 32-bit size limit; stopping recording");
    finishRecording();
  }
}

void handleFiles()
{
  if (!sdPresent) {
    server.send(503, "text/plain", "SD card is unavailable");
    return;
  }

  String html = "<!doctype html><html><head><meta name='viewport' "
                "content='width=device-width,initial-scale=1'></head>"
                "<body style='background:#111;color:white;font:16px Arial'>"
                "<h2>SD card files</h2><ul>";
  File root = SD_MMC.open("/");
  if (root) {
    File entry = root.openNextFile();
    while (entry) {
      if (!entry.isDirectory()) {
        String fullName = String(entry.name());
        int slash = fullName.lastIndexOf('/');
        String name = slash >= 0 ? fullName.substring(slash + 1) : fullName;
        html += "<li><a style='color:#8cf' href='/download?name=";
        html += name;
        html += "'>";
        html += name;
        html += "</a> (";
        html += String((unsigned long)entry.size());
        html += " bytes)</li>";
      }
      entry.close();
      entry = root.openNextFile();
    }
    root.close();
  }
  html += "</ul><a style='color:#8cf' href='/'>Back to camera</a></body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}

void handleDownload()
{
  if (!sdPresent) {
    server.send(503, "text/plain", "SD card is unavailable");
    return;
  }

  String name = server.arg("name");
  if (name.length() == 0 || name.indexOf('/') >= 0 ||
      name.indexOf('\\') >= 0 || name.indexOf("..") >= 0) {
    server.send(400, "text/plain", "Invalid filename");
    return;
  }

  File file = SD_MMC.open(String("/") + name, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    server.send(404, "text/plain", "File not found");
    return;
  }

  server.sendHeader("Content-Disposition",
                    String("attachment; filename=\"") + name + "\"");
  server.streamFile(file, "application/octet-stream");
  file.close();
}

void redirectHome()
{
  server.sendHeader("Location", "/");
  server.send(302, "text/plain", "");
}

void handleVFlip()
{
  sensor_t* sensor = esp_camera_sensor_get();
  if (sensor) {
    vFlipState = !vFlipState;
    sensor->set_vflip(sensor, vFlipState);
  }
  redirectHome();
}

void handleMirror()
{
  sensor_t* sensor = esp_camera_sensor_get();
  if (sensor) {
    hMirrorState = !hMirrorState;
    sensor->set_hmirror(sensor, hMirrorState);
  }
  redirectHome();
}

void handleWifiMode()
{
  String mode = server.arg("mode");
  if (mode != "ap" && mode != "router") {
    server.send(400, "text/plain", "Use mode=ap or mode=router");
    return;
  }

  bool useAP = (mode == "ap");
  server.send(200, "text/plain",
              useAP ? "Switching to SimonCam AP" : "Switching to router Wi-Fi; AP fallback is enabled");

  // Let the response reach the browser before changing the network interface.
  delay(500);
  startNetwork(useAP);
}

void handleImageSettings()
{
  sensor_t* sensor = esp_camera_sensor_get();
  if (!sensor) {
    server.send(500, "text/plain", "Camera sensor unavailable");
    return;
  }

  if (server.hasArg("brightness")) {
    currentBrightness = constrain(server.arg("brightness").toInt(), -2, 2);
    sensor->set_brightness(sensor, currentBrightness);
  }
  if (server.hasArg("contrast")) {
    currentContrast = constrain(server.arg("contrast").toInt(), -2, 2);
    sensor->set_contrast(sensor, currentContrast);
  }
  if (server.hasArg("saturation")) {
    currentSaturation = constrain(server.arg("saturation").toInt(), -2, 2);
    sensor->set_saturation(sensor, currentSaturation);
  }
  if (server.hasArg("gain")) {
    currentGain = constrain(server.arg("gain").toInt(), 0, 30);
    sensor->set_gain_ctrl(sensor, 0);
    autoGain = false;
    sensor->set_agc_gain(sensor, currentGain);
  }
  if (server.hasArg("auto")) {
    autoGain = server.arg("auto") == "1";
    sensor->set_gain_ctrl(sensor, autoGain ? 1 : 0);
    if (!autoGain) sensor->set_agc_gain(sensor, currentGain);
  }

  server.send(200, "text/plain", "Camera settings updated");
}

void handleResolution()
{
  sensor_t* sensor = esp_camera_sensor_get();
  String res = server.arg("r");

  if (sensor) {
    if (res == "QVGA") {
      sensor->set_framesize(sensor, FRAMESIZE_QVGA);
      currentResolution = "QVGA";
    } else if (res == "VGA") {
      sensor->set_framesize(sensor, FRAMESIZE_VGA);
      currentResolution = "VGA";
    } else if (res == "SVGA") {
      sensor->set_framesize(sensor, FRAMESIZE_SVGA);
      currentResolution = "SVGA";
    } else if (res == "HD") {
      sensor->set_framesize(sensor, FRAMESIZE_HD);
      currentResolution = "HD";
    }
  }

  Serial.print("Resolution selected: ");
  Serial.println(res);
  redirectHome();
}

#define PART_BOUNDARY "123456789000000000000987654321"

static const char* STREAM_CONTENT_TYPE =
  "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;

static const char* STREAM_BOUNDARY =
  "\r\n--" PART_BOUNDARY "\r\n";

static const char* STREAM_PART =
  "Content-Type: image/jpeg\r\n"
  "Content-Length: %u\r\n\r\n";

static esp_err_t streamHandler(httpd_req_t* req)
{
  esp_err_t res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) return res;

  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");

  char partBuffer[64];

  while (true) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Stream frame capture failed");
      return ESP_FAIL;
    }

    size_t headerLength = snprintf(
      partBuffer,
      sizeof(partBuffer),
      STREAM_PART,
      static_cast<unsigned int>(fb->len)
    );

    res = httpd_resp_send_chunk(req, partBuffer, headerLength);
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(
        req,
        reinterpret_cast<const char*>(fb->buf),
        fb->len
      );
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(
        req,
        STREAM_BOUNDARY,
        strlen(STREAM_BOUNDARY)
      );
    }

    esp_camera_fb_return(fb);

    // A disconnected browser ends the stream here.
    if (res != ESP_OK) break;
  }

  return res;
}

void startStreamServer()
{
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 81;
  config.ctrl_port = 32769;

  httpd_uri_t streamUri = {};
  streamUri.uri = "/stream";
  streamUri.method = HTTP_GET;
  streamUri.handler = streamHandler;
  streamUri.user_ctx = nullptr;

  esp_err_t err = httpd_start(&streamHttpd, &config);
  if (err != ESP_OK) {
    Serial.printf("Stream server start failed: 0x%x\n", err);
    return;
  }

  err = httpd_register_uri_handler(streamHttpd, &streamUri);
  if (err != ESP_OK) {
    Serial.printf("Stream route registration failed: 0x%x\n", err);
  } else {
    Serial.println("Stream server ready on port 81");
  }
}

void setup()
{
  Serial.begin(115200);
  Serial.println(psramFound() ? "PSRAM detected" : "PSRAM NOT detected");
  delay(500);
  Serial.println("\nSimonCam booting");

  if (!initCamera()) {
    Serial.println("Camera initialization failed; halting.");
    while (true) delay(1000);
  }

  initSD();
  startNetwork();

  server.on("/", HTTP_GET, handleRoot);
  server.on("/snapshot", HTTP_GET, handleSnapshot);
  server.on("/record", HTTP_GET, handleRecord);
  server.on("/files", HTTP_GET, handleFiles);
  server.on("/download", HTTP_GET, handleDownload);
  server.on("/vflip", HTTP_GET, handleVFlip);
  server.on("/mirror", HTTP_GET, handleMirror);
  server.on("/resolution", HTTP_GET, handleResolution);
  server.on("/settings", HTTP_GET, handleImageSettings);
  server.on("/wifi", HTTP_GET, handleWifiMode);
  server.begin();

  startStreamServer();
  Serial.println("SimonCam ready");
}

void loop()
{
  server.handleClient();
  recordFrameIfDue();
  delay(2);
}

