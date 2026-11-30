#pragma once
#include <Arduino.h>

// 경보 상태 (상태 머신)
enum class AlarmState { DISARMED, ARMING, ARMED, TRIGGERED };

struct SensorState {
  // 온습도
  float temperature = NAN;
  float humidity    = NAN;
  float heatIndex   = NAN;
  bool  dhtOk       = false;
  int   dhtErrorCount = 0;

  // 조도, 움직임, 물체
  int   lightPct    = 0;
  bool  motion      = false;
  bool  obstacle    = false;
  int   objectCount = 0;

  // 출력
  bool  ledOn       = false;
  bool  relayOn     = false;
  bool  buzzerOn    = false;
  bool  alarmLedOn  = false;

  // 연결
  bool  wifiOk      = false;
  bool  mqttOk      = false;

  // 경보, 경고
  AlarmState    alarm      = AlarmState::DISARMED;
  unsigned long alarmSince = 0;      // 현재 경보 상태가 시작된 시각
  bool          climateWarn = false;
};

extern SensorState state;
