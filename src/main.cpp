#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <M5Unified.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include "webui.h"
#include "spisal_ca_bundle.h"
#include "neterr_config.h"

static constexpr size_t MAX_DISPLAY_TEXT = 6000;
static constexpr uint32_t WIFI_RETRY_MS = 12000;
static constexpr uint32_t UI_REFRESH_MS = 250;
static constexpr uint32_t AUDIO_RATE = 16000;
static constexpr size_t AUDIO_SECONDS = 5;
static constexpr size_t AUDIO_SAMPLES = AUDIO_RATE * AUDIO_SECONDS;
static constexpr size_t AUDIO_BLOCK = 256;

WebServer server(80);
Preferences prefs;
String displayText = "SPISAL OS AI\nПодключение к точке доступа телефона...";
String groqApiKey;
String textModel = "openai/gpt-oss-20b";
String sttModel = "whisper-large-v3-turbo";
bool redraw = true;
bool mdnsStarted = false;
bool voiceBusy = false;
uint32_t lastWifiRetry = 0;
uint32_t lastUiRefresh = 0;
uint16_t page = 0;
int lastBattery = -1;
wl_status_t lastWifiStatus = WL_IDLE_STATUS;

static void drawScreen() {
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextWrap(true);
  M5.Display.setFont(&fonts::efontJA_16);
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(5, 5);
  M5.Display.print("SPISAL OS AI");
  M5.Display.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  M5.Display.setCursor(5, 24);
  if (WiFi.status() == WL_CONNECTED) M5.Display.printf("WIFI %s", WiFi.localIP().toString().c_str());
  else M5.Display.print("WIFI: CONNECTING");
  M5.Display.setCursor(5, 41);
  M5.Display.printf("BATTERY %d%%", M5.Power.getBatteryLevel());
  M5.Display.drawFastHLine(5, 60, M5.Display.width() - 10, TFT_DARKGREY);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(5, 68);
  const int lines = max(1, (M5.Display.height() - 88) / 17);
  int skip = (int)page * lines;
  int shown = 0;
  String line;
  for (size_t i = 0; i < displayText.length() && shown < lines; ++i) {
    const char c = displayText[i];
    if (c == '\n' || line.length() >= 24) {
      if (skip > 0) --skip;
      else { M5.Display.println(line); ++shown; }
      line = "";
      if (c == '\n') continue;
    }
    line += c;
  }
  if (line.length() && shown < lines && skip == 0) M5.Display.println(line);
  M5.Display.setTextColor(TFT_DARKGREY, TFT_BLACK);
  M5.Display.setCursor(5, M5.Display.height() - 17);
  M5.Display.print("A: UP        B: VOICE");
  redraw = false;
}

static void setDisplay(const String &value) {
  displayText = value.substring(0, MAX_DISPLAY_TEXT);
  page = 0;
  redraw = true;
}

static bool groqRequest(const String &url, const String &contentType,
                        const uint8_t *payload, size_t payloadSize,
                        String &response, int &statusCode) {
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClientSecure tls;
  tls.setCACert(SPISAL_ROOT_CA_BUNDLE);
  HTTPClient https;
  https.setTimeout(30000);
  if (!https.begin(tls, url)) return false;
  https.addHeader("Authorization", "Bearer " + groqApiKey);
  https.addHeader("Content-Type", contentType);
  statusCode = https.POST(const_cast<uint8_t *>(payload), payloadSize);
  if (statusCode > 0) response = https.getString();
  https.end();
  return statusCode >= 200 && statusCode < 300;
}

