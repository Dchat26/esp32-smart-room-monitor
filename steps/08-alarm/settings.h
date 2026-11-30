#pragma once

// MQTT로 원격 변경할 수 있는 설정값
struct Settings {
  bool  autoLight   = true;   // 자동 조명 사용 여부
  int   lightOnPct  = 25;     // 밝기가 이 값 이하면 LED 켜기
  int   lightOffPct = 40;     // 밝기가 이 값 이상이면 LED 끄기
  float tempHigh    = 30.0;   // 온도 경고 기준 (°C)
  float humHigh     = 70.0;   // 습도 경고 기준 (%)
};

extern Settings settings;   // 실제 변수는 .ino에 있음
