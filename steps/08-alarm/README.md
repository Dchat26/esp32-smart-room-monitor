# 08. 경보 모드 + 자동화 (Alarm & Automation)

센서 값을 보여 주기만 하던 단계에서 나아가, ESP32가 센서 값을 보고 **스스로 판단해서 동작**하도록 만들었다.

| 기능 | 내용 |
|---|---|
| **경보 모드** | 버튼 길게 누르기 또는 MQTT로 켜기 → 10초 뒤 감시 시작 → 움직임 감지 시 부저·빨간 LED·MQTT 알림 |
| **자동 조명** | 어두우면 LED 켜기, 밝으면 끄기 (히스테리시스) |
| **온습도 경고** | 기준을 넘으면 OLED 강조와 MQTT 알림 (히스테리시스) |
| **원격 설정** | MQTT로 조명 기준값·경고 기준값 변경 (범위 검증) |

- **시뮬레이션:** [Wokwi에서 실행하기](https://wokwi.com/projects/482091230580642817)
- **언어:** C++ (Arduino framework)
- **라이브러리:** PubSubClient, DHT sensor library (Adafruit), Adafruit Unified Sensor, Adafruit SSD1306, Adafruit GFX Library

---

## 핵심 개념

### 1. 상태 머신 (State Machine)
경보 장치는 **현재 상태**에 따라 같은 입력에도 다르게 반응한다. 움직임이 감지되어도 꺼져 있으면 무시하고, 감시 중이면 경보를 울린다.

```
            길게 누름/ARM               10초 경과
 [DISARMED] ──────────────→ [ARMING] ──────────→ [ARMED]
 (꺼짐)      ←──────────────  (나갈 시간)            │
     ↑          길게 누름/DISARM                     │ 움직임 감지
     │                                              ↓
     └─────────── 길게 누름/DISARM ──────────── [TRIGGERED]
                                                (경보 울림)
```

| 상태 | 동작 |
|---|---|
| DISARMED | 아무것도 하지 않음 |
| ARMING | 1초마다 "삑" + 카운트다운 (방을 나갈 시간) |
| ARMED | 움직임 감시, 헤더에 `A` 표시 |
| TRIGGERED | 부저·빨간 LED 깜빡임, `ALARM!` 화면, MQTT 경보. **해제할 때까지 유지** |

- **ARMING(exit delay)이 필요한 이유:** 켜자마자 감시하면 켠 사람의 움직임으로 즉시 경보가 울린다.
- **경보음 30초 제한:** 아무도 없을 때 경보음이 계속 울리는 것을 막는다. 소리가 멈춰도 LED는 계속 깜빡이고 경보 상태는 유지된다.

### 2. 히스테리시스 (Hysteresis)
기준값이 하나면 값이 기준 근처에서 흔들릴 때 출력이 계속 켜졌다 꺼졌다 한다. **켜는 기준과 끄는 기준을 다르게** 둔다.

```
밝기(%)
 40 ─────────────── 끄는 기준 (이 이상 밝아져야 꺼짐)
       ↕ 이 사이에서는 현재 상태 유지
 25 ─────────────── 켜는 기준 (이 이하로 어두워져야 켜짐)
```

| 기능 | 켜는(경고) 조건 | 끄는(해제) 조건 |
|---|---|---|
| 자동 조명 | 밝기 ≤ 25% | 밝기 ≥ 40% |
| 온습도 경고 | 온도 ≥ 30°C 또는 습도 ≥ 70% | 온도 ≤ 29°C 그리고 습도 ≤ 65% |

### 3. 짧게 누르기 / 길게 누르기
| 동작 | 판단 시점 | 기능 |
|---|---|---|
| 짧게 누름 | **뗄 때** | 페이지 전환 |
| 길게 누름 (1초) | **누르고 있다가 1초가 되는 순간** | 경보 켜기/끄기 |

누르는 순간에는 짧게 누를지 길게 누를지 알 수 없으므로, 짧게 누름은 뗄 때 판단한다.

---

## 회로

07 회로에 부저와 경보 LED를 추가했다.

| 부품 | 핀 | 비고 |
|---|---|---|
| DHT | 4 | |
| OLED | 21 (SDA), 22 (SCL) | I2C |
| 조도 | 34 | ADC1 |
| PIR | 27 | |
| 적외선 (슬라이드 스위치) | 26 | |
| 버튼 | 19 | 짧게: 페이지 / 길게: 경보 |
| LED | 16 | 자동 조명, MQTT 제어 |
| 릴레이 IN | 23 | MQTT 제어 |
| **부저** | **25** (+), GND (−) | 경보음 |
| **경보 LED (빨강)** | **17** → 220Ω → LED → GND | 경보 표시 |

> Wokwi 부저는 주파수 신호(`tone`)가 필요하고, 실물 **능동 부저**는 HIGH만 주면 스스로 소리를 낸다 → `BUZZER_ACTIVE`로 대응.

---

## 파일 구조

```
08-alarm/
├── 08-alarm.ino         ← 수정: 길게 누르기, 경보·자동화 작업
├── config.h             ← 수정: 부저·경보 LED 핀, 경보 시간
├── settings.h           ← 새 파일: 실행 중 바꿀 수 있는 설정값
├── secrets.example.h
├── state.h              ← 교체: 경보 상태, 경고 상태
├── debounce.h / .cpp
├── sensors.h / .cpp
├── actuators.h / .cpp   ← 교체: 부저, 경보 LED
├── alarm.h / .cpp       ← 새 파일: 경보 상태 머신
├── automation.h / .cpp  ← 새 파일: 자동 조명, 온습도 경고
├── net.h / .cpp         ← 교체: 새 명령, 상태 JSON 확장
└── screen.h / .cpp      ← 수정: 경보 화면, 표시 추가
```

| 파일 | 성격 |
|---|---|
| `config.h` | 컴파일 시 고정되는 값 (핀 번호, 시간) |
| `settings.h` | **실행 중 바뀔 수 있는 값** (MQTT로 변경) |

---

## 주요 코드

### config.h (추가분)
```cpp
// ===== 경보 =====
constexpr int  PIN_BUZZER    = 25;
constexpr int  PIN_ALARM_LED = 17;
constexpr bool BUZZER_ACTIVE = false;   // Wokwi = false(tone), 실물 능동 부저 = true
constexpr int  BUZZER_FREQ   = 2000;

constexpr unsigned long ARM_DELAY_MS   = 10000;   // 나갈 시간
constexpr unsigned long ALARM_SOUND_MS = 30000;   // 경보음 최대 지속
constexpr unsigned long LONG_PRESS_MS  = 1000;    // 길게 누르기 기준

constexpr unsigned long ALARM_INTERVAL      = 50;
constexpr unsigned long AUTOMATION_INTERVAL = 500;
```

### settings.h
```cpp
#pragma once

struct Settings {
  bool  autoLight   = true;
  int   lightOnPct  = 25;     // 이 값 이하면 LED 켜기
  int   lightOffPct = 40;     // 이 값 이상이면 LED 끄기
  float tempHigh    = 30.0;   // 온도 경고 기준 (°C)
  float humHigh     = 70.0;   // 습도 경고 기준 (%)
};

extern Settings settings;
```

### state.h (경보 관련)
```cpp
enum class AlarmState { DISARMED, ARMING, ARMED, TRIGGERED };

struct SensorState {
  ...
  bool  buzzerOn    = false;
  bool  alarmLedOn  = false;

  AlarmState    alarm      = AlarmState::DISARMED;
  unsigned long alarmSince = 0;      // 현재 경보 상태가 시작된 시각
  bool          climateWarn = false;
};
```
**`enum class`:** 정해진 값만 가질 수 있는 열거형. 숫자(0~3) 대신 `AlarmState::TRIGGERED`처럼 써서 읽기 쉽고 잘못된 값이 들어갈 수 없다.

### actuators.cpp (추가분)
```cpp
void setBuzzer(bool on) {
  if (on == state.buzzerOn) return;   // 상태가 같으면 무시 (50ms마다 불리므로)
  state.buzzerOn = on;

  if (BUZZER_ACTIVE) {
    digitalWrite(PIN_BUZZER, on ? HIGH : LOW);       // 능동 부저
  } else {
    if (on) tone(PIN_BUZZER, BUZZER_FREQ);          // 수동 부저 (Wokwi)
    else    noTone(PIN_BUZZER);
  }
}

void setAlarmLed(bool on) {
  if (on == state.alarmLedOn) return;
  state.alarmLedOn = on;
  digitalWrite(PIN_ALARM_LED, on ? HIGH : LOW);
}
```

### alarm.cpp — 상태 머신
```cpp
// 모든 상태 전환은 이 함수 하나를 거친다
static void enterState(AlarmState next) {
  state.alarm = next;
  state.alarmSince = millis();
  Serial.printf("Alarm -> %s\n", alarmStateName(next));

  if (next == AlarmState::DISARMED || next == AlarmState::ARMED) {
    setBuzzer(false);
    setAlarmLed(false);
  }

  char msg[32];
  snprintf(msg, sizeof(msg), "alarm:%s", alarmStateName(next));
  netPublishEvent(msg);
  netPublishState();
}

void alarmArm()    { if (state.alarm == AlarmState::DISARMED) enterState(AlarmState::ARMING); }
void alarmDisarm() { if (state.alarm != AlarmState::DISARMED) enterState(AlarmState::DISARMED); }
void alarmToggle() { if (state.alarm == AlarmState::DISARMED) alarmArm(); else alarmDisarm(); }

void alarmUpdate() {
  unsigned long elapsed = millis() - state.alarmSince;

  switch (state.alarm) {
    case AlarmState::DISARMED:
      break;

    case AlarmState::ARMING:
      setBuzzer(elapsed % 1000 < 100);     // 1초마다 0.1초 "삑"
      setAlarmLed(elapsed % 1000 < 500);
      if (elapsed >= ARM_DELAY_MS) enterState(AlarmState::ARMED);
      break;

    case AlarmState::ARMED:
      if (state.motion) enterState(AlarmState::TRIGGERED);
      break;

    case AlarmState::TRIGGERED:
      setAlarmLed(elapsed % 500 < 250);
      setBuzzer(elapsed < ALARM_SOUND_MS && elapsed % 400 < 200);
      break;
  }
}
```

**설계 포인트**
- **전환을 한 함수로 모음:** 시각 기록, 로그, MQTT 발행, 정리가 모든 전환에서 빠짐없이 실행된다.
- **`elapsed % 1000 < 100`:** 경과 시간의 나머지로 `delay()` 없이 깜빡임 패턴을 만든다.
- 상태마다 하는 일이 `switch` 한 곳에 모여 있어, 동작을 한눈에 파악하고 상태를 추가하기 쉽다.

### automation.cpp — 히스테리시스
```cpp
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

static void updateClimateWarning() {
  if (!state.dhtOk) return;

  bool warn  = state.climateWarn;
  bool over  = state.temperature >= settings.tempHigh || state.humidity >= settings.humHigh;
  bool clear = state.temperature <= settings.tempHigh - 1.0 &&
               state.humidity    <= settings.humHigh  - 5.0;

  if (!warn && over)  warn = true;
  if (warn && clear)  warn = false;

  if (warn != state.climateWarn) {     // 바뀔 때만 알림 (엣지 검출)
    state.climateWarn = warn;
    netPublishEvent(warn ? "climate:warn" : "climate:ok");
    netPublishState();
  }
}
```
이벤트는 **상태가 바뀔 때만** 발행해 알림 폭탄을 막는다.

### net.cpp — 명령 처리 (추가분)
```cpp
// "KEY=VALUE" 형식. 범위를 검증하고 잘못된 값은 거부
static bool applyConfig(const String& cmd) {
  int eq = cmd.indexOf('=');
  if (eq <= 0) return false;

  String key = cmd.substring(0, eq);
  float  val = cmd.substring(eq + 1).toFloat();

  if (key == "LIGHT_ON") {
    if (val < 0 || val >= settings.lightOffPct) return false;   // 끄는 기준보다 작아야 함
    settings.lightOnPct = (int)val;
  } else if (key == "LIGHT_OFF") {
    if (val > 100 || val <= settings.lightOnPct) return false;  // 켜는 기준보다 커야 함
    settings.lightOffPct = (int)val;
  } else if (key == "TEMP_HIGH") {
    if (val < -10 || val > 60) return false;
    settings.tempHigh = val;
  } else if (key == "HUM_HIGH") {
    if (val < 0 || val > 100) return false;
    settings.humHigh = val;
  } else {
    return false;
  }
  return true;
}
```
- LED를 MQTT로 **직접 조작하면 자동 조명이 해제**된다. 사람이 끈 LED를 자동 조명이 바로 다시 켜지 않게 하기 위해서.
- 상태 JSON에 `alarm`, `warn`, `autoLight`, `cfg`(설정값)를 추가하고 MQTT 버퍼를 768바이트로 늘렸다.

```json
{"temp":24.0,"hum":40.0,"light":72,"motion":false,"obstacle":false,"objects":3,
 "led":false,"relay":false,"alarm":"ARMED","warn":false,"autoLight":true,
 "cfg":{"lightOn":25,"lightOff":40,"tempHigh":30.0,"humHigh":70.0},"uptime":125}
```

### 08-alarm.ino — 짧게/길게 누르기
```cpp
unsigned long pressStart = 0;   // 누르기 시작한 시각
bool longFired = false;         // 이번 누름에서 길게 누르기가 실행됐나

void handleButton() {
  button.update();

  if (button.activated()) {
    pressStart = millis();
    longFired = false;
  }

  // 길게 누름: 누르고 있는 동안 1초가 되는 순간 한 번만
  if (button.isActive() && !longFired && millis() - pressStart >= LONG_PRESS_MS) {
    longFired = true;
    alarmToggle();
    redrawNow = true;
  }

  // 짧게 누름: 뗄 때 판단 (길게 누름이 실행됐으면 무시)
  if (button.deactivated() && !longFired) {
    currentPage = (currentPage + 1) % PAGE_COUNT;
    redrawNow = true;
  }
}
```

### 작업 스케줄
| 작업 | 주기 | 함수 |
|---|---|---|
| MQTT | 매 반복 | `netLoop()` |
| 버튼, PIR, 적외선 | 5ms | `sensorsReadInputs()`, `handleButton()` |
| **경보 패턴** | **50ms** | `alarmUpdate()` |
| 조도 | 200ms | `sensorsReadLight()` |
| 화면 | 250ms | `screenDraw()` |
| **자동화** | **500ms** | `automationUpdate()` |
| 온습도 | 2초 | `sensorsReadDht()` |

### 화면
| 상황 | 화면 |
|---|---|
| ARMING | `ARMING` + 남은 초 카운트다운 |
| TRIGGERED | `ALARM!` 0.3초마다 화면 반전 |
| ARMED | 일반 페이지 + 헤더에 `A` |
| 온습도 경고 | ROOM STATUS 온습도 값 반전 |
| SYSTEM 페이지 | Output 줄에 자동 조명 표시 `L:ON(A) R:--` |

`ALARM!` 위치: 크기 3 → 6글자 × 18px = 108px → x = (128 − 108) ÷ 2 = 10

---

## MQTT 명령

| 토픽 | 메시지 | 동작 |
|---|---|---|
| `dchat26/srm/cmd/alarm` | `ARM` / `DISARM` | 경보 켜기 / 끄기 |
| `dchat26/srm/cmd/autolight` | `ON` / `OFF` / `TOGGLE` | 자동 조명 켜기 / 끄기 |
| `dchat26/srm/cmd/config` | `LIGHT_ON=20` | 켜는 밝기 기준 |
| | `LIGHT_OFF=45` | 끄는 밝기 기준 |
| | `TEMP_HIGH=28` | 온도 경고 기준 |
| | `HUM_HIGH=60` | 습도 경고 기준 |
| `dchat26/srm/cmd/led` | `ON` / `OFF` / `TOGGLE` | 수동 조작 (자동 조명 해제) |
| `dchat26/srm/cmd/relay` | `ON` / `OFF` / `TOGGLE` | 릴레이 |

### 이벤트
| 이벤트 | 의미 |
|---|---|
| `alarm:ARMING` / `alarm:ARMED` / `alarm:TRIGGERED` / `alarm:DISARMED` | 경보 상태 전환 |
| `light:auto_on` / `light:auto_off` | 자동 조명 동작 |
| `climate:warn` / `climate:ok` | 온습도 경고 발생 / 해제 |
| `motion:start` / `motion:end`, `object:N` | 07과 동일 |

---

## 실험

### 경보
- [x] 버튼 짧게 → 페이지 전환, 1초 길게 → `ARMING` 카운트다운과 "삑" 소리
- [x] 10초 뒤 감시 시작, 헤더에 `A` 표시
- [x] PIR 감지 → `ALARM!` 화면 반전, 부저, 빨간 LED, MQTT `alarm:TRIGGERED`
- [x] 버튼 길게 / MQTT `DISARM`으로 해제
- [x] 카운트다운 중 길게 눌러 취소
- [x] `ALARM_SOUND_MS`를 5초로 줄여, 소리는 멈추고 LED는 계속 깜빡이며 경보 상태가 유지됨을 확인

### 자동 조명 (히스테리시스)
- [x] 25% 이하로 어두워지면 켜짐
- [x] 25~40% 사이에서는 켜진 상태 유지
- [x] 40% 이상에서 꺼짐
- [x] `LIGHT_OFF=26`으로 기준 차이를 1%로 줄여 비교

> Wokwi 조도 센서는 슬라이더 값이 흔들리지 않아 히스테리시스 효과가 작게 보일 수 있다. 값이 흔들리는 실물 센서에서 다시 확인이 필요하다.

### 온습도 경고
- [x] 31°C → 경고, OLED 온습도 반전, `climate:warn`
- [x] 29.5°C → 경고 유지 (히스테리시스)
- [x] 28.9°C 이하 → 해제, `climate:ok`

### 원격 설정
- [x] `TEMP_HIGH=25`로 경고 기준 변경
- [x] `LIGHT_ON=90`(끄는 기준보다 큼) → `Invalid config`로 거부
- [x] LED 직접 조작 시 자동 조명 해제, `cmd/autolight ON`으로 복구

---

## 알려진 한계와 향후 개선

### 1. 재부팅 시 설정 초기화
MQTT로 바꾼 설정은 **RAM**에만 있어 재부팅하면 `settings.h` 기본값으로 돌아간다.

**개선 방법:** ESP32 플래시의 **NVS(Non-Volatile Storage)**에 `Preferences` 라이브러리로 저장
```
부팅 → 플래시에서 설정 읽기 (없으면 기본값)
MQTT로 설정 변경 → RAM 변경 + 플래시에 저장
재부팅 → 저장된 값으로 시작
```
- 플래시는 쓰기 횟수에 한계가 있으므로 센서 값처럼 계속 바뀌는 데이터가 아니라 **설정이 바뀔 때만** 저장해야 한다.
- 경보 상태를 저장할지(정전 복구 후 다시 감시할지)는 별도 설계 결정이 필요하다. 현재는 재부팅 시 DISARMED로 시작한다.

### 2. 실물에서의 자기 간섭
LED가 조도 센서 가까이 있으면 LED가 켜짐 → 밝아짐 → 꺼짐 → 어두워짐 → 다시 켜짐을 반복할 수 있다. 히스테리시스 폭과 부품 배치를 실물에서 확인해야 한다.

### 3. 실물에서 남은 확인
- [ ] 실물 조도 센서 노이즈에서 히스테리시스 효과 장시간 확인
- [ ] LED와 조도 센서 배치에 따른 자기 간섭 확인 (케이스 설계 시)

---

## 실물 이식

전체 배선과 실물 설정은 [실물 이식 문서](../../docs/hardware.md)에 정리했다.

### 실물용 설정 변경
| 파일 | 변경 | 이유 |
|---|---|---|
| `config.h` | `DHT_TYPE DHT11` | 키트 센서 |
| `config.h` | `RELAY_ACTIVE_LOW = true` | 키트 2채널 릴레이는 IN이 LOW일 때 켜짐 (부품 테스트로 확인) |
| `config.h` | `BUZZER_ACTIVE = true` | 키트 능동 부저는 HIGH만 주면 울림 |
| `config.h` | `BUZZER_MUTE` 추가 (개발 중 `true`) | 테스트 중 경보음 끄기. 경보 LED는 그대로 동작 |
| `secrets.h` | 집 Wi-Fi, `WIFI_CHANNEL 0` | 2.4GHz Wi-Fi 사용 |
| `screen.cpp` | 줄 위치·열 위치 변경, 경보 화면 재설계 | 두 가지 색 OLED 대응 (아래) |

```cpp
// actuators.cpp: 음소거
void setBuzzer(bool on) {
  if (BUZZER_MUTE) on = false;
  if (on == state.buzzerOn) return;
  ...
```

`actuatorsBegin()`은 핀을 출력으로 바꾸기 전에 "꺼짐" 신호를 먼저 쓴다. Active Low 릴레이에서는 꺼짐이 HIGH라, 이 처리가 없으면 부팅 순간 릴레이가 한 번 켜질 수 있다.

### 두 가지 색 OLED 대응 화면
실물 OLED는 위 16줄이 노란색, 아래가 파란색으로 **픽셀 색이 고정**되어 있다.

| 화면 | Wokwi(단색) 배치 | 실물 배치 |
|---|---|---|
| ROOM STATUS 줄 | y 14, 26, 38, 50 / 값 x=48 | **y 16, 28, 40, 52 / 값 x=54** |
| SYSTEM 줄 | y 14, 24, 34, 44, 54 | **y 16, 25, 34, 43, 52 / 값 x=42** |
| ARMING | 제목 y=4 | **제목 y=0** (노란 영역에 딱 맞음) |
| ALARM | `fillScreen()`으로 전체 반전 | **파란 영역만 반전** |

```cpp
// 열 위치를 바꿀 수 있게 인자 추가
static void drawRow(int y, const char* label, int col = COL_VALUE) { ... }

// 경보 화면: 전체 반전 시 노랑·파랑이 함께 보이므로 파란 영역만 반전
static void drawAlarmScreen() {
  bool invert = (millis() / 300) % 2;
  uint16_t fg = SSD1306_WHITE;
  if (invert) {
    oled.fillRect(0, 16, SCREEN_W, SCREEN_H - 16, SSD1306_WHITE);
    fg = SSD1306_BLACK;
  }
  oled.setTextColor(fg);
  oled.setTextSize(3);
  oled.setCursor(10, 28);   // 108px 폭, 파란 영역 가운데
  oled.print("ALARM!");
}
```
픽셀 색은 하드웨어로 정해져 있어 코드로 바꿀 수 없으므로, `fillScreen()` 대신 `fillRect()`로 **채울 영역을 직접 지정**했다.

### 실물 테스트 결과
- [x] 경보: 버튼 길게 → ARMING → 감시 → PIR 감지 시 경보
- [x] 자동 조명: 조도 센서를 덮으면 LED 켜짐
- [x] 집 Wi-Fi + MQTT 즉시 연결
- [x] **폰 브라우저(Wi-Fi / LTE 모두)에서 LED·릴레이·경보 원격 제어**

LTE에서도 제어된다는 것은 ESP32와 폰이 같은 네트워크에 있을 필요 없이 **인터넷의 브로커를 통해** 연결된다는 뜻이다. 07에서 웹서버 대신 MQTT를 선택한 이유를 실물로 확인했다.

### Wokwi vs 실물 측정값
| 항목 | Wokwi | 실물 |
|---|---|---|
| MQTT 연결 시간 | 1,115ms | **987ms** |
| 남은 메모리 (Heap) | 218 KB | **217 KB** (장시간 유지) |
| 빌드 시간 | 매번 약 1분 30초 (서버 빌드) | 첫 빌드 **1분 5초** / 두 번째 **43초** (캐시) |

- MQTT 연결 시간이 실물에서도 1초 가까이 걸리는 이유는 ESP32가 아니라 **네트워크 거리** 때문이다. DNS 조회, TCP 연결, MQTT 연결로 여러 번 주고받는데 공개 브로커가 해외에 있다. `mqtt.connect()`가 블로킹이므로 실물에서도 연결 시 약 1초 멈추며, 지수 백오프가 여전히 의미가 있다.
- 국내 서버나 집 안의 로컬 브로커(예: Mosquitto)를 쓰면 연결 시간을 크게 줄일 수 있다.

---

## 배운 점
- 상태 머신으로 "현재 상태 + 입력 → 다음 상태"를 명확히 정의하면 복잡한 동작도 예측 가능하게 만들 수 있다.
- 상태 전환을 한 함수로 모으면 전환 시 해야 할 일을 빠뜨리지 않는다.
- 히스테리시스로 기준값 근처에서 출력이 반복해서 바뀌는 문제를 막는다.
- 짧게/길게 누르기는 판단 시점이 다르다. 짧게 누름은 떼야만 알 수 있다.
- 외부에서 들어오는 설정값은 범위와 상호 관계(켜는 기준 < 끄는 기준)를 검증해야 한다.
- 자동화와 수동 조작이 충돌하지 않도록 우선순위를 정해야 한다 (수동 조작 시 자동 해제).
- 실행 중 바뀌는 설정과 고정 설정을 분리하고, 유지가 필요한 값은 비휘발성 메모리에 저장해야 한다.
- Active Low 릴레이처럼 부품마다 동작이 다를 수 있으므로, 설정값으로 분리해 두면 코드 수정 없이 대응할 수 있다.
- 하드웨어 제약(두 가지 색 OLED)은 코드로 바꿀 수 없으므로, 제약에 맞춰 UI를 설계해야 한다.
