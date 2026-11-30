#pragma once
#include <Arduino.h>

// ===== 핀 =====
constexpr int PIN_DHT = 4;
constexpr int PIN_LDR = 34;
constexpr int PIN_PIR = 27;
constexpr int PIN_IR  = 26;
constexpr int PIN_BTN = 19;
constexpr int PIN_SDA = 21;
constexpr int PIN_SCL = 22;

// ===== 센서 =====
#define DHT_TYPE DHT22                    // 실물 DHT11이면 DHT11
constexpr bool LDR_BRIGHT_IS_LOW = true;  // 밝을수록 값이 작아지는 모듈

// ===== 화면 =====
constexpr int SCREEN_W = 128;
constexpr int SCREEN_H = 64;
constexpr uint8_t OLED_ADDR = 0x3C;
constexpr int PAGE_COUNT = 3;

// ===== 작업 주기 (ms) =====
constexpr unsigned long INPUT_INTERVAL  = 5;     // 버튼, PIR, 적외선
constexpr unsigned long LIGHT_INTERVAL  = 200;   // 조도
constexpr unsigned long DHT_INTERVAL    = 2000;  // 온습도
constexpr unsigned long SCREEN_INTERVAL = 250;   // 화면 갱신

// ===== 디바운싱 (ms) =====
constexpr unsigned long BTN_DEBOUNCE_MS = 50;
constexpr unsigned long IR_DEBOUNCE_MS  = 30;
constexpr unsigned long PIR_DEBOUNCE_MS = 10;

// ===== 출력 =====
constexpr int  PIN_LED   = 16;
constexpr int  PIN_RELAY = 23;
constexpr bool RELAY_ACTIVE_LOW = false;   // 실물 모듈이 LOW에서 켜지면 true

// ===== MQTT =====
constexpr const char* MQTT_HOST = "broker.hivemq.com";
constexpr int MQTT_PORT = 1883;
#define TOPIC_BASE "dchat26/srm"           // 공개 브로커라 나만의 고유 이름으로

constexpr unsigned long PUBLISH_INTERVAL   = 5000;   // 상태 발행 주기
constexpr unsigned long RECONNECT_INTERVAL = 5000;   // MQTT 재연결 시도 간격

// ===== 경보 =====
constexpr int  PIN_BUZZER    = 25;
constexpr int  PIN_ALARM_LED = 17;
constexpr bool BUZZER_ACTIVE = false;   // Wokwi 부저 = false(tone 사용), 실물 능동 부저 = true
constexpr int  BUZZER_FREQ   = 2000;    // tone 주파수 (Hz)

constexpr unsigned long ARM_DELAY_MS   = 10000;   // 경보를 켜고 나갈 시간
constexpr unsigned long ALARM_SOUND_MS = 30000;   // 경보음 최대 지속 시간
constexpr unsigned long LONG_PRESS_MS  = 1000;    // 길게 누르기 기준

// ===== 작업 주기 (추가) =====
constexpr unsigned long ALARM_INTERVAL      = 50;    // 경보 패턴 (부저·LED 깜빡임)
constexpr unsigned long AUTOMATION_INTERVAL = 500;   // 자동 조명, 온습도 경고
