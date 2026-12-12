# 08. 경보 모드 + 자동화 (Alarm)

07단계의 원격 모니터링에 **스스로 판단하는 기능**을 더했다.
버튼이나 MQTT로 경보를 켜면 10초 뒤부터 움직임을 감시하고, 감지되면 부저·경보 LED·MQTT 알림으로 알린다.
어두우면 조명을 켜고, 온습도가 기준을 넘으면 경고하며, 그 기준값을 MQTT로 바꿀 수 있다.

- **시뮬레이션:** [Wokwi에서 실행하기](https://wokwi.com/projects/482091230580642817)
- **언어:** C++ (Arduino framework)
- **라이브러리:** PubSubClient, DHT sensor library (Adafruit), Adafruit Unified Sensor, Adafruit SSD1306, Adafruit GFX Library
- **브로커:** HiveMQ 공개 브로커 (`broker.hivemq.com:1883`)

> ⚠️ 공개 브로커는 누구나 접근할 수 있다. 경보 명령(`cmd/alarm`)도 누구나 보낼 수 있으므로 실제 보안 장치로 쓰면 안 된다. → [보안](#보안-한계)

---

## 기능

| 기능 | 동작 |
|---|---|
| **경보 모드** | 켜기 → 10초 준비(카운트다운, 1초마다 "삑") → 감시 → 움직임 감지 시 경보 (부저 30초, 경보 LED 깜빡임, `alarm:TRIGGERED` 발행) |
| **자동 조명** | 밝기 25% 이하면 LED 켜기, 40% 이상이면 끄기. 사이 구간에서는 그대로 유지 |
| **온습도 경고** | 30°C 또는 습도 70% 이상이면 화면 강조 + `climate:warn` 발행. 29°C·65% 이하로 내려가야 해제 |
| **원격 설정** | 조명·경고 기준값을 MQTT로 변경. 범위를 벗어나거나 켜기/끄기 기준이 뒤집히는 값은 거부 |
| **버튼 두 가지 동작** | 짧게: 화면 페이지 전환 / 1초 길게: 경보 켜기·끄기 |

| 조작 | 방법 |
|---|---|
| 경보 켜기·끄기 | 버튼 1초 길게, 또는 `cmd/alarm`에 `ARM` / `DISARM` |
| 자동 조명 켜기·끄기 | `cmd/autolight`에 `ON` / `OFF` (LED를 직접 조작하면 자동 조명은 꺼진다) |
| 기준값 바꾸기 | `cmd/config`에 `LIGHT_ON=20`, `LIGHT_OFF=45`, `TEMP_HIGH=28`, `HUM_HIGH=60` |

---

## 핵심 개념

### 1. 경보 상태 머신
경보는 네 가지 상태 중 **항상 하나**에만 있고, 정해진 조건에서만 다른 상태로 넘어간다.

```mermaid
stateDiagram-v2
  [*] --> DISARMED
  DISARMED --> ARMING: 길게 누르기 / ARM
  ARMING --> ARMED: 10초 경과
  ARMED --> TRIGGERED: 움직임 감지
  ARMING --> DISARMED: 길게 누르기 / DISARM
  ARMED --> DISARMED: 길게 누르기 / DISARM
  TRIGGERED --> DISARMED: 길게 누르기 / DISARM
```

| 상태 | 부저 | 경보 LED | 화면 |
|---|---|---|---|
| DISARMED | 끔 | 끔 | 일반 페이지 |
| ARMING | 1초마다 0.1초 | 1초마다 깜빡 | `ARMING` + 남은 초 |
| ARMED | 끔 | 끔 | 일반 페이지 + 오른쪽 위 `A` |
| TRIGGERED | 30초 동안 "삐-삐-" | 빠르게 깜빡 | `ALARM!` 반전 깜빡임 |

`bool armed`, `bool triggered` 같은 플래그 여러 개로 만들면 "준비 중이면서 경보 중" 같은 **불가능한 조합**이 생길 수 있다. `enum class AlarmState` 하나로 두면 그런 상태가 아예 없다.

**모든 전환은 `enterState()` 한 곳을 거친다.**
```cpp
static void enterState(AlarmState next) {
  state.alarm = next;
  state.alarmSince = millis();          // 상태가 바뀐 시각 → 카운트다운·패턴의 기준
  if (next == AlarmState::DISARMED || next == AlarmState::ARMED) {
    setBuzzer(false);                   // 소리·LED 정리를 한 곳에서
    setAlarmLed(false);
  }
  netPublishEvent(...);                 // alarm:ARMING, alarm:TRIGGERED ...
  netPublishState();
}
```
상태가 바뀔 때 해야 하는 일(시각 기록, 출력 정리, MQTT 알림)을 빠뜨릴 수 없다.

**부저·LED 패턴은 `delay()` 없이** "상태가 된 지 얼마나 지났나"로 계산한다.
```cpp
unsigned long elapsed = millis() - state.alarmSince;
setBuzzer(elapsed % 1000 < 100);   // 1초 주기 중 처음 0.1초만 켜짐
```
경보가 울리는 동안에도 센서 읽기, 화면, MQTT가 계속 돈다 (협력적 스케줄링).

### 2. 길게 누르기와 짧게 누르기
버튼 하나로 두 가지 일을 하려면 **누른 순간에는 아직 알 수 없다.**

| 시점 | 판단 |
|---|---|
| 누르기 시작 | 시각만 기록 |
| 누르고 있는 중 1초가 되는 순간 | **길게 누르기** 실행 (한 번만), `longFired = true` |
| 뗄 때 | `longFired`가 아니면 **짧게 누르기** (페이지 전환) |

길게 누를 때 손을 떼기 전에 바로 반응해서, 1초가 지났다는 것을 사용자가 알 수 있다. 06단계의 디바운싱 클래스(`activated()`, `isActive()`, `deactivated()`)를 그대로 썼다.

### 3. 히스테리시스
기준값 하나로 켜고 끄면 **값이 기준 근처에서 흔들릴 때 계속 켜졌다 꺼진다.** 조도는 손 그림자나 형광등 깜빡임으로 몇 %씩 흔들린다.

```
밝기   0% ─────── 25% ═════════ 40% ─────── 100%
        LED 켜기  │  현재 상태 유지  │  LED 끄기
```
켜는 기준과 끄는 기준 사이에 **유지 구간**을 두면, 값이 그 안에서 흔들려도 상태가 바뀌지 않는다. 온습도 경고도 같은 방식(온도 1°C, 습도 5% 여유)이며, **상태가 바뀔 때만** 이벤트를 발행해서 알림이 반복되지 않는다.

### 4. 원격 설정과 입력 검증
`cmd/config`에 `KEY=VALUE` 형식으로 보낸다. 잘못된 값이 들어오면 **적용하지 않고 무시**한다.

| 키 | 허용 범위 | 이유 |
|---|---|---|
| `LIGHT_ON` | 0 이상, `LIGHT_OFF`보다 작게 | 켜는 기준 ≥ 끄는 기준이면 켜자마자 꺼지는 진동 |
| `LIGHT_OFF` | 100 이하, `LIGHT_ON`보다 크게 | 위와 같음 |
| `TEMP_HIGH` | -10 ~ 60 | DHT11 측정 범위 근처 |
| `HUM_HIGH` | 0 ~ 100 | 습도 % |

외부에서 들어오는 값은 **믿지 않는다**가 원칙이다. 특히 공개 브로커는 누구나 발행할 수 있다.

> **알려진 한계:** 값은 `String::toFloat()`으로 읽는데, 숫자가 아닌 값(`TEMP_HIGH=abc`)은 0이 되어 범위 안이면 그대로 적용된다. 숫자 형식까지 확인하는 것은 개선 과제다.

### 5. 바뀐 상태 JSON
경보 상태, 경고 여부, 자동 조명, 현재 설정값을 추가했다. JSON이 커져서 버퍼도 늘렸다 (MQTT 버퍼 512 → 768바이트, 문자열 300 → 600바이트).
```json
{"temp":24.0,"hum":40.0,"light":72,"motion":false,"obstacle":false,"objects":3,
 "led":false,"relay":false,"alarm":"ARMED","warn":false,"autoLight":true,
 "cfg":{"lightOn":25,"lightOff":40,"tempHigh":30.0,"humHigh":70.0},"uptime":125}
```

---

## 회로

07 회로에 부저와 경보 LED를 추가했다.

| 부품 | 핀 | 비고 |
|---|---|---|
| **부저** | **25** | Wokwi: 수동 부저(`tone()`), 실물: 능동 부저(HIGH만 주면 소리) → `BUZZER_ACTIVE` |
| **경보 LED** | **17** → 220Ω → LED → GND | |
| 나머지 | 07과 동일 | DHT 4, OLED 21/22, 조도 34, PIR 27, 적외선 26, 버튼 19, LED 16, 릴레이 23 |

---

## 파일 구조

```
08-alarm/
├── 08-alarm.ino         ← 수정: 길게/짧게 누르기, 경보·자동화 작업 주기 추가
├── config.h             ← 수정: 부저·경보 LED 핀, 경보 시간, 작업 주기
├── settings.h           ← 새 파일: MQTT로 바꿀 수 있는 설정값
├── state.h              ← 수정: AlarmState, 부저·경보 LED, 경고 상태
├── alarm.h / .cpp       ← 새 파일: 경보 상태 머신
├── automation.h / .cpp  ← 새 파일: 자동 조명, 온습도 경고 (히스테리시스)
├── actuators.h / .cpp   ← 수정: setBuzzer(), setAlarmLed()
├── net.h / .cpp         ← 수정: cmd/alarm·autolight·config, JSON 확장
├── screen.h / .cpp      ← 수정: ARMING·ALARM 화면, 경고 강조, A 표시
├── sensors.h / .cpp     ← 07과 동일
├── debounce.h / .cpp    ← 07과 동일
└── secrets.example.h    ← secrets.h로 복사해서 Wi-Fi 정보 입력
```

**설계 원칙:** 판단(`alarm`, `automation`)과 출력(`actuators`), 통신(`net`)을 나눴다. 경보 모듈은 "부저를 켠다"만 요청하고, 그게 능동 부저인지 `tone()`인지는 `actuators`가 안다. 그래서 Wokwi → 실물 이식 때 `BUZZER_ACTIVE` 한 줄만 바꿨다.

---

## 동작 확인

HiveMQ 브라우저 클라이언트에서 `dchat26/srm/#`를 구독하고 확인한다.

| 확인 | 방법 | 기대 결과 |
|---|---|---|
| 경보 흐름 | 버튼 1초 → 10초 기다림 → PIR 앞에서 움직임 | `alarm:ARMING` → `alarm:ARMED` → `alarm:TRIGGERED`, 부저 30초 |
| 원격 경보 | `cmd/alarm`에 `ARM`, `DISARM` | 버튼과 같은 흐름 |
| 짧게/길게 구분 | 짧게 여러 번, 길게 한 번 | 짧게는 페이지만, 길게는 경보만 바뀜 |
| 자동 조명 | 조도 센서를 손으로 가리기 / 떼기 | `light:auto_on` / `light:auto_off`, 사이 구간에서는 그대로 |
| 온습도 경고 | `cmd/config`에 `HUM_HIGH=40` 등 현재값보다 낮게 → 입김 | 화면 반전 강조, `climate:warn` 한 번만 |
| 입력 검증 | `LIGHT_ON=50` (끄는 기준 40보다 큼), `HUM_HIGH=150` | `Invalid config`, 설정 변화 없음 |

실물 보드에서 경보, 자동 조명, MQTT 원격 제어를 확인했다 → [실물 이식 문서](../../docs/hardware.md)

이 단계에서 만난 문제:
- [#7 같은 변수를 두 번 선언 (redefinition)](../../docs/troubleshooting.md#7-같은-변수를-두-번-선언-redefinition)
- [#14 두 가지 색 OLED에서 경보 화면 반전](../../docs/troubleshooting.md#14-실물-oled에서-글자가-깨져-보임-두-가지-색-경계): 전체 반전 대신 파란 영역만 반전

---

## 보안 한계

| 한계 | 위험 | 개선 방향 |
|---|---|---|
| 공개 브로커, 인증 없음 | 토픽 이름만 알면 누구나 `DISARM`을 보낼 수 있다 | 개인 브로커(Mosquitto) + 사용자 인증 |
| 암호화 없음 (1883 포트) | 통신 내용이 그대로 보인다 | TLS (8883 포트) |
| 설정값이 RAM에만 있음 | 재부팅하면 기본값으로 돌아간다 | NVS(플래시)에 저장 |

학습용 프로젝트라 공개 브로커를 썼고, **개인정보나 비밀번호는 발행하지 않는다.**

---

## 배운 점
- 상태가 여러 개인 기능은 **상태 머신**으로 만들면 불가능한 조합이 사라지고, 전환 시 할 일을 한 곳에서 처리할 수 있다.
- `delay()` 없이 "상태가 된 지 지난 시간"으로 패턴을 만들면, 경보가 울리는 중에도 다른 작업이 멈추지 않는다.
- 하나의 기준값은 센서 값이 흔들릴 때 출력도 흔들린다. **히스테리시스**로 유지 구간을 두고, 바뀔 때만 알린다.
- 외부 입력(MQTT)은 범위와 관계(켜기 < 끄기)를 검증하고, 잘못되면 적용하지 않는다.
- 판단·출력·통신을 나눠 두면 하드웨어가 바뀌어도(수동 → 능동 부저) 한 곳만 고치면 된다.
- 공개 브로커는 편하지만 인증·암호화가 없어서, 실제 보안 기능에는 쓸 수 없다.
