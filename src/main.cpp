#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <M5Unified.h>
#include <AudioFileSourceFS.h>
#include <AudioFileSourceID3.h>
#include <AudioGeneratorMP3.h>
#include <AudioGeneratorWAV.h>
#include <vector>
#include <algorithm>
#include "audio_webui.h"
#include "neterr_config.h"
#include "AudioOutputM5Speaker.h"

static constexpr size_t MAX_UPLOAD_BYTES = 1800 * 1024;
static constexpr uint32_t WIFI_RETRY_MS = 10000;
static constexpr char MUSIC_DIR[] = "/music";

WebServer server(80);
std::vector<String> tracks;
fs::FS* storage = &LittleFS;
AudioFileSourceFS* fileSource = nullptr;
AudioFileSourceID3* id3Source = nullptr;
AudioGeneratorMP3 mp3;
AudioGeneratorWAV wav;
AudioGenerator* decoder = nullptr;
AudioOutputM5Speaker audioOut(&M5.Speaker, 0);
File uploadFile;
String uploadPath;
String uploadError;
size_t uploadBytes = 0;
int currentTrack = -1;
int volumeLevel = 140;
bool paused = false;
bool mdnsStarted = false;
uint32_t lastWifiAttempt = 0;
uint32_t lastDraw = 0;
String screenLine = "Подключение к Wi-Fi телефона…";

static String cleanName(String name) {
  name.replace("\\", "/");
  int slash = name.lastIndexOf('/');
  if (slash >= 0) name = name.substring(slash + 1);
  String safe;
  for (size_t i = 0; i < name.length() && safe.length() < 48; ++i) {
    char c = name[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') safe += c;
  }
  safe.trim();
  String lower = safe;
  lower.toLowerCase();
  if (!(lower.endsWith(".mp3") || lower.endsWith(".wav"))) return "";
  return safe;
}

static void scanTracks() {
  tracks.clear();
  File dir = LittleFS.open(MUSIC_DIR);
  if (!dir || !dir.isDirectory()) return;
  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      String name = String(entry.name());
      int slash = name.lastIndexOf('/');
      if (slash >= 0) name = name.substring(slash + 1);
      String lower = name; lower.toLowerCase();
      if (lower.endsWith(".mp3") || lower.endsWith(".wav")) tracks.push_back(name);
    }
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();
  std::sort(tracks.begin(), tracks.end());
}

static void stopPlayback() {
  if (decoder) {
    audioOut.stop();
    decoder->stop();
    decoder = nullptr;
  }
  if (id3Source) {
    id3Source->RegisterMetadataCB(nullptr, nullptr);
    id3Source->close();
    delete id3Source;
    id3Source = nullptr;
  }
  if (fileSource) {
    fileSource->close();
    delete fileSource;
    fileSource = nullptr;
  }
  paused = false;
}

static bool startTrack(int index) {
  if (tracks.empty() || index < 0 || index >= (int)tracks.size()) return false;
  stopPlayback();
  currentTrack = index;
  String path = String(MUSIC_DIR) + "/" + tracks[index];
  fileSource = new AudioFileSourceFS(*storage);
  if (!fileSource->open(path.c_str())) {
    delete fileSource; fileSource = nullptr;
    screenLine = "Не удалось открыть файл";
    return false;
  }
  String lower = tracks[index]; lower.toLowerCase();
  bool ok = false;
  if (lower.endsWith(".wav")) {
    decoder = &wav;
    ok = decoder->begin(fileSource, &audioOut);
  } else {
    id3Source = new AudioFileSourceID3(fileSource);
    decoder = &mp3;
    ok = decoder->begin(id3Source, &audioOut);
  }
  if (!ok) {
    stopPlayback();
    screenLine = "Формат или файл не поддерживается";
    return false;
  }
  M5.Speaker.setVolume(volumeLevel);
  paused = false;
  screenLine = tracks[index];
  return true;
}

static void nextTrack(int step) {
  if (tracks.empty()) { currentTrack = -1; screenLine = "Загрузи MP3 или WAV через сайт"; return; }
  int next = currentTrack < 0 ? 0 : (currentTrack + step + tracks.size()) % tracks.size();
  for (size_t tries = 0; tries < tracks.size(); ++tries) {
    if (startTrack(next)) return;
    next = (next + 1) % tracks.size();
  }
}

