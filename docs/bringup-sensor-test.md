# 센서 연결 점검 (화면 없이, `env:esp32_sensortest`)

손납땜 중이나 화면을 달기 전에 센서 배선을 시리얼로 확인하는 시험 펌웨어 (2026-12-21). 코드 `firmware/src/bringup/sensor_test.cpp`

## 올리기

- BOOT 누른 채 EN을 눌렀다 떼고 BOOT도 뗌 → `pio run -e esp32_sensortest -t upload` (COM8)
- `pio device monitor -e esp32_sensortest` (115200)
- 메인 펌웨어로 돌아가기: 같은 방법으로 `pio run -e esp32 -t upload`. 설정(NVS)·기록(LittleFS)은 건드리지 않음
- 보내는 명령은 측정 시작·중지·읽기뿐 (FRC·공장 초기화·설정 저장·팬 세정 없음)

## 무엇이 보이면 정상

- 부팅 때 한 번: SDA·SCL 풀업 HIGH, 0x44·0x62·0x6B 있음, 각 시리얼 번호
- 2초마다 한 블록. 항목마다 `OK` / `없음` / `이상` + 값
- 블록마다 맨 위: `버스` 줄 (복구 전 SDA·SCL 상태 → SCL 9펄스 + STOP → Wire 다시 시작, 매번), `응답` 줄 (0x44·0x62·0x6B에 직접 물어 ACK/NACK)
  - `응답`은 ACK인데 SEN68이 `없음`: 드라이버가 5초마다 다시 초기화하므로 기다림. 계속이면 전원(팬 소리)·케이블 방향
  - `응답`이 NACK: 그 센서 SDA·SCL·GND 납땜, SDA·SCL 바뀜

| 배선 | 정상 |
|---|---|
| I2C (SDA 21·SCL 22) | `I2C 0x44 SHT45 있음, 0x62 SCD41 있음, 0x6B SEN68 있음` |
| SHT45 | `OK 온도 20~30°C 습도 30~70%` |
| SCD41 | 측정 시작 약 5초 뒤 `OK CO2 400~1500ppm`, 변종 `SCD41` |
| SEN68 | `OK` PM 값 바로, VOC·NOx·HCHO는 예열 뒤 (`(예열 중)` 동안 `--`) |
| ZE07 (RX 16, 5V) | 받은 바이트·체크섬 OK 수가 1초에 1씩 늚, 예열 3분 뒤 CO 0~5ppm |
| 전압 (GPIO 34·35, 1/2 분압) | 5V 4.6~5.4V, 3.3V 3.1~3.5V. 분압기를 안 달았으면 `없음` (0 근처)이 정상 |

- 맨 끝 한 줄: `요약: I2C 3/3, SHT45 OK, SCD41 OK, SEN68 OK, ZE07 OK, 5V 5.08V, 3.3V 3.30V`

## 흔한 원인

- I2C 하나만 `없음`: 그 센서 VCC·GND 납땜, SDA·SCL 바뀜. 셋 다 `없음`이면 풀업·센서 3.3V 레일(AMS1117)부터
- 부팅 때 SDA LOW(붙잡힘) 계속: 땜 브리지·센서 하나가 버스를 잡음 → 하나씩 빼며 확인
- SEN68 `이상`·상태 0x…가 0 아님: 센서 3.3V 전원(팬이 돌아야 함)·케이블 방향
- ZE07 바이트 0: TX 핀 → GPIO 16 배선, 5V 전원. 바이트는 오는데 체크섬 0: 9600bps·GND 공통·잡음
- 5V가 4.6V 아래: USB 케이블·충전기, 레인 납땜 저항