static bool groqTranscribe(const uint8_t *wav, size_t wavSize, String &transcript) {
  const String boundary = "----SpisalOSVoiceBoundary9d7e3a";
  String body;
  body.reserve(wavSize + 600);
  body += "--" + boundary + "\r\n";
  body += "Content-Disposition: form-data; name=\"model\"\r\n\r\n";
  body += sttModel + "\r\n";
  body += "--" + boundary + "\r\n";
  body += "Content-Disposition: form-data; name=\"language\"\r\n\r\nru\r\n";
  body += "--" + boundary + "\r\n";
  body += "Content-Disposition: form-data; name=\"response_format\"\r\n\r\njson\r\n";
  body += "--" + boundary + "\r\n";
  body += "Content-Disposition: form-data; name=\"file\"; filename=\"spisal-voice.wav\"\r\n";
  body += "Content-Type: audio/wav\r\n\r\n";
  body.concat(reinterpret_cast<const char *>(wav), wavSize);
  body += "\r\n--" + boundary + "--\r\n";
  String response;
  int code = 0;
  const bool ok = groqRequest("https://api.groq.com/openai/v1/audio/transcriptions",
                              "multipart/form-data; boundary=" + boundary,
                              reinterpret_cast<const uint8_t *>(body.c_str()),
                              body.length(), response, code);
  if (!ok) {
    setDisplay("Groq Whisper error\nHTTP " + String(code) + "\nCheck API key / quota.");
    return false;
  }
  JsonDocument doc;
  if (deserializeJson(doc, response)) return false;
  transcript = doc["text"] | "";
  transcript.trim();
  return transcript.length() > 0;
}

static bool groqChat(const String &prompt, String &answer) {
  JsonDocument request;
  request["model"] = textModel;
  request["temperature"] = 0.4;
  request["max_tokens"] = 700;
  JsonArray messages = request["messages"].to<JsonArray>();
  JsonObject systemMessage = messages.add<JsonObject>();
  systemMessage["role"] = "system";
  systemMessage["content"] = "Ты полезный русскоязычный ассистент. Отвечай понятно и кратко.";
  JsonObject userMessage = messages.add<JsonObject>();
  userMessage["role"] = "user";
  userMessage["content"] = prompt;
  String payload;
  serializeJson(request, payload);
  String response;
  int code = 0;
  const bool ok = groqRequest("https://api.groq.com/openai/v1/chat/completions",
                              "application/json",
                              reinterpret_cast<const uint8_t *>(payload.c_str()),
                              payload.length(), response, code);
  if (!ok) {
    setDisplay("Groq AI error\nHTTP " + String(code) + "\nCheck key, model or quota.");
    return false;
  }
  JsonDocument doc;
  if (deserializeJson(doc, response)) return false;
  answer = doc["choices"][0]["message"]["content"] | "";
  answer.trim();
  return answer.length() > 0;
}