static void drawScreen() {
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setFont(&fonts::efontJA_16);
  M5.Display.setTextSize(1);
  M5.Display.setCursor(5, 5);
  M5.Display.print("SPISAL AUDIO");
  M5.Display.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  M5.Display.setCursor(5, 25);
  if (WiFi.status() == WL_CONNECTED) M5.Display.printf("WIFI %s", WiFi.localIP().toString().c_str());
  else M5.Display.print("WIFI: CONNECTING");
  M5.Display.setCursor(5, 44);
  M5.Display.printf("BAT %d%%  VOL %d%%", M5.Power.getBatteryLevel(), volumeLevel * 100 / 255);
  M5.Display.drawFastHLine(5, 63, M5.Display.width() - 10, TFT_DARKGREY);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(5, 73);
  M5.Display.print(screenLine.substring(0, 26));
  M5.Display.setCursor(5, 100);
  M5.Display.print(paused ? "PAUSED" : (decoder ? "PLAYING" : "STOPPED"));
  M5.Display.setCursor(5, 122);
  M5.Display.printf("TRACK %d/%d", currentTrack < 0 ? 0 : currentTrack + 1, (int)tracks.size());
  M5.Display.setTextColor(TFT_DARKGREY, TFT_BLACK);
  M5.Display.setCursor(5, M5.Display.height() - 18);
  M5.Display.print("A: PLAY  B: NEXT");
}

static void sendStatus() {
  bool connected = WiFi.status() == WL_CONNECTED;
  String json = "{\"wifi\":";
  json += connected ? "true" : "false";
  json += ",\"ip\":\"" + (connected ? WiFi.localIP().toString() : String("")) + "\"";
  json += ",\"battery\":" + String(M5.Power.getBatteryLevel());
  json += ",\"playing\":" + String(decoder && !paused ? "true" : "false");
  json += ",\"paused\":" + String(paused ? "true" : "false");
  json += ",\"track\":\"" + (currentTrack >= 0 && currentTrack < (int)tracks.size() ? tracks[currentTrack] : String("")) + "\"";
  json += ",\"volume\":" + String(volumeLevel) + "}";
  server.send(200, "application/json; charset=utf-8", json);
}

static void sendTracks() {
  String json = "{\"tracks\":[";
  for (size_t i = 0; i < tracks.size(); ++i) {
    if (i) json += ",";
    json += "{\"name\":\"" + tracks[i] + "\",\"index\":" + String(i) + "}";
  }
  json += "],\"used\":" + String(LittleFS.usedBytes()) + ",\"total\":" + String(LittleFS.totalBytes()) + "}";
  server.send(200, "application/json; charset=utf-8", json);
}

static void commandPlay() {
  int index = server.hasArg("i") ? server.arg("i").toInt() : (currentTrack < 0 ? 0 : currentTrack);
  if (!startTrack(index)) { server.send(400, "application/json", "{\"ok\":false,\"error\":\"play_failed\"}"); return; }
  server.send(200, "application/json", "{\"ok\":true}");
}

static void commandPause() {
  if (!decoder) { server.send(409, "application/json", "{\"ok\":false,\"error\":\"nothing_playing\"}"); return; }
  paused = !paused;
  M5.Speaker.setVolume(paused ? 0 : volumeLevel);
  server.send(200, "application/json", paused ? "{\"ok\":true,\"paused\":true}" : "{\"ok\":true,\"paused\":false}");
}

static void commandVolume() {
  volumeLevel = constrain(server.arg("v").toInt(), 0, 190);
  M5.Speaker.setVolume(paused ? 0 : volumeLevel);
  server.send(200, "application/json", "{\"ok\":true}");
}

static void commandDelete() {
  String name = cleanName(server.arg("name"));
  if (!name.length()) { server.send(400, "application/json", "{\"ok\":false,\"error\":\"bad_name\"}"); return; }
  int index = -1;
  for (size_t i = 0; i < tracks.size(); ++i) if (tracks[i] == name) index = (int)i;
  if (index < 0) { server.send(404, "application/json", "{\"ok\":false,\"error\":\"not_found\"}"); return; }
  if (currentTrack == index) stopPlayback();
  if (!LittleFS.remove(String(MUSIC_DIR) + "/" + name)) { server.send(500, "application/json", "{\"ok\":false}"); return; }
  if (currentTrack > index) --currentTrack;
  scanTracks();
  server.send(200, "application/json", "{\"ok\":true}");
}

