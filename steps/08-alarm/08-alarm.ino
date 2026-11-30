#include "config.h"
#include "settings.h"
#include "state.h"
#include "debounce.h"
#include "sensors.h"
#include "screen.h"
#include "actuators.h"
#include "net.h"
#include "alarm.h"
#include "automation.h"

SensorState state;
Settings settings;   // settings.h의 extern이 가리키는 실제 변수

DebouncedInput button;
int currentPage = 0;
bool redrawNow = false;

unsigned long pressStart = 0;   // 버튼을 누르기 시작한 시각
bool longFired = false;         // 이번 누름에서 길게 누르기가 이미 실행됐나

unsigned long lastInput = 0, lastLight = 0, lastDht = 0, lastScreen = 0;
unsigned long lastAlarm = 0, lastAuto = 0;

void handleButton() {
  button.update();

  if (button.activated()) {            // 누르기 시작
    pressStart = millis();
    longFired = false;
  }

  // 길게 누름: 누르고 있는 동안 1초가 되는 순간 한 번만 실행
  if (button.isActive() && !longFired && millis() - pressStart >= LONG_PRESS_MS) {
    longFired = true;
    alarmToggle();
    redrawNow = true;
  }

  // 짧게 누름: 뗄 때 판단 (길게 누름이 이미 실행됐으면 무시)
  if (button.deactivated() && !longFired) {
    currentPage = (currentPage + 1) % PAGE_COUNT;
    redrawNow = true;
    Serial.printf("Page -> %d\n", currentPage + 1);
  }
}

void setup() {
  Serial.begin(115200);

  sensorsBegin();
  actuatorsBegin();
  button.begin(PIN_BTN, true, BTN_DEBOUNCE_MS, INPUT_PULLUP);

  if (!screenBegin()) {
    Serial.println("OLED init failed");
    while (true) delay(1000);
  }
  screenShowBoot();
  netBegin();
}

void loop() {
  unsigned long now = millis();
  netLoop();   // MQTT는 자주 처리해야 해서 타이머 없이 매번 호출

  if (now - lastInput >= INPUT_INTERVAL) {
    lastInput = now;
    sensorsReadInputs();
    handleButton();
  }
  if (now - lastLight >= LIGHT_INTERVAL) {
    lastLight = now;
    sensorsReadLight();
  }
  if (now - lastDht >= DHT_INTERVAL) {
    lastDht = now;
    sensorsReadDht();
  }
  if (now - lastAlarm >= ALARM_INTERVAL) {
    lastAlarm = now;
    alarmUpdate();
  }
  if (now - lastAuto >= AUTOMATION_INTERVAL) {
    lastAuto = now;
    automationUpdate();
  }
  if (redrawNow || now - lastScreen >= SCREEN_INTERVAL) {
    lastScreen = now;
    redrawNow = false;
    screenDraw(currentPage);
  }
}
