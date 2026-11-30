# ESP32 Smart Room Monitor

ESP32로 실내 온습도·조도·움직임을 측정하고, 웹으로 확인·제어하는 IoT 프로젝트

## 목표 기능
- [ ] 온습도·조도 측정 및 OLED 표시
- [ ] Wi-Fi 웹 대시보드
- [ ] 릴레이·LED 원격 제어
- [ ] 움직임 감지 경보

## 진행 기록
| 단계 | 내용 | 시뮬레이션 |
|---|---|---|
| 01 | LED 깜빡이기 | [Wokwi](https://wokwi.com/projects/481509599739070465) |
| 02 | 버튼 입력 · 토글 · 디바운싱 | [Wokwi](https://wokwi.com/projects/481571444371519489) |
| 03 | 가변저항 · PWM · RGB 색 섞기 | [Wokwi](https://wokwi.com/projects/481575221641350145) |
| 04 | DHT 온습도 · I2C OLED 표시 | [Wokwi](https://wokwi.com/projects/481656350103809025) |
| 05 | 조도 · PIR · 적외선 + 상태 화면 | [Wokwi](https://wokwi.com/projects/481658259645402113) |
| 06 | 모듈 분리 · 디바운싱 클래스 · 페이지 전환 | [Wokwi](https://wokwi.com/projects/481660846077374465) |
| 07 | Wi-Fi · MQTT 원격 모니터링·제어 · 지수 백오프 | [Wokwi](https://wokwi.com/projects/481665977609574401) |
| 08 | 경보 상태 머신 · 자동 조명 · 원격 설정 | [Wokwi](https://wokwi.com/projects/482091230580642817) |

## 개발 환경
- 보드: ESP32 DevKit (ESP-WROOM-32)
- 언어: C++ (Arduino framework)
- 시뮬레이터: Wokwi

## 문서
- [트러블슈팅 기록](docs/troubleshooting.md)