static bool runVoiceAssistant(String &transcript, String &answer) {
  if (voiceBusy) return false;
  if (WiFi.status() != WL_CONNECTED) { setDisplay("Нет Wi-Fi.\nПодключи стик к раздаче телефона."); return false; }
  if (groqApiKey.isEmpty()) { setDisplay("Сначала добавь Groq API key\nна странице устройства."); return false; }
  voiceBusy = true;
  setDisplay("MIC ACTIVE\nГовори после сигнала...\nЗапись: 5 секунд");
  M5.Speaker.end();
  if (!M5.Mic.begin()) {
    voiceBusy = false;
    setDisplay("Не удалось включить\nвстроенный микрофон.");
    return false;
  }
  int16_t *pcm = static_cast<int16_t *>(heap_caps_malloc(AUDIO_SAMPLES * sizeof(int16_t),
                                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!pcm) pcm = static_cast<int16_t *>(heap_caps_malloc(AUDIO_SAMPLES * sizeof(int16_t), MALLOC_CAP_8BIT));
  if (!pcm) {
    M5.Mic.end();
    voiceBusy = false;
    setDisplay("Недостаточно памяти\nдля аудиозаписи.");
    return false;
  }
  size_t offset = 0;
  bool captured = true;
  while (offset < AUDIO_SAMPLES) {
    const size_t count = min(AUDIO_BLOCK, AUDIO_SAMPLES - offset);
    const uint32_t waitStart = millis();
    while (!M5.Mic.record(pcm + offset, count, AUDIO_RATE)) {
      if (millis() - waitStart > 2500) { captured = false; break; }
      delay(1);
    }
    if (!captured) break;
    offset += count;
  }
  M5.Mic.end();
  if (!captured) {
    heap_caps_free(pcm);
    voiceBusy = false;
    setDisplay("Ошибка записи микрофона.\nПопробуй ещё раз.");
    return false;
  }

  const size_t pcmBytes = AUDIO_SAMPLES * sizeof(int16_t);
  const size_t wavBytes = 44 + pcmBytes;
  uint8_t *wav = static_cast<uint8_t *>(heap_caps_malloc(wavBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!wav) wav = static_cast<uint8_t *>(heap_caps_malloc(wavBytes, MALLOC_CAP_8BIT));
  if (!wav) {
    heap_caps_free(pcm);
    voiceBusy = false;
    setDisplay("Недостаточно памяти\nдля WAV.");
    return false;
  }
  auto put16 = [&](size_t p, uint16_t v) { wav[p] = v & 0xff; wav[p + 1] = (v >> 8) & 0xff; };
  auto put32 = [&](size_t p, uint32_t v) { wav[p] = v & 0xff; wav[p + 1] = (v >> 8) & 0xff; wav[p + 2] = (v >> 16) & 0xff; wav[p + 3] = (v >> 24) & 0xff; };
  memcpy(wav, "RIFF", 4); put32(4, 36 + pcmBytes); memcpy(wav + 8, "WAVEfmt ", 8);
  put32(16, 16); put16(20, 1); put16(22, 1); put32(24, AUDIO_RATE);
  put32(28, AUDIO_RATE * 2); put16(32, 2); put16(34, 16);
  memcpy(wav + 36, "data", 4); put32(40, pcmBytes); memcpy(wav + 44, pcm, pcmBytes);
  heap_caps_free(pcm);

  setDisplay("Отправляю голос\nв Groq Whisper...");
  const bool transcribed = groqTranscribe(wav, wavBytes, transcript);
  heap_caps_free(wav);
  if (!transcribed) {
    voiceBusy = false;
    if (displayText.startsWith("Отправляю голос")) setDisplay("Не удалось распознать речь.\nПроверь Groq и повтори.");
    return false;
  }
  setDisplay("РЕЧЬ:\n" + transcript + "\n\nДумаю...");
  const bool answered = groqChat(transcript, answer);
  voiceBusy = false;
  if (!answered) return false;
  setDisplay("YOU:\n" + transcript + "\n\nAIL:\n" + answer);
  return true;
}

static bool runTextAssistant(const String &prompt, String &answer) {
  if (groqApiKey.isEmpty()) { setDisplay("Добавь Groq API key\nв настройках на телефоне."); return false; }
  if (prompt.isEmpty()) return false;
  setDisplay("Отправляю запрос\nв Groq...");
  if (!groqChat(prompt, answer)) return false;
  setDisplay("YOU:\n" + prompt + "\n\nAIL:\n" + answer);
  return true;
}

static void root() { server.send_P(200, "text/html; charset=utf-8", SPISAL_WEB_PAGE); }

static void status() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  JsonDocument doc;
  doc["device"] = "M5StickS3";
  doc["os"] = "Spisal OS AI 3.1";
  doc["wifi"] = connected;
  doc["ip"] = connected ? WiFi.localIP().toString() : "";
  doc["rssi"] = connected ? WiFi.RSSI() : 0;
  doc["battery"] = M5.Power.getBatteryLevel();
  doc["api_configured"] = !groqApiKey.isEmpty();
  String json;
  serializeJson(doc, json);
  server.send(200, "application/json; charset=utf-8", json);
}

static void saveConfig() {
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_json\"}");
    return;
  }
  String key = doc["api_key"] | "";
  String model = doc["text_model"] | textModel;
  String audio = doc["stt_model"] | sttModel;
  key.trim(); model.trim(); audio.trim();
  if (key.length() > 180 || model.length() > 100 || audio.length() > 100) {
    server.send(413, "application/json", "{\"ok\":false,\"error\":\"too_long\"}");
    return;
  }
  if (!key.isEmpty()) { groqApiKey = key; prefs.putString("groq_key", groqApiKey); }
  if (!model.isEmpty()) { textModel = model; prefs.putString("text_model", textModel); }
  if (!audio.isEmpty()) { sttModel = audio; prefs.putString("stt_model", sttModel); }
  server.send(200, "application/json", "{\"ok\":true,\"saved\":true}");
}

static void testGroq() {
  if (groqApiKey.isEmpty()) { server.send(400, "application/json", "{\"ok\":false,\"error\":\"missing_key\"}"); return; }
  WiFiClientSecure tls;
  tls.setCACertBundle(x509_crt_bundle);
  HTTPClient https;
  https.setTimeout(15000);
  if (!https.begin(tls, "https://api.groq.com/openai/v1/models")) {
    server.send(502, "application/json", "{\"ok\":false,\"error\":\"tls_begin_failed\"}");
    return;
  }
  https.addHeader("Authorization", "Bearer " + groqApiKey);
  const int code = https.GET();
  https.end();
  if (code >= 200 && code < 300) server.send(200, "application/json", "{\"ok\":true,\"message\":\"Groq connection OK\"}");
  else {
    String out = "{\"ok\":false,\"http\":" + String(code) + "}";
    server.send(502, "application/json", out);
  }
}

