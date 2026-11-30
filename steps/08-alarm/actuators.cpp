#include "actuators.h"
#include "config.h"
#include "state.h"

void setLed(bool on) {
  state.ledOn = on;
  digitalWrite(PIN_LED, on ? HIGH : LOW);
  Serial.printf("LED %s\n", on ? "ON" : "OFF");
}

void setRelay(bool on) {
  state.relayOn = on;
  bool level = RELAY_ACTIVE_LOW ? !on : on;
  digitalWrite(PIN_RELAY, level ? HIGH : LOW);
  Serial.printf("Relay %s\n", on ? "ON" : "OFF");
}

void setBuzzer(bool on) {
  if (on == state.buzzerOn) return;   // 상태가 같으면 아무것도 안 함 (불필요한 재시작 방지)
  state.buzzerOn = on;

  if (BUZZER_ACTIVE) {                // 능동 부저: HIGH만 주면 소리
    digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
  } else {                            // 수동 부저(Wokwi): 주파수 신호 필요
    if (on) tone(PIN_BUZZER, BUZZER_FREQ);
    else    noTone(PIN_BUZZER);
  }
}

void setAlarmLed(bool on) {
  if (on == state.alarmLedOn) return;
  state.alarmLedOn = on;
  digitalWrite(PIN_ALARM_LED, on ? HIGH : LOW);
}

void actuatorsBegin() {
  digitalWrite(PIN_RELAY, RELAY_ACTIVE_LOW ? HIGH : LOW);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_ALARM_LED, OUTPUT);
  setLed(false);
  setRelay(false);
}
