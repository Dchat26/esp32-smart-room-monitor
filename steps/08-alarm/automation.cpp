#include "automation.h"
#include "config.h"
#include "settings.h"
#include "state.h"
#include "actuators.h"
#include "net.h"

// 자동 조명 (히스테리시스)
static void updateAutoLight() {
  if (!settings.autoLight) return;

  if (!state.ledOn && state.lightPct <= settings.lightOnPct) {
    setLed(true);
    netPublishEvent("light:auto_on");
    netPublishState();
  } else if (state.ledOn && state.lightPct >= settings.lightOffPct) {
    setLed(false);
    netPublishEvent("light:auto_off");
    netPublishState();
  }
  // 두 기준 사이에서는 현재 상태 유지
}

// 온습도 경고 (히스테리시스: 온도 1°C, 습도 5% 여유)
static void updateClimateWarning() {
  if (!state.dhtOk) return;

  bool warn = state.climateWarn;
  bool over  = state.temperature >= settings.tempHigh || state.humidity >= settings.humHigh;
  bool clear = state.temperature <= settings.tempHigh - 1.0 &&
               state.humidity    <= settings.humHigh  - 5.0;

  if (!warn && over)  warn = true;
  if (warn && clear)  warn = false;

  if (warn != state.climateWarn) {     // 바뀌었을 때만 알림
    state.climateWarn = warn;
    Serial.printf("Climate %s\n", warn ? "WARNING" : "OK");
    netPublishEvent(warn ? "climate:warn" : "climate:ok");
    netPublishState();
  }
}

void automationUpdate() {
  updateAutoLight();
  updateClimateWarning();
}
