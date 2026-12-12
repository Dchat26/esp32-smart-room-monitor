# ESP32 Smart Room Monitor

ESP32로 실내 온습도·조도·움직임·물체를 측정해 OLED에 표시하고, **MQTT로 어디서든(폰 LTE 포함) 모니터링·원격 제어**하며, 경보 모드와 자동 조명으로 **스스로 판단해 동작**하는 IoT 프로젝트.

Wokwi 시뮬레이터로 8단계에 걸쳐 설계·검증한 뒤 실물 보드로 이식했고, 그 과정에서 겪은 문제 14건을 측정과 실험으로 해결해 기록했다.

<!-- 대표 사진 또는 데모 GIF -->
<p align="center">
  <img src="docs/images/demo.gif" width="700" alt="데모">
</p>

<p align="center">
  <a href="https://youtu.be/2pQHEQFBwgA">▶ 전체 데모 영상 보기 (1:19)</a>
</p>

## 주요 기능

| 기능 | 설명 |
|---|---|
| **실내 모니터링** | 온도·습도·체감온도, 조도, 움직임(PIR), 물체 통과 횟수를 OLED 3페이지로 표시 |
| **원격 모니터링·제어** | MQTT로 상태를 발행하고, 브라우저(폰 포함)에서 LED·릴레이·경보를 제어. Wi-Fi가 아닌 **LTE에서도 동작** |
| **경보 모드** | 버튼 길게 누르기 또는 MQTT로 켜기 → 10초 뒤 감시 → 움직임 감지 시 부저·경보 LED·MQTT 알림 |
| **자동 조명** | 어두우면 LED 켜기, 밝으면 끄기 (히스테리시스로 깜빡임 방지) |
| **온습도 경고** | 기준값 초과 시 화면 강조와 MQTT 알림 |
| **원격 설정** | 조명·경고 기준값을 MQTT로 변경 (범위 검증) |

---

## 시스템 구조

```mermaid
flowchart LR
  subgraph ESP32["ESP32 (Smart Room Monitor)"]
    S[센서 읽기<br/>DHT11 · 조도 · PIR · 적외선]
    A[자동화<br/>경보 상태 머신 · 자동 조명 · 경고]
    O[OLED 화면]
    N[Wi-Fi · MQTT]
    S --> A --> O
    A --> N
  end
  N <-- "state · event · status" --> B[(MQTT 브로커<br/>broker.hivemq.com)]
  B <-- "cmd/led · relay · alarm · config" --> P[브라우저 / 폰<br/>Wi-Fi · LTE]
  A --> X[LED · 릴레이 · 부저]
```

| 토픽 | 방향 | 내용 |
|---|---|---|
| `dchat26/srm/state` | ESP32 → | 센서·출력·경보·설정 상태 JSON (retained) |
| `dchat26/srm/event` | ESP32 → | `motion:start`, `alarm:TRIGGERED`, `climate:warn` 등 |
| `dchat26/srm/status` | ESP32 → | `online` / `offline` (LWT) |
| `dchat26/srm/cmd/*` | → ESP32 | `led`, `relay`, `alarm`, `autolight`, `config` |

---

## 하드웨어

| 부품 | 핀 | 비고 |
|---|---|---|
| ESP32 DevKit V1 (30핀) | - | |
| DHT11 온습도 | GPIO4 | |
| OLED 0.96" SSD1306 (I2C, 두 가지 색) | GPIO21 / 22 | 핀 헤더 직접 납땜 |
| 조도 센서 모듈 | GPIO34 (ADC1) | Wi-Fi와 함께 쓰려고 ADC1 사용 |
| PIR HC-SR501 | GPIO27 | 5V 전원 |
| 적외선 장애물 센서 | GPIO26 | |
| 버튼 | GPIO19 | 짧게: 페이지 / 길게: 경보 |
| LED / 경보 LED | GPIO16 / 17 | |
| 능동 부저 | GPIO25 | |
| 릴레이 모듈 (Active Low) | GPIO23 | 5V 전원 |

브레드보드 2개 배치, 3.3V/5V 전원 설계, 부품별 설정은 → [실물 이식 문서](docs/hardware.md)

---

## 기술 스택

| 분야 | 사용 |
|---|---|
| 언어 | C++ (Arduino framework) |
| 통신 | I2C (OLED), Wi-Fi, MQTT (PubSubClient), JSON |
| 설계 | 모듈 분리, 상태 머신, 협력적 스케줄링(`millis()`), 디바운싱 클래스, 지수 백오프 |
| 도구 | Wokwi 시뮬레이터, Arduino IDE, Git, 멀티미터, 납땜 |

---

## 개발 과정

Wokwi에서 기능을 하나씩 쌓아 올린 뒤 실물로 옮겼다. 각 단계 README에 코드 설명, 실험, 배운 점을 정리했다.

| 단계 | 내용 | 핵심 개념 |
|---|---|---|
| [01 Blink](steps/01-blink) | LED 깜빡이기 | GPIO 출력, 옴의 법칙, 전류 제한 저항 |
| [02 Button](steps/02-button) | 버튼 입력과 토글 | 풀업, 엣지 검출, **디바운싱** |
| [03 Analog RGB](steps/03-analog-rgb) | 가변저항으로 RGB LED 제어 | ADC, PWM, ADC1/ADC2와 Wi-Fi |
| [04 DHT OLED](steps/04-dht-oled) | 온습도 + OLED 표시 | I2C, 화면 버퍼, 좌표 설계 |
| [05 Sensors](steps/05-sensors) | 조도·PIR·적외선 + 상태 화면 | 작업별 주기, 장애 격리 |
| [06 Structure](steps/06-structure) | 기능별 파일 분리 | 모듈화, 캡슐화, 디바운싱 클래스 |
| [07 MQTT](steps/07-mqtt) | Wi-Fi + MQTT 원격 제어 | publish/subscribe, retained, LWT, **지수 백오프** |
| [08 Alarm](steps/08-alarm) | 경보 모드 + 자동화 | **상태 머신**, 히스테리시스, 입력 검증 |
| [실물 이식](docs/hardware.md) | 실물 보드와 키트 부품으로 이식 | 전원 설계, 멀티미터 측정 |

