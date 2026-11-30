#include "alarm.h"
#include "config.h"
#include "actuators.h"
#include "net.h"

const char* alarmStateName(AlarmState s) {
  switch (s) {
    case AlarmState::DISARMED:  return "DISARMED";
    case AlarmState::ARMING:    return "ARMING";
    case AlarmState::ARMED:     return "ARMED";
    case AlarmState::TRIGGERED: return "TRIGGERED";
  }
  return "UNKNOWN";
}

// 상태 전환: 모든 전환은 이 함수 하나를 거친다
static void enterState(AlarmState next) {
  state.alarm = next;
  state.alarmSince = millis();
  Serial.printf("Alarm -> %s\n", alarmStateName(next));

  // 감시 중이거나 꺼지면 소리와 LED 정리
  if (next == AlarmState::DISARMED || next == AlarmState::ARMED) {
    setBuzzer(false);
    setAlarmLed(false);
  }

  char msg[32];
  snprintf(msg, sizeof(msg), "alarm:%s", alarmStateName(next));
  netPublishEvent(msg);
  netPublishState();
}

void alarmArm() {
  if (state.alarm == AlarmState::DISARMED) enterState(AlarmState::ARMING);
}

void alarmDisarm() {
  if (state.alarm != AlarmState::DISARMED) enterState(AlarmState::DISARMED);
}

void alarmToggle() {
  if (state.alarm == AlarmState::DISARMED) alarmArm();
  else                                     alarmDisarm();
}

void alarmUpdate() {
  unsigned long elapsed = millis() - state.alarmSince;   // 현재 상태가 된 지 얼마나 지났나

  switch (state.alarm) {
    case AlarmState::DISARMED:
      break;

    case AlarmState::ARMING:
      setBuzzer(elapsed % 1000 < 100);     // 1초마다 0.1초 "삑"
      setAlarmLed(elapsed % 1000 < 500);   // 1초마다 깜빡
      if (elapsed >= ARM_DELAY_MS) enterState(AlarmState::ARMED);
      break;

    case AlarmState::ARMED:
      if (state.motion) enterState(AlarmState::TRIGGERED);
      break;

    case AlarmState::TRIGGERED:
      setAlarmLed(elapsed % 500 < 250);                               // 빠르게 깜빡
      setBuzzer(elapsed < ALARM_SOUND_MS && elapsed % 400 < 200);     // 30초 동안 "삐-삐-"
      break;
  }
}