static void voiceRequest() {
  String transcript, answer;
  const bool ok = runVoiceAssistant(transcript, answer);
  JsonDocument doc;
  doc["ok"] = ok;
  doc["transcript"] = transcript;
  doc["answer"] = answer;
  String out;
  serializeJson(doc, out);
  server.send(ok ? 200 : 502, "application/json; charset=utf-8", out);
}

static void textRequest() {
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_json\"}");
    return;
  }
  String prompt = doc["prompt"] | "";
  prompt.trim();
  if (prompt.isEmpty() || prompt.length() > 2000) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"empty_or_too_long\"}");
    return;
  }
  String answer;
  const bool ok = runTextAssistant(prompt, answer);
  JsonDocument outDoc;
  outDoc["ok"] = ok;
  outDoc["answer"] = answer;
  String out;
  serializeJson(outDoc, out);
  server.send(ok ? 200 : 502, "application/json; charset=utf-8", out);
}

static void clearText() {
  setDisplay("SPISAL OS AI\nГотов к новому запросу.\nНажми B для голоса.");
  server.send(200, "application/json", "{\"ok\":true}");
}

static void notFound() { server.send(404, "application/json", "{\"ok\":false,\"error\":\"not_found\"}"); }

static void beginWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(NETERR_WIFI_SSID, NETERR_WIFI_PASSWORD);
  lastWifiRetry = millis();
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(1);
  M5.Display.setBrightness(170);
  prefs.begin("spisal-ai", false);
  groqApiKey = prefs.getString("groq_key", "");
  textModel = prefs.getString("text_model", "openai/gpt-oss-20b");
  sttModel = prefs.getString("stt_model", "whisper-large-v3-turbo");
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setFont(&fonts::efontJA_16);
  M5.Display.setCursor(5, 8);
  M5.Display.println("SPISAL OS AI");
  M5.Display.println("Wi-Fi CLIENT");
  M5.Display.println("Joining phone hotspot...");
  beginWifi();
  server.on("/", HTTP_GET, root);
  server.on("/api/status", HTTP_GET, status);
  server.on("/api/config", HTTP_POST, saveConfig);
  server.on("/api/test", HTTP_POST, testGroq);
  server.on("/api/voice", HTTP_POST, voiceRequest);
  server.on("/api/ask", HTTP_POST, textRequest);
  server.on("/api/clear", HTTP_POST, clearText);
  server.begin();
}

void loop() {
  server.handleClient();
  M5.update();
  if (M5.BtnA.wasPressed()) { ++page; redraw = true; }
  if (M5.BtnB.wasPressed() && !voiceBusy) {
    String transcript, answer;
    runVoiceAssistant(transcript, answer);
  }

  const uint32_t now = millis();
  const wl_status_t wifiStatus = WiFi.status();
  if (wifiStatus == WL_CONNECTED && !mdnsStarted) {
    mdnsStarted = MDNS.begin("spisal");
    setDisplay("SPISAL OS AI\nWi-Fi connected\nIP: " + WiFi.localIP().toString() +
               "\nOpen http://" + WiFi.localIP().toString() +
               "\nB: speak to AI");
  } else if (wifiStatus != WL_CONNECTED && mdnsStarted) {
    MDNS.end();
    mdnsStarted = false;
    setDisplay("Wi-Fi disconnected.\nReconnecting to phone hotspot...");
  }
  if (wifiStatus != WL_CONNECTED && now - lastWifiRetry >= WIFI_RETRY_MS) {
    lastWifiRetry = now;
    WiFi.disconnect();
    WiFi.begin(NETERR_WIFI_SSID, NETERR_WIFI_PASSWORD);
  }
  if (now - lastUiRefresh >= UI_REFRESH_MS) {
    lastUiRefresh = now;
    const int battery = M5.Power.getBatteryLevel();
    if (battery != lastBattery || wifiStatus != lastWifiStatus) {
      lastBattery = battery;
      lastWifiStatus = wifiStatus;
      redraw = true;
    }
  }
  if (redraw) drawScreen();
  delay(2);
}