static void uploadHandler() {
  HTTPUpload& upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    uploadError = "";
    uploadBytes = 0;
    String name = cleanName(upload.filename);
    if (!name.length()) { uploadError = "Разрешены только MP3 и WAV"; return; }
    uploadPath = String(MUSIC_DIR) + "/" + name;
    uploadFile = LittleFS.open(uploadPath, "w");
    if (!uploadFile) uploadError = "Не удалось создать файл";
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    uploadBytes += upload.currentSize;
    if (uploadBytes > MAX_UPLOAD_BYTES) {
      uploadError = "Файл больше лимита 1.8 МБ";
      if (uploadFile) uploadFile.close();
      LittleFS.remove(uploadPath);
      return;
    }
    if (uploadFile && uploadError.isEmpty()) uploadFile.write(upload.buf, upload.currentSize);
  } else if (upload.status == UPLOAD_FILE_END) {
    if (uploadFile) uploadFile.close();
    if (uploadError.isEmpty()) scanTracks();
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) uploadFile.close();
    if (uploadPath.length()) LittleFS.remove(uploadPath);
    uploadError = "Загрузка отменена";
  }
}

static void uploadDone() {
  if (uploadError.length()) {
    server.send(400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"" + uploadError + "\"}");
    return;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

static void beginWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(NETERR_WIFI_SSID, NETERR_WIFI_PASSWORD);
  lastWifiAttempt = millis();
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(1);
  M5.Display.setBrightness(170);
  M5.Speaker.begin();
  delay(1000);
  audioOut.setup();

  if (!LittleFS.begin(true)) {
    screenLine = "Ошибка файловой памяти";
  } else {
    LittleFS.mkdir(MUSIC_DIR);
    scanTracks();
    screenLine = tracks.empty() ? "Загрузи музыку на сайте" : tracks[0];
  }

  beginWifi();
  server.on("/", HTTP_GET, [](){ server.send_P(200, "text/html; charset=utf-8", SPISAL_AUDIO_PAGE); });
  server.on("/api/status", HTTP_GET, sendStatus);
  server.on("/api/tracks", HTTP_GET, sendTracks);
  server.on("/api/play", HTTP_POST, commandPlay);
  server.on("/api/pause", HTTP_POST, commandPause);
  server.on("/api/next", HTTP_POST, [](){ nextTrack(1); server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/api/prev", HTTP_POST, [](){ nextTrack(-1); server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/api/volume", HTTP_POST, commandVolume);
  server.on("/api/delete", HTTP_POST, commandDelete);
  server.on("/api/upload", HTTP_POST, uploadDone, uploadHandler);
  server.onNotFound([](){ server.send(404, "application/json", "{\"ok\":false,\"error\":\"not_found\"}"); });
  server.begin();
}

void loop() {
  server.handleClient();
  M5.update();

  if (M5.BtnA.wasPressed()) {
    if (decoder) {
      paused = !paused;
      M5.Speaker.setVolume(paused ? 0 : volumeLevel);
    } else nextTrack(0);
  }
  if (M5.BtnB.wasPressed()) nextTrack(1);

  uint32_t now = millis();
  if (WiFi.status() == WL_CONNECTED && !mdnsStarted) {
    mdnsStarted = MDNS.begin("spisalaudio");
    screenLine = "http://" + WiFi.localIP().toString();
  } else if (WiFi.status() != WL_CONNECTED && mdnsStarted) {
    MDNS.end();
    mdnsStarted = false;
    screenLine = "Wi-Fi отключён";
  }
  if (WiFi.status() != WL_CONNECTED && now - lastWifiAttempt > WIFI_RETRY_MS) {
    lastWifiAttempt = now;
    WiFi.disconnect();
    WiFi.begin(NETERR_WIFI_SSID, NETERR_WIFI_PASSWORD);
  }

  if (decoder && decoder->isRunning() && !paused) {
    if (!decoder->loop()) nextTrack(1);
  }
  if (now - lastDraw > 350) {
    lastDraw = now;
    drawScreen();
  }
  delay(1);
}
