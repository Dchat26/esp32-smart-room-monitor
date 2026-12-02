#include "screen.h"
#include "config.h"
#include "state.h"
#include "sensors.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include "settings.h"

static Adafruit_SSD1306 oled(SCREEN_W, SCREEN_H, &Wire, -1);

static const int COL_VALUE = 54;   // 값 시작 x (라벨 8글자 × 6px)

// ===== 공통 그리기 =====
static void drawHeader(const char* title, int page) {
    // 경보 감시 중이면 "A" 표시
  oled.setCursor(SCREEN_W - 44, 0);
  oled.print(state.alarm == AlarmState::ARMED ? "A" : " ");
    // 연결 표시: W = Wi-Fi, M = MQTT
  oled.setCursor(SCREEN_W - 36, 0);
  oled.print(state.wifiOk ? "W" : " ");
  oled.setCursor(SCREEN_W - 28, 0);
  oled.print(state.mqttOk ? "M" : " ");
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.print(title);

  // 오른쪽 위에 페이지 번호 "1/3" (3글자 × 6px = 18px)
  oled.setCursor(SCREEN_W - 18, 0);
  oled.printf("%d/%d", page + 1, PAGE_COUNT);

  oled.drawLine(0, 10, SCREEN_W - 1, 10, SSD1306_WHITE);
}

static void drawRow(int y, const char* label, int col = COL_VALUE) {
  oled.setCursor(0, y);
  oled.print(label);
  oled.setCursor(col, y);
}

// ===== 페이지 1: 방 상태 =====
static void drawStatusPage() {
  drawHeader("ROOM STATUS", 0);

  drawRow(16, "Temp/Hum");
  if (state.dhtOk) {
    if (state.climateWarn) oled.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    oled.printf("%.1fC %.0f%%", state.temperature, state.humidity);
    oled.setTextColor(SSD1306_WHITE);
  } else {
    oled.print("ERROR");
  }

  drawRow(28, "Light");
  oled.printf("%3d%% %s", state.lightPct, lightLabel(state.lightPct));

  drawRow(40, "Motion");
  if (state.motion) {
    oled.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    oled.print(" DETECTED ");
    oled.setTextColor(SSD1306_WHITE);
  } else {
    oled.print("none");
  }

  drawRow(52, "Object");
  oled.printf("%s  #%d", state.obstacle ? "NEAR" : "clear", state.objectCount);
}

// ===== 페이지 2: 온습도 상세 =====
static void drawClimatePage() {
  drawHeader("CLIMATE", 1);

  if (!state.dhtOk) {
    oled.setTextSize(2);
    oled.setCursor(0, 24);
    oled.print("SENSOR");
    oled.setCursor(0, 44);
    oled.print("ERROR");
    return;
  }

  oled.setTextSize(2);
  oled.setCursor(0, 16);
  oled.printf("%.1f C", state.temperature);
  oled.setCursor(0, 36);
  oled.printf("%.1f %%", state.humidity);

  oled.setTextSize(1);
  oled.setCursor(0, 56);
  oled.printf("Feels like %.1f C", state.heatIndex);
}

// ===== 페이지 3: 시스템 정보 ===== 
static void drawSystemPage() {
  drawHeader("SYSTEM", 2);

  unsigned long sec = millis() / 1000;
  drawRow(16, "Uptime", 42);
  oled.printf("%02lu:%02lu:%02lu", sec / 3600, (sec / 60) % 60, sec % 60);

  drawRow(25, "WiFi", 42);
  if (state.wifiOk) oled.print(WiFi.localIP());
  else              oled.print("connecting");

  drawRow(34, "MQTT", 42);
  oled.print(state.mqttOk ? "connected" : "--");

  drawRow(43, "Output", 42);
  oled.printf("L:%s%s R:%s",
              state.ledOn ? "ON" : "--",
              settings.autoLight ? "(A)" : "",
              state.relayOn ? "ON" : "--");

  drawRow(52, "Heap", 42);
  oled.printf("%u KB", ESP.getFreeHeap() / 1024);
}

// ===== 외부 공개 함수 =====
bool screenBegin() {
  Wire.begin(PIN_SDA, PIN_SCL);
  return oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
}

void screenShowBoot() {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.println("Smart Room Monitor");
  oled.println("Starting...");
  oled.display();
}

// ===== 경보 화면 =====
static void drawArmingScreen() {
  unsigned long elapsed = millis() - state.alarmSince;
  unsigned long left = (elapsed >= ARM_DELAY_MS) ? 0 : (ARM_DELAY_MS - elapsed + 999) / 1000;

  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(28, 0);
  oled.print("ARMING");
  oled.setTextSize(3);
  oled.setCursor(left >= 10 ? 46 : 55, 26);
  oled.printf("%lu", left);
  oled.setTextSize(1);
  oled.setCursor(4, 56);
  oled.print("Hold button: cancel");
}

static void drawAlarmScreen() {
  bool invert = (millis() / 300) % 2;   // 0.3초마다 반전
  uint16_t fg = SSD1306_WHITE;

  if (invert) {
    oled.fillRect(0, 16, SCREEN_W, SCREEN_H - 16, SSD1306_WHITE);   // 파란 구역(y 16~63)만 채움
    fg = SSD1306_BLACK;
  }

  oled.setTextColor(fg);
  oled.setTextSize(3);
  oled.setCursor(10, 28);   // "ALARM!" 108px 폭 → x = (128-108)/2 = 10
  oled.print("ALARM!");     // 높이 24px → 파란 구역 가운데(약 y 40)에 오도록 y = 28
}

void screenDraw(int page) {
  oled.clearDisplay();

  if (state.alarm == AlarmState::ARMING) {
    drawArmingScreen();
  } else if (state.alarm == AlarmState::TRIGGERED) {
    drawAlarmScreen();
  } else {
    switch (page) {
      case 0:  drawStatusPage();  break;
      case 1:  drawClimatePage(); break;
      default: drawSystemPage();  break;
    }
  }
  oled.display();
}