---

## 트러블슈팅 하이라이트

전체 14건 → [트러블슈팅 기록](docs/troubleshooting.md)

**1. MQTT 연결 실패 시 메인 루프가 3초씩 멈춤** ([6번](docs/troubleshooting.md#6-mqtt-연결-실패-시-메인-루프가-3초씩-멈춤))
브로커 장애를 일부러 만들어 `mqtt.connect()` 시간을 측정(약 3,000ms)하고, 장애 시 시간의 약 60%를 멈춰 있다는 것을 확인했다. **지수 백오프**(5초 → 최대 60초)와 측정 기준 수정으로 멈춤 비율을 약 5%까지 줄였다.

**2. 버튼·센서 바운싱** ([3번](docs/troubleshooting.md#3-한-번-눌렀는데-여러-번-인식됨-바운싱), [4번](docs/troubleshooting.md#4-읽기-간격을-줄이자-물체-감지가-2번-카운트됨-바운싱))
실물 버튼을 20번 눌러 **오인식 20%**(24번 인식)를 측정했고, 안정 시간 디바운싱 클래스로 **0%**를 만들었다. 읽기 주기와 디바운싱 효과가 섞이는 것을 발견해 **변수 하나만 바꾸는 실험**으로 원인을 분리했다.

**3. 실패 메시지가 없는데 OLED가 안 나옴** ([10번](docs/troubleshooting.md#10-oled-초기화-실패-메시지가-없는데-화면이-안-나옴))
라이브러리의 `begin()`이 장치 응답을 확인하지 않는다는 점을 찾아내고, **I2C 스캐너**로 배선이 정상임을 확인한 뒤 접촉 불량으로 범위를 좁혀 **핀 헤더 납땜**으로 해결했다.

**4. PIR 출력이 2~3V로 애매함** ([12번](docs/troubleshooting.md#12-pir-출력이-2-3v로-애매하고-감지가-안-됨))
멀티미터로 출력과 전원을 측정해 5V가 필요한 센서에 3.3V가 공급되고 있음을 찾아냈다.

---

## Wokwi vs 실물

| 항목 | Wokwi | 실물 |
|---|---|---|
| 버튼 오인식 (디바운싱 없음 / 있음) | 크게 증가 / 0% | **20% / 0%** |
| MQTT 연결 시간 | 1,115ms | **987ms** |
| 남은 메모리 (Wi-Fi + MQTT) | 218 KB | **217 KB** (장시간 유지) |
| 빌드 시간 | 매번 약 1분 30초 | 첫 빌드 1분 5초 / 이후 43초 |
| OLED | 단색 | 두 가지 색 → 화면 배치 재설계 |
| 원격 제어 | PC 브라우저 | **폰 Wi-Fi / LTE** |

---

## 실행 방법

1. Arduino IDE에 **esp32 by Espressif Systems** 보드 패키지 설치
2. 라이브러리 설치: `DHT sensor library`, `Adafruit Unified Sensor`, `Adafruit SSD1306`, `Adafruit GFX Library`, `PubSubClient`
3. `steps/08-alarm/secrets.example.h`를 `secrets.h`로 복사하고 Wi-Fi 정보 입력 (2.4GHz, `WIFI_CHANNEL 0`)
4. `steps/08-alarm/08-alarm.ino` 열기 → 보드 **ESP32 Dev Module** → 업로드
5. [HiveMQ 브라우저 클라이언트](https://www.hivemq.com/demos/websocket-client/)에서 `dchat26/srm/#` 구독, `dchat26/srm/cmd/led`에 `ON` 발행

시뮬레이션은 각 단계 README의 Wokwi 링크에서 바로 실행할 수 있다.

---

## 보안

학습용으로 **공개 브로커(`broker.hivemq.com`)**를 쓴다. 편하게 어디서든 접속할 수 있는 대신 다음 한계가 있다.

| 한계 | 위험 | 개선 방향 |
|---|---|---|
| 인증 없음 | 토픽 이름만 알면 누구나 상태를 보고 명령(`cmd/*`)을 보낼 수 있다 | 개인 브로커(Mosquitto) + 사용자 인증 |
| 암호화 없음 (1883 포트) | 통신 내용이 그대로 보인다 | TLS (8883 포트) |
| 명령 출처 확인 없음 | 경보 해제(`DISARM`)도 누구나 가능 | 인증 + 기기별 접근 제어 |

- Wi-Fi 비밀번호는 `secrets.h`로 분리하고 `.gitignore`로 제외했다. 저장소에는 견본(`secrets.example.h`)만 있다.
- 개인정보나 비밀번호는 발행하지 않는다.

---

## 향후 계획

- [ ] 개인 MQTT 브로커 + 인증·TLS
- [ ] 설정값 플래시(NVS) 저장: 재부팅 후에도 원격 설정 유지
- [ ] OTA 업데이트: 케이스 조립 후 Wi-Fi로 펌웨어 업데이트
- [ ] 네트워크 처리를 FreeRTOS 태스크로 분리: 연결 중에도 메인 루프가 멈추지 않게
- [ ] Node.js 웹 대시보드: MQTT 데이터를 받아 그래프로 표시
- [ ] ESP32 확장 보드 + 3D 프린팅 케이스
