#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <M5Unified.h>
#include "webui.h"
#include "neterr_config.h"

static constexpr size_t MAX_DISPLAY_TEXT = 6000;
static constexpr uint32_t WIFI_RETRY_MS = 12000;
static constexpr uint32_t UI_REFRESH_MS = 250;

WebServer server(80);
String displayText = "SPISAL OS 3.0\nПодключение к точке доступа телефона...";
bool redraw = true;
bool mdnsStarted = false;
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
  M5.Display.print("SPISAL OS 3.0");
  M5.Display.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  M5.Display.setCursor(5, 24);
  if (WiFi.status() == WL_CONNECTED) M5.Display.printf("WIFI %s", WiFi.localIP().toString().c_str());
  else M5.Display.print("WIFI: CONNECTING");
  M5.Display.setCursor(5, 41);
  const int battery = M5.Power.getBatteryLevel();
  M5.Display.printf("BATTERY %d%%", battery);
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
  M5.Display.print("A: UP        B: DOWN");
  redraw = false;
}

static void root() { server.send_P(200, "text/html; charset=utf-8", SPISAL_WEB_PAGE); }

static void status() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  const int battery = M5.Power.getBatteryLevel();
  String json = "{\"device\":\"M5StickS3\",\"os\":\"Spisal OS 3.0\",\"wifi\":";
  json += connected ? "true" : "false";
  json += ",\"ip\":\"" + (connected ? WiFi.localIP().toString() : String("")) + "\"";
  json += ",\"rssi\":" + String(connected ? WiFi.RSSI() : 0);
  json += ",\"battery\":" + String(battery) + "}";
  server.send(200, "application/json; charset=utf-8", json);
}

static void textIn() {
  String body = server.arg("plain");
  body.trim();
  if (!body.length()) { server.send(400, "application/json", "{\"ok\":false,\"error\":\"empty\"}"); return; }
  if (body.length() > MAX_DISPLAY_TEXT) { server.send(413, "application/json", "{\"ok\":false,\"error\":\"too_long\"}"); return; }
  displayText = body;
  page = 0;
  redraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

static void clearText() {
  displayText = "SPISAL OS 3.0\nГотов к новому запросу.";
  page = 0;
  redraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

static void notFound() { server.send(404, "application/json", "{\"ok\":false,\"error\":\"not_found\"}"); }

static void beginWifi() {
  WiFi.mode(WIFI_STA); // Client only. Never start a hotspot.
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
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setFont(&fonts::efontJA_16);
  M5.Display.setCursor(5, 8);
  M5.Display.println("SPISAL OS 3.0");
  M5.Display.println("Wi-Fi CLIENT");
  M5.Display.println("Joining phone hotspot...");
  beginWifi();
  server.on("/", HTTP_GET, root);
  server.on("/api/status", HTTP_GET, status);
  server.on("/api/text", HTTP_POST, textIn);
  server.on("/api/clear", HTTP_POST, clearText);
  server.onNotFound(notFound);
  server.begin();
}

void loop() {
  server.handleClient();
  M5.update();
  if (M5.BtnA.wasPressed() && page > 0) { --page; redraw = true; }
  if (M5.BtnB.wasPressed()) { ++page; redraw = true; }

  const uint32_t now = millis();
  const wl_status_t wifiStatus = WiFi.status();
  if (wifiStatus == WL_CONNECTED && !mdnsStarted) {
    mdnsStarted = MDNS.begin("spisal");
    displayText = "SPISAL OS 3.0\nWi-Fi connected\nIP: " + WiFi.localIP().toString() +
                  "\nOpen http://" + WiFi.localIP().toString();
    page = 0;
    redraw = true;
  } else if (wifiStatus != WL_CONNECTED && mdnsStarted) {
    MDNS.end();
    mdnsStarted = false;
    displayText = "Wi-Fi disconnected.\nReconnecting to phone hotspot...";
    page = 0;
    redraw = true;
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
