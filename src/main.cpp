#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <M5Unified.h>
#include "webui.h"
#include "neterr_config.h"

// Network/API configuration is intentionally kept outside this source file.
static constexpr uint32_t UI_TICK_MS = 4;
static constexpr size_t MAX_DISPLAY_TEXT = 6000;

WebServer server(80);
String displayText = "NetErrror OS 2.0\nПодключи стик к Wi-Fi через neterr_config.h";
bool redraw = true;
bool wifiStarted = false;
uint32_t lastUiTick = 0;
uint16_t page = 0;

static void cors() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.sendHeader("Cache-Control", "no-store");
}
static void options() { cors(); server.send(204); }

static void drawScreen() {
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setFont(&fonts::efontJA_16);
  M5.Display.setTextSize(1);
  M5.Display.setTextWrap(true);
  M5.Display.setCursor(5, 5);
  M5.Display.setTextColor(TFT_CYAN, TFT_BLACK);
  M5.Display.println("NETERROR OS");
  M5.Display.setTextColor(TFT_DARKGREY, TFT_BLACK);
  M5.Display.setCursor(5, 23);
  if (WiFi.status() == WL_CONNECTED) {
    M5.Display.printf("WIFI %s  %ddBm", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else {
    M5.Display.println("WIFI CONNECTING...");
  }
  M5.Display.drawFastHLine(5, 40, M5.Display.width()-10, TFT_DARKGREY);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(5, 47);
  const int lines = max(1, (M5.Display.height()-68)/17);
  int start = (int)page * lines;
  int shown = 0;
  String line;
  for (size_t i=0; i<displayText.length() && shown<lines; ++i) {
    char c=displayText[i];
    if (c=='\n' || line.length()>=25) {
      if (start-- <= 0) { M5.Display.println(line); shown++; }
      line="";
      if (c=='\n') continue;
    }
    line += c;
  }
  if (line.length() && shown<lines && start<=0) M5.Display.println(line);
  M5.Display.setTextColor(TFT_DARKGREY, TFT_BLACK);
  M5.Display.setCursor(5, M5.Display.height()-16);
  M5.Display.print("A: UP       B: DOWN");
  redraw=false;
}

static void root() {
  cors();
  server.send_P(200, "text/html; charset=utf-8", NETERROR_WEB_PAGE);
}
static void status() {
  cors();
  String ip = WiFi.status()==WL_CONNECTED ? WiFi.localIP().toString() : "";
  String json = "{\"device\":\"M5StickS3\",\"os\":\"NetErrror OS 2.0\",\"wifi\":";
  json += WiFi.status()==WL_CONNECTED ? "true" : "false";
  json += ",\"ip\":\"" + ip + "\",\"rssi\":" + String(WiFi.status()==WL_CONNECTED ? WiFi.RSSI() : 0) + "}";
  server.send(200, "application/json; charset=utf-8", json);
}
static void textIn() {
  cors();
  String body=server.arg("plain");
  body.trim();
  if (!body.length()) { server.send(400,"application/json","{\"ok\":false,\"error\":\"empty\"}"); return; }
  if (body.length()>MAX_DISPLAY_TEXT) { server.send(413,"application/json","{\"ok\":false,\"error\":\"too_long\"}"); return; }
  displayText=body;
  page=0;
  redraw=true;
  server.send(200,"application/json","{\"ok\":true}");
}
static void clearText() {
  cors();
  displayText="NetErrror OS 2.0\nГотов к новому запросу.";
  page=0; redraw=true;
  server.send(200,"application/json","{\"ok\":true}");
}
static void notFound() {
  cors();
  server.send(404,"application/json","{\"ok\":false,\"error\":\"not_found\"}");
}

void setup() {
  auto cfg=M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(1);
  M5.Display.setBrightness(170);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE,TFT_BLACK);
  M5.Display.setFont(&fonts::efontJA_16);
  M5.Display.setCursor(5,10);
  M5.Display.println("NETERROR OS 2.0");
  M5.Display.println("Wi-Fi client mode");

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(NETERR_WIFI_SSID, NETERR_WIFI_PASSWORD);

  server.on("/",HTTP_GET,root);
  server.on("/api/status",HTTP_GET,status);
  server.on("/api/text",HTTP_POST,textIn);
  server.on("/api/clear",HTTP_POST,clearText);
  server.on("/api/text",HTTP_OPTIONS,options);
  server.on("/api/status",HTTP_OPTIONS,options);
  server.begin();
}

void loop() {
  server.handleClient();
  M5.update();
  if (M5.BtnA.wasPressed() && page>0) { --page; redraw=true; }
  if (M5.BtnB.wasPressed()) { ++page; redraw=true; }
  const uint32_t now=millis();
  if (now-lastUiTick>=UI_TICK_MS) {
    lastUiTick=now;
    if (WiFi.status()==WL_CONNECTED && !wifiStarted) {
      wifiStarted=true;
      MDNS.begin("neterror");
      displayText="NETERROR OS 2.0\nWi-Fi connected\nIP: "+WiFi.localIP().toString()+"\nOpen http://"+WiFi.localIP().toString();
      page=0; redraw=true;
    } else if (WiFi.status()!=WL_CONNECTED && wifiStarted) {
      wifiStarted=false;
      displayText="Wi-Fi disconnected.\nCheck neterr_config.h";
      redraw=true;
    }
  }
  if (redraw) drawScreen();
  delay(1);
}
