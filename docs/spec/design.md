# 설계 (DES)

- 상태: 2026-12-03 기준. 요구사항을 **어떻게** 만족하는가. 각 항목에 만족하는 REQ와 근거 DEC를 적는다
- **이 문서가 핀 배정(DES-HW-03), I2C 주소(DES-HW-04), HTTP API 스키마(DES-NET-03)의 단일 기준**이다. 다른 문서는 여기를 링크한다. 바꾸면 `firmware/include/pins.h`·`lib/api`와 함께 고친다
- 화면 배치·터치 조작·경고 기준 기본값 표는 [UI_DESIGN.md](../../UI_DESIGN.md)가 설계 본문 (DES-UI-01이 가리킴)
- 상태: **구현** 코드·테스트 있음 (실물 미확인 포함) · **설계** 문서만 · **계획** 승인된 요구사항이 있으나 설계 미완
- 실측이 필요한 값은 "실측 필요"로 표시

## 1. 시스템 (SYS)

### DES-SYS-01 시스템 구조·통신 구성 — 구현

만족: REQ-SYS-01·03·04 · 결정: DEC-SEN-01, DEC-NET-03

```
[센서·터치] ─I2C/UART/SPI─ [ESP32-S3 펌웨어 + TFT] ─Wi-Fi/LAN─ [SmartThings Hub v3: Edge 드라이버] ─ SmartThings 앱

                    [SmartThings Hub v3]
                            │ Wi-Fi (HTTP 폴링, mDNS, 이벤트 즉시 전달, 허브 시각)
 I2C (SDA 1, SCL 2) ── [ESP32-S3] ── UART1 (RX 16 수신 전용, 9600bps) ── ZE07-CO
  SEN68  0x6B               │     ── SPI2 (SCK 12, MOSI 11, MISO 8, CS 10, DC 9, RST 14) ── TFT, 백라이트 PWM 13, 터치 (CS 21, IRQ 39)
  SCD41  0x62               │
  SHT45  0x44               ├── ADC1 (GPIO 4 ← 5V 분압, GPIO 5 ← 센서 3.3V 분압)
                            └── 네이티브 USB (CDC) ── 디버그 로그, 펌웨어 업로드
```

- MCU: ESP32-S3-DevKitC-1-N8R8 (Octal PSRAM → GPIO 35~37 사용 불가)
- 펌웨어: PlatformIO + Arduino (espressif32 7.1.3), ESPHome 안 씀. 클라우드·인터넷 서비스 호출 없음 (시각도 허브에서, DES-NET-05)
- UART는 UART1만 (로그는 USB CDC). SPI는 TFT와 터치(XPT2046)가 SPI2 공유, CS로 구분 (터치 ≤2.5MHz, TFT 40MHz부터)

### DES-SYS-02 펌웨어 모듈 구성 — 구현

만족: REQ-SYS-03 · 하드웨어 무관 로직은 `firmware/lib/`에 두고 `pio test -e native`로 시험, 하드웨어 어댑터는 `firmware/src/`

| 모듈 | 역할 | 시험 |
|---|---|---|
| `lib/sensors` | 센서 드라이버·SensorHub (DES-SEN-01) | `test_sensors` |
| `lib/ze07` | ZE07-CO UART 파서 (DES-SEN-04) | `test_ze07` |
| `lib/sensirion_data` | SEN68·SCD41 응답 해석 (bring-up 공용) | `test_sensirion_data` |
| `lib/i2c_check` | 풀업·버스 붙잡힘 점검, 9펄스 복구 도우미 | `test_i2c_check` |
| `lib/ui` | 등급·경고 판정, 메뉴 상태 머신, 터치 영역, 화면 로직, 패널 판별 | `test_ui`, `test_menu` |
| `lib/touch` | 터치 제스처 | `test_touch` |
| `lib/history` | 그래프 기록 3단 (DES-DATA-01) | `test_history` |
| `lib/settings` | 설정 직렬화·쓰기 지연 (DES-DATA-02) | `test_settings` |
| `lib/secure_store` | 비밀값 암호화 층 (DES-SEC-02) | `test_secure_store` |
| `lib/api` | HTTP API 처리 (DES-NET-03) | `test_api` |
| `lib/net_logic` | Wi-Fi·설정 모드·재연결·장비 ID·시각 맞춤 규칙 | `test_net` |
| `lib/power_monitor` | 전압 평균·최저/최고·경고 (DES-PWR-03) | `test_power` |
| `lib/bridge` | 센서 값 → 화면 스냅샷 변환 | `test_bridge` |
| `src/main.cpp` | 조립: 센서·터치·화면·네트워크·워치독 | 빌드 (`env:esp32s3`) |
| `src/display/` | LovyanGFX 그리기 (DES-UI-05) | 빌드 |
| `src/net/` | Wi-Fi·mDNS·HTTP 서버·OTA·푸시 어댑터 | 빌드 |
| `src/sensors/arduino_sensors.h` | I2C·UART 실물 어댑터 | 빌드 |
| `src/storage/` | NVS·LittleFS 어댑터 | 빌드 |
| `src/power/voltage.*` | ADC 어댑터 | 빌드 |
| `src/bringup/` | 시험 펌웨어 `env:i2cscan`·`tfttest`·`nodemcu` (DES-HW-06) | 빌드 |

### DES-SYS-03 워치독·재부팅 기록 — 구현

만족: REQ-SYS-08·09 · ESP-IDF task watchdog 5초로 `loop`를 감시 (터치 보정·OTA 동안은 끔). 리셋 이유·부팅·저전압·워치독 횟수를 NVS에 세어 `/api/info`(`reset_reason`, `boot_count`, `brownout_count`, `watchdog_count`)와 기기 정보 화면에 보임

## 2. 센서 (SEN)

### DES-SEN-01 센서 드라이버 구조 — 구현

만족: REQ-SEN-01·08·09·12·16 · 결정: DEC-SEN-01

- I2C·UART 추상화 `bus.h` + 가짜 버스 `fake_bus.h`로 native 시험. 실물 어댑터 `src/sensors/arduino_sensors.h` (`setupSensors()`)
- 센서마다 막지 않는(non-blocking) 상태 머신. 상태 `Missing / Warmup / Ok / Error`
- `SensorHub`: `Readings` 묶음, `scanI2c()`(I2C ID 스캔), 상태 변화 콜백(→ 이벤트 푸시 DES-NET-04), 드라이버별 `stats()`(성공·NACK·CRC·타임아웃·재초기화). API는 `docs/dev-split.md` §2
- 측정 주기: SEN68 1초, SCD41 30초(저전력 주기), SHT45 2초(고정밀), ZE07 1초(주동 업로드)
- 화면·API는 센서 최신값, 그래프는 1분 평균 (DEC-SEN-06). 대표 온습도는 SHT45 (REQ-SEN-03)
- 오류 상태 값은 null / "--". SEN68 상태 레지스터 경고는 값 유지 + 상태만 오류
- SCD41 변종(`get_sensor_variant` 0x202F)·시리얼, SEN68 제품명·시리얼, SHT45 시리얼을 시작 때 읽음
- 진단 통계 `stats()`는 `/api/info`의 `link`로 내보냄 (REQ-SEN-16, DES-NET-03)

### DES-SEN-02 SCD41 설정 순서 — 구현

만족: REQ-SEN-04·05·06 · 결정: DEC-SEN-03, DEC-SEN-05

- 시작: stop → `set_sensor_altitude`(설정 `altitude_m`, 기압 센서 없음) → ASC 켜기 → 시리얼·변종 → 저전력 주기 측정 시작. 고도·ASC는 부팅마다 보내고 persist 안 함
- FRC: 측정 시작 3분 뒤부터만, 기준 400~2000ppm (드라이버 내부 하한 350). 비동기, 보정량 반환 → `/api/info`의 `frc`
- 진품 검증 절차(DEC-SEN-02): 0x62 → 변종 → single-shot(0x219D, SCD41 전용) → 실외 10분 약 420ppm → 입김 수천 ppm

### DES-SEN-03 센서 오류 복구 — 구현

만족: REQ-SEN-10 · 결정: DEC-HW-06 · 3번 연속 실패 → 오류 → I2C 9펄스 버스 복구 → 5초 뒤 재초기화. 재부팅 없음

### DES-SEN-04 ZE07-CO 파서 — 구현

만족: REQ-SEN-11 · Winsen 매뉴얼 v1.7 주동 업로드, 9600bps, 9바이트 프레임, 농도 = (High×256+Low)/10^소수점 (ZE07은 ×0.1ppm), 체크섬 = 바이트 1~7 합의 2의 보수. 잡음·끊긴 프레임·데이터 안의 0xFF에서 재동기화. 5초 무응답 → 오류, 전원 인가 후 3분 예열 (매뉴얼 사양, 처음 쓰는 모듈은 5분 이상 권장). 질의응답 모드는 안 씀 (ZE07 RXD 미연결, DEC-HW-09)

### DES-SEN-05 SEN68 설정·자동 팬 세정 — 구현 (실물 미확인)

만족: REQ-SEN-02·07·13·15 · 결정: DEC-SEN-04, DEC-SEN-07

- 시작 때 온도 오프셋(`sen68_temp_offset_c`, −10~10°C) 적용 → 연속 측정. 측정을 끄지 않음 (세정 때만 예외)
- **세정 (드라이버 구현 2026-12-03)**: 세정 뒤 누적 가동시간이 주기(기본 7일, 1~30일)가 되고 SEN68이 Ok이면 stop `0x0104` → 1400ms → `start_fan_cleaning` `0x5607` → 10.5초 → start `0x0021`. 그동안 상태 '예열', 값은 마지막 값 유지. 명령 실패는 3번 재시도 → 초기화부터(측정 다시 시작) + 1시간 뒤 재시도. 마지막 세정 시각(epoch, 모르면 0)과 세정 뒤 누적 가동시간은 `SensorHub::takeFanCleanSave()`로 통합 쪽이 NVS에 저장 (세정 직후·거꾸로 계산 때·가동 1시간마다), 부팅 때 `HubConfig.fan_clean`으로 되돌림. 허브 시각 전에 세정했으면 같은 부팅 안에 `hub.setClock()`을 받을 때 거꾸로 계산, 그 전에 재부팅되면 일시 '모름' + 누적 가동시간. 꺼져 있던 시간은 주기에 세지 않음
- 데이터시트 확인 (SEN6x v1.0 2026-10, [docs/datasheets](../datasheets/README.md)): `start_fan_cleaning`은 idle에서만, 팬 최대 10초 후 자동 정지, 10초 이상 기다린 뒤 측정 시작 (§4.8.23). stop 실행 1400ms (§4.8.2). VOC 알고리즘 상태는 stop/start 사이에 유지 (§4.8.28). **SEN6x 권장 세정 주기와 NOx 상태 유지는 데이터시트에 없음** → 7일은 SEN5x 기본값 유지, NOx는 세정 뒤 다시 나올 때까지 '예열' (CLAUDE.md의 Sensirion 링크는 2026-12-03 404)

## 3. 전원 (PWR)

### DES-PWR-01 전원 트리 — 설계 (실측 필요)

만족: REQ-PWR-01·02 · 결정: DEC-PWR-02, DEC-PWR-04, DEC-PWR-05

```
시험 단계 (지금): 5V 2A 충전기 ──USB──> ESP32-S3 보드 USB 포트
   ├──> 온보드 LDO(SGM2212, 800mA) ──> MCU 3.3V 레일 (ESP32, TFT+백라이트)
   └──> 보드 5V 핀 (출력) ──> 레인 기판 5V 레인 ── 470µF ×2 + 100nF
          ├──> AMS1117-3.3 모듈 ── 470µF + 100nF ──> 센서 3.3V 레일 ──> SEN68 (+470µF), SCD41 (+470µF), SHT45
          └──> ZE07-CO Vin (+100nF)

나중에 USB-C 전원 브레이크아웃을 쓰면: 브레이크아웃(CC1/CC2 5.1kΩ) ──> 5V 레인 ──> 보드 5V 핀 (입력, 다이오드 없음)
   → ESP32 USB 포트와 브레이크아웃을 동시에 꽂지 않음 (업로드 전 브레이크아웃 전원 뽑기)
```

- 어댑터 5V 2A 권장(최소 1A). PC USB 2.0 포트(500mA)는 피크에서 부족할 수 있음
- 큰 캡은 수 ms 강하만 메움 → 짧고 굵은 케이블. 강하 여부는 NodeMCU A0 기록(`[vbus]` 최저값)과 DES-PWR-03으로 확인

### DES-PWR-02 센서 레일 분리 — 설계

만족: REQ-PWR-03 · 결정: DEC-PWR-06 (DEC-PWR-03 대체)

- 센서 레일(AMS1117 모듈)과 MCU 레일(보드 LDO)은 잇지 않음 (Wi-Fi 송신·백라이트 전류 변동 차단). GND 공통, USB GND 근처 한 점 접지
- AMS1117-3.3 모듈: 핀 GND·OUT·VIN (2.54mm), 크기 ≈17×11mm (실측 필요). 핀헤더를 떼고 패드에 전선 직접 납땜 (DEC-HW-11), 부품면이 위로 눕혀 붙임. 모듈에 0805 세라믹 캡 4개(입력·출력)와 전원 LED(D1 + R1 1kΩ, 약 1mA)가 있음. LED 빛이 거슬리면 D1을 떼어냄
- 출력 캡: 모듈의 세라믹만 있으면 ESR이 너무 낮아 발진할 수 있음 → OUT 패드 바로 옆에 470µF 일반 전해(저ESR 고분자 아님)를 달아 ESR을 채우고 부하 변동도 완충. 10µF 탄탈은 기본으로 달지 않고, VER-PWR-03에서 3.3V 잡음이 30mV p-p를 넘거나 발진하면 OUT–GND에 추가
- 드롭아웃 약 1.0V (320mA) → VIN 4.3~4.4V 이상이면 3.3V 유지. 보드 5V 핀 4.7~4.9V라 여유 0.3~0.5V (IO4 5V 측정으로 확인). 발열 평균 0.14W, 방열판 불필요
- 전해 캡 16V (모두 470µF Ø8): 5V 입력 2개 (1000µF 대신, DEC-PWR-05), AMS1117 출력 1개, SEN68 쪽 1개 (패널 1), SCD41 쪽 1개 (패널 3, SCD41 전원 패드 옆) → 470µF 5개. 각 지점 100nF. 센서 보드에 100nF가 없으면 센서 VDD–GND에 추가 (SCD41 리플 30mV p-p)
- SEN68 핀 1 VDD, 2 GND, 3 SDA, 4 SCL, 5 GND, 6 VDD → VDD 2개·GND 2개 모두 연결

### DES-PWR-03 전압 측정 — 구현 (분압 저항 없으면 "--")

만족: REQ-PWR-04~07, REQ-UI-01 · 결정: DEC-PWR-01

- 5V 레인 → 100kΩ/100kΩ → GPIO 4 (ADC1_CH3, 약 2.5V). 센서 3.3V → 100kΩ/100kΩ → GPIO 5 (ADC1_CH4, 약 1.65V). 각 ADC 핀에 100nF
- ADC1만 (ADC2는 Wi-Fi와 충돌). 감쇠 11dB, `analogReadMilliVolts()` × 2, 16회 평균, 1초마다. 부팅 후 최저·최고
- 경고: 5V < 4.75V, 센서 3.3V가 3.20~3.40V 밖. 보정 배율 `v5_scale`·`v33_scale` (멀티미터 실측)
- 분압기 장착은 빌드 플래그 `-DAQ_HAS_VSENSE=1`. 코드 `lib/power_monitor`, `src/power/voltage.*`

### DES-PWR-04 전류 예산 — 분석 (실측 필요)

만족: REQ-PWR-02

| 장치 | 레일 | 평균 | 피크 | 근거 |
|---|---|---|---|---|
| SEN68 | 센서 3.3V | 75mA | 약 110mA (팬 기동, 가정) | Sensirion 사양. 피크는 SEN5x 값 준용 |
| SCD41 | 센서 3.3V | 3.2mA (저전력 30초) | 175mA (최대 205mA) | 데이터시트 |
| SHT45 | 센서 3.3V | 0.1mA 미만 | 약 1mA | |
| **센서 레일 합** | AMS1117 | **약 80mA** | **약 320mA** | SCD41+SEN68 동시 가정 |
| ESP32-S3 | MCU 3.3V | 40~100mA | 약 340mA (Wi-Fi 송신) | |
| TFT 패널+백라이트 | MCU 3.3V | 꺼짐 0 / 켜짐 30~80mA | 80mA | 실측 필요 |
| **MCU 레일 합** | 보드 LDO | **40~145mA** | **약 390mA** | |
| ZE07-CO | 5V | 수 mA | 10mA 이하 추정 | 매뉴얼 미표기 |
| **5V 합** | 5V | **약 0.15~0.27A** | **약 0.72A** | 선형 LDO라 5V 전류 ≈ 3.3V 합 |

| 공급 장치 | 정격 | 요구 (최악) | 판정 |
|---|---|---|---|
| USB 어댑터 5V | 2A 권장 (최소 1A) | 0.72A | ✅ |
| ESP32 보드 USB → 5V 핀 경로 | 보드 정격 확인 필요 | 0.72A | ⚠️ 실측 (보호 소자 전압 강하) |
| 보드 LDO SGM2212 | 800mA | 390mA | ✅ (평균 0.26W) |
| AMS1117-3.3 모듈 | 800mA | 320mA | ✅ (평균 0.14W, 드롭아웃 여유 0.3~0.5V) |

## 4. 하드웨어 (HW)

### DES-HW-01 케이스·배치 (초안 5: TFT 앞뚜껑 + 3면 Z접기) — 설계

만족: REQ-HW-03·04·05·07 · 결정: DEC-HW-10 (초안 4 DEC-HW-04 대체), DEC-HW-08, DEC-HW-11

- 그림 `docs/case-layout-v5.svg` (생성 `docs/gen_case_layout_v5.py`, 부품 치수는 `PARTS`·`P3_PARTS` 표). 안쪽 50×86×≈41.6mm, 바깥 약 54.8×90.8×46.4mm + 받침 12mm
- 앞뚜껑 = TFT (따로 고정, 패널 1과 선 11가닥). 패널 48×82 세 장을 펼친 띠 [TFT][1][2][3]로 두고 TFT|1 골접기, 1|2 산접기, 2|3 골접기 → 앞에서 뒤로 TFT·1·2·3
  - 패널 1 = ESP32 (왼쪽 세로, 헤더 없음, 안테나 위·옆 비움, USB 아래 받침으로) + 오른쪽 줄에 레인 기판 6줄×6구멍 (3.3V 센서·GND A·SDA·SCL·5V·GND B)·AMS1117 모듈·470µF ×4 (5V 입력 2, AMS1117 출력 1, SEN68 1)·분압 2조. 부품면이 앞 (TFT 뒷면과 ≈1mm, 절연)
  - 패널 2 SEN68·ZE07: 부품면이 뒤 (흡·배기 면, 캔이 패널 3 창으로). 판 1과 등을 맞댐
  - 패널 3 SCD41(+470µF)·SHT45를 뒤집어 달아 감지부가 창·뒷벽 통풍구를 봄. 패널 2 부품과 마주봄, SHT45는 아래 오른쪽 막힌 칸
- 핀헤더를 쓰지 않고 패드에 직접 납땜 (DEC-HW-11). 접는 선을 건너는 선은 실리콘 28AWG에 여유 고리, UART(ZE07 TXD → IO16)는 레인 기판을 거치지 않고 직접
- 펼치면 모든 부품면이 위로 보여 디버깅·납땜, 접어서 케이스에 넣음

#### 초안 4 (DEC-HW-04, 초안 5로 대체) — 기록

- 그림 `docs/case-layout-v4.svg` (생성 `docs/gen_case_layout_v4.py`, 부품 치수는 `PARTS` 표). 안쪽 50×86×56mm, 바깥 약 55×91×61mm + 받침 12mm (USB 플러그 칸, 케이블 홈)
- 앞층: TFT(180° 장착) + L자 레인 기판 46×75 (왼쪽 ESP32 세로, USB 아래, 안테나 위 비움 / 오른쪽 캡·LM1117·커넥터). 칸막이. 뒤층: SEN68(왼쪽 아래), SEN6x 브레이크아웃, SCD41, ZE07(캔을 뒷벽으로), SHT45 막힌 칸(오른쪽 아래 구석)
- 규칙: SHT45는 ESP32·AMS1117·TFT·SEN68 배기에서 최대한 멀리. SEN68 흡·배기 면(55.2×25.6)을 뒷벽에 대고 폼 개스킷, 흡기 구멍 ≥56mm², 배기 ≥148mm², 구멍이 위를 보면 안 됨. ESP32 안테나(PCB 끝 약 6.2mm) 둘레에 구리·캡·금속 없음
- 이전 초안 3(가로) `docs/case-layout.svg`.

남은 일 (초안 5): 실물 치수·패드 위치 재기 → `PARTS` 수정 → 패널·경첩·케이스 CAD

### DES-HW-02 TFT 방향·컨트롤러 판별 — 구현 (실물 미확인)

만족: REQ-HW-01·06 · 결정: DEC-HW-02, DEC-HW-03

- 부팅 때 RDDID(0x04)·RDDST(0x09)를 읽어 ILI9341/ST7789 선택 (MISO 필요, 실패 시 ILI9341, `-DAQ_TFT_FORCE_*`로 강제). 색 보정 `-DAQ_TFT_INVERT_FLIP=1`, `-DAQ_TFT_BGR=1`
- `AQ_TFT_ROTATION` 기본 2 (180°), 터치 좌표도 같이 회전 (`src/display/lgfx_config.h`). 거꾸로면 `-DAQ_TFT_ROTATION=0`. 시리얼 `[tft]` 로그
- 터치 XPT2046 저항막 (T_CLK·T_CS·T_DIN·T_DO·T_IRQ), 10ms마다 읽기, 보정값 8개는 NVS

### DES-HW-03 핀 배정 (ESP32-S3-DevKitC-1) — 구현

만족: REQ-HW-01, REQ-PWR-04, REQ-SEN-01 · **단일 기준**. 코드 `firmware/include/pins.h` (NodeMCU 임시 시험은 `pins_nodemcu.h`, 별도)

| 기능 | GPIO | 연결 |
|---|---|---|
| I2C SDA | 1 | SEN68, SCD41, SHT45 |
| I2C SCL | 2 | 〃 |
| 5V 전압 (ADC) | 4 | 5V 레인 100kΩ/100kΩ 분압 → ADC1_CH3 |
| 센서 3.3V 전압 (ADC) | 5 | AMS1117 출력 100kΩ/100kΩ 분압 → ADC1_CH4 |
| SPI MISO | 8 | TFT SDO + 터치 T_DO (공유) |
| TFT DC | 9 | |
| TFT CS | 10 | |
| TFT MOSI | 11 | (터치 T_DIN 공유) |
| TFT SCK | 12 | (터치 T_CLK 공유) |
| TFT 백라이트 (PWM) | 13 | LEDC PWM (DES-HW-05) |
| TFT RST | 14 | |
| UART RX | 16 | ZE07-CO TX (3V TTL) |
| 터치 CS | 21 | XPT2046 T_CS |
| 터치 IRQ | 39 | XPT2046 T_IRQ (눌리면 LOW, 하강 에지로 화면 깨우기) |
| 비움 | 6, 7, 15, 18 | 옛 PGOOD·CHG, 엔코더 A·B (2026-12-02 제외) |
| 비움 | 17 | 옛 UART TX → ZE07 RX. ZE07 RXD(핀 7)는 연결 안 함 (DEC-HW-09, 2026-12-03) |
| 사용 금지 | 0, 3, 45, 46 (스트래핑), 19, 20 (USB), 35~37 (PSRAM), 38 (v1.1 RGB LED), 48 (v1.0 RGB LED) | |

### DES-HW-04 I2C 버스 — 구현

만족: REQ-SEN-01·10 · 결정: DEC-HW-06 · **I2C 주소 단일 기준**

| 주소 | 장치 |
|---|---|
| 0x44 | SHT45 |
| 0x62 | SCD41 |
| 0x6B | SEN68 |

- 모두 3.3V 레벨, 센서 레일·MCU 레일 GND 공통. **100kHz 고정** (SEN6x 최대 SCL 100 kbit/s, 데이터시트 v1.0 §4.4. 400kHz 금지). 선은 20cm 이내
- 풀업: 보드별 풀업을 먼저 셈. 10kΩ 3개면 합성 약 3.3kΩ (1mA, 허용 3mA 안). 외부 4.7kΩ는 불안정할 때만, 더 낮아지면 일부 보드 풀업 점퍼를 끊음

### DES-HW-05 TFT 백라이트 — 설계 (실측 필요)

만족: REQ-UI-30·39 · 결정: DEC-HW-05 · LED 핀을 3.3V에 물렸을 때 전류를 먼저 잼. 약 10mA 이하면 GPIO 13 LEDC PWM 직결. 크면 LED 핀을 3V3_MCU에 고정하고 `AQ_BACKLIGHT_PWM=0`으로 빌드 (밝기·취침 밝기 메뉴 숨김, 화면 끔은 패널 sleep)

### DES-HW-06 시제품·bring-up — 구현

만족: REQ-SEN-12 (진품 검증) · 검증 수단

- 브레드보드 830홀 2개. 전원부(AMS1117 모듈, 캡)는 레인 기판에 납땜, 신호선만 점퍼. SEN68은 SEN6x 브레이크아웃 + JST-GH 6핀(핀 순서 1:1 확인), ZE07은 좁은 핀 간격이라 소켓·암 점퍼
- 시험 펌웨어: `env:i2cscan` (`src/bringup/i2c_scan.cpp`, 풀업·붙잡힘·스캔·ID), `env:tfttest` (`tft_touch_test.cpp`, 패널 판별·색·터치 보정·백라이트), `env:nodemcu` (`nodemcu_test.cpp`, ESP8266 임시 시험 + A0 전압 기록)
- 시험 펌웨어 (NodeMCU-32S, DES-HW-07): `env:esp32` (본 펌웨어), `env:esp32_i2cscan`, `env:esp32_tfttest`
- 배선도: `docs/wiring-bringup.svg`, `docs/wiring-nodemcu32s.svg`, `docs/wiring-nodemcu.svg`, `docs/wiring-fritzing.svg`

### DES-HW-07 NodeMCU-32S 임시 시험 보드 — 구현 (실물 미확인)

만족: REQ-HW-02 (시험용) · 결정: DEC-HW-12. 코드 `firmware/include/pins_nodemcu32s.h` (`-DAQ_BOARD_NODEMCU32S=1`), 배선도 `docs/wiring-nodemcu32s.svg` (생성 `docs/gen_wiring_nodemcu32s.py`)

- 보드: NodeMCU-32S (ESP-32S 모듈 = 클래식 ESP32, 4MB 플래시, PSRAM 없음, USB-UART 칩). ESP32-S3-N8R8을 구하기 전 시험용. 기준 설계(DES-HW-03)는 그대로
- 핀: I2C SDA 21·SCL 22, SPI(VSPI) SCK 18·MOSI 23·MISO 19, TFT CS 27·DC 26·RST 25·백라이트 32, 터치 CS 33·IRQ 4, ZE07 RX 16, 전압 ADC 34(5V)·35(센서 3.3V). 금지 6~11(플래시)·0·2·5·12·15(스트래핑), 34~39는 입력 전용·풀업 없음
- 전원: USB 5V → 보드 레귤레이터 3.3V로 TFT·센서 3개 모두 (AMS1117 모듈 없는 임시 구성), ZE07은 보드 5V 핀. 3.3V 최대 약 700mA
- 펌웨어 차이: 파티션 `huge_app.csv` (앱 3MB 한 칸) → OTA 없음 (`AQ_HAS_OTA=0`). PSRAM이 없어 화면 버퍼(240×320)를 16비트 150KB 대신 8비트 색 77KB로 잡음 (색이 256색으로 줄어듦), 그래프 기록은 내부 RAM. SPI 호스트 VSPI
- 확인 순서: `esp32_i2cscan` → `esp32_tfttest` → `esp32`
- 업로드: 실물 보드(CP2102)는 첫 업로드 뒤 자동 리셋으로 다운로드 모드에 안 들어감 → BOOT 누른 채 EN 눌렀다 떼고 BOOT 뗌 → `esptool --before no_reset` (BOOT만 누른 채 `pio run -t upload`는 실패했음)

## 5. 화면·터치 (UI)

### DES-UI-01 화면 설계 본문 — 설계

만족: REQ-UI-01~41 · 결정: DEC-UI-01~32 · [UI_DESIGN.md](../../UI_DESIGN.md) §2 공통 규칙, §3 화면(메인 전체·선택 구성, 그래프, 메뉴, 경고 기준, 센서 값, Wi-Fi), §4 경고 기준 조건·기본값 표, §5 터치 조작, §6 그래프 기록. 그림 `docs/ui/*.png`, 픽셀 시뮬레이터 `docs/ui/simulator.html` (실물 글꼴 비트맵 `fonts.js` ← `gen_fonts.py`)

### DES-UI-02 메뉴 상태 머신·터치 영역 — 구현

만족: REQ-UI-15·21·22·24·27·28·29·31·32 · 결정: DEC-UI-10 · `lib/ui/menu` (터치 이벤트 → 화면 전환), `lib/ui/touch_layout.h` (시뮬레이터와 같은 좌표, 누름 영역 ≥40×40px), 2초 누름 진행 막대, 꺼진 화면의 첫 터치는 켜기만, 화면 꺼지면 메인으로·편집 값 버림

### DES-UI-03 터치 제스처 — 구현

만족: REQ-UI-21·24·27 · `lib/touch`: 탭, 좌우 스와이프, 위아래 끌기, 길게 누름 반복, 2초 누름

### DES-UI-04 경고 판정 — 구현

만족: REQ-UI-05·07·08·09·10·13·14 · 결정: DEC-UI-07·08·09·11·12·17~21 · `lib/ui/alert`: 조건 초과·미만·범위 내·범위 외, 기본값 = UI_DESIGN §4.2 표, 히스테리시스 2%, 저장 검사(위험이 경고보다 느슨하면 거부), 항목별 기본값 복원

### DES-UI-05 그리기 — 구현

만족: REQ-UI-03·06·17·18·19·20·33·34 · 결정: DEC-UI-14·15·16·22·23 · LovyanGFX 1.3.0, PSRAM 스프라이트로 전체 갱신(깜빡임 없음), 글꼴 efontKR(24·16 굵게·10 굵게 제외) + FreeSansBold18pt7b(메인 값), 그래프 눈금 1·2·2.5·5×10ⁿ 4~6칸. 코드 `src/display/`

### DES-UI-06 화면 켜짐·밝기·취침 모드 — 구현 (실물 미확인)

만족: REQ-UI-29·30·38·39, REQ-SYS-10 · 결정: DEC-UI-25, DEC-HW-05

- 유지 시간 10~300초(기본 30), 상시 켜기, 밝기 10~100% (`lib/ui/ui_logic`)
- **취침**: 설정 `sleep_enabled`, `sleep_start`·`sleep_end`(분, 10분 단위, 자정 넘김. API는 "HH:MM"), `sleep_brightness_pct`(5~100, 기본 10), `tz_offset_min`(기본 +540). 판정 = 허브 시각(UTC) + 시간대. 시각 모르면 적용 안 함. 취침 중엔 상시 켜기 무시
- 코드 `lib/ui/ui_logic` (`inSleepWindow`, `effectiveBrightnessPct`, `localMinuteOfDay`), `lib/ui/menu` (취침 모드 화면). 조도(lux) 밝기 곡선·동작 감지 취침 로직은 삭제 (REQ-HW-91 폐기)

### DES-UI-07 공장 초기화 — 구현 (실물 미확인)

만족: REQ-UI-37 · 결정: DEC-UI-24, DEC-SEC-03 · 기기 정보 화면 [공장 초기화] 2초 → 설정·경고 기준·토큰·Wi-Fi·구독·그래프 기록(LittleFS)·세정 기록 삭제, 터치 보정·전압 보정 유지 → 재부팅 → 설정 모드 (새 토큰). 코드 `lib/ui/menu` (`kFactoryReset` 2초), `src/storage` (`factoryReset`)

## 6. 네트워크 (NET)

### DES-NET-01 Wi-Fi·설정 모드 — 구현 (실물 미확인)

만족: REQ-NET-01·02·03·04·05 · 결정: DEC-NET-01·06, DEC-SEC-01 · 자격 증명이 없으면 설정 모드 AP `AQMON-XXXX`(WPA2, 열 때마다 하드웨어 난수 숫자 8자리, 저장 안 함) + 캡티브 포털. 화면에 비밀번호·Wi-Fi QR 1분(탭하면 다시 1분). 새 설정 저장 전까지 기존 유지, 자격 증명이 있으면 10분 뒤 닫힘. STA 재연결 10→120초 간격, 모뎀 절전. 코드 `lib/net_logic`, `src/net/`

### DES-NET-02 장비 ID·mDNS — 구현

만족: REQ-NET-06·07 · 결정: DEC-NET-04 · 장비 ID = 공장 MAC 끝 2바이트 소문자 hex (`1a2b`). 호스트 `aqmon-1a2b.local`, 서비스 `_aqmon._tcp` 인스턴스 `aqmon-1a2b`, TXT `id=1a2b`·`fw=<버전>`, AP `AQMON-1A2B`, `/api/info` `device_id`

### DES-NET-03 HTTP API — 구현 · **스키마 단일 기준**

만족: REQ-NET-08~12, REQ-SEC-01·08 · 코드 `lib/api` (ArduinoJson 7.4.3), 시험 `test_api`. 🔒 = `X-Auth-Token` 헤더 필수, 틀리면 401

| 메서드·경로 | 인증 | 내용 |
|---|---|---|
| `GET /api/status` | | 측정값·센서 상태·RSSI·가동시간 (아래 예시, 키 이름 고정, 값 없으면 null) |
| `GET /api/info` | | `fw`, `uptime_s`, `device_id`, `hostname`, `mac`, `ip`, `sensors`, `scd41_variant`, `supply` {`v5`, `v5_min`, `v5_max`, `v3v3_sensor`, `v3v3_sensor_min`, `v3v3_sensor_max`} (분압기 없으면 null), `reset_reason`, `boot_count`, `brownout_count`, `watchdog_count`, `time_synced`, `epoch`, `hub_registered`, `hub_online`, `frc` {`status`: none·running·done·failed, `correction_ppm`}, `fan_clean` {`last_epoch`(모르면 null), `since_s`, `days`, `running`}, `link` {센서별 {`ok`, `nack`, `crc`, `timeout`, `restarts`}, `i2c_recoveries`, `ze07_frames`, `ze07_bad_frames`}, `panel`, `free_heap`, `free_psram` |
| `GET /api/settings` | | 아래 설정 + 읽기 전용 `subscribe`, `wifi_ssid`. 토큰·비밀번호는 내보내지 않음 |
| `POST /api/settings` | 🔒 | `screen_timeout_s`, `brightness_pct`, `always_on`, `altitude_m`, `sen68_temp_offset_c`, `v5_scale`, `v33_scale`, `thresholds` {항목: {`cond`: over·under·in·out, `warn`: [n] 또는 [lo, hi], `danger`: …}} (항목 키 temp·rh·pm1·co2·pm25·co·pm10·voc·nox·hcho), `sleep_enabled`, `sleep_start`·`sleep_end` ("HH:MM"), `sleep_brightness_pct`, `tz_offset_min`, `fan_clean_days`, `main_layout` ("all"·"select"), `main_rows` (항목 키 4개, temp·rh 제외, 중복 허용, REQ-UI-41). 보낸 키만 바꾸고, 모르는 키·범위 밖 값이 하나라도 있으면 400으로 아무것도 안 바꿈 |
| `POST /api/calibrate/co2` | 🔒 | `{"ppm": 420}` (400~2000) → 202 `{"ok": true, "ppm": 420, "status": "running"}`. 측정 3분 전·진행 중·센서 없음 409. 결과는 `/api/info` `frc` |
| `POST /api/subscribe` | 🔒 | `{"host": "192.168.0.10", "port": 39500, "time": 1796256000}` → NVS 저장(재부팅 유지, 같은 값이면 덮어씀). `time`은 DES-NET-05. 응답 `{"ok": true, "host", "port", "time_set": true|false}`, 잘못된 `time`은 400 |
| `DELETE /api/subscribe` | 🔒 | 등록 해제 |
| `POST /api/pair` | 없음 | 허브 연결 (REQ-SEC-11·12, DEC-SEC-06). 본문 무시. 창(측정기 [허브 연결] 2초, 2분)이 열려 있으면 200 `{"token": "<16진수 32자>"}` 한 번 주고 창을 닫음. 닫혀 있거나 토큰이 아직 없으면 403 `{"error": …}`, 이 403은 토큰 오답으로 셈 (DES-SEC-03). 잠긴 동안 429 `{"error", "retry_after_s"}`. GET 등은 405 |

`GET /api/status` 예시:

```json
{
  "pm1": 3.2, "pm25": 5.1, "pm4": 6.0, "pm10": 6.8,
  "voc_index": 102, "nox_index": 1,
  "hcho_ppb": 12.5,
  "co2_ppm": 612,
  "co_ppm": 0.4,
  "temp_c": 23.41, "rh": 42.3,
  "wifi_rssi": -58,
  "status": { "sen68": "ok", "scd41": "ok", "sht45": "ok", "ze07": "ok" },
  "uptime_s": 12345,
  "hub_registered": true, "time_synced": true
}
```

`hub_registered`(구독 주소 있음)·`time_synced`(허브 시각 받음)는 드라이버가 구독 유실·재시작을 알아채 다시 구독하는 데 씀 (REQ-ST-18, DEC-ST-05, 2026-12-03 추가. 예전 펌웨어엔 없음)

### DES-NET-04 이벤트 푸시 — 구현

만족: REQ-NET-13 · 결정: DEC-NET-03 · 센서 상태 변화 콜백 → 등록된 주소로 `POST /push` `{"event": "sensor_error"|"sensor_ok", "value": "scd41", "ts": 12345}`. 실패 시 1회 재시도, 이후 다음 폴링이 보정

### DES-NET-05 허브 시각 — 구현 (허브·실물 미확인)

만족: REQ-NET-16, REQ-SYS-04, REQ-ST-14, REQ-DATA-04 · 결정: DEC-NET-02 · RTC·NTP 없음. `POST /api/subscribe`의 `time`(UTC epoch 초, 2024-01-01 이후만, 아니면 400)으로 장치 시각이 없거나 5초 넘게 어긋날 때만 `settimeofday`. 인증된 요청만. 받기 전에는 가동시간으로 기록, 재부팅 경계는 그래프 빈 점. 코드 `lib/net_logic` (`setClockFromHub` 규칙), `src/net/net.cpp`

### DES-NET-06 OTA — 구현 (실물 미확인)

만족: REQ-NET-14, REQ-SEC-04 · 결정: DEC-SEC-04 · ArduinoOTA, 비밀번호 = API 토큰 (토큰이 없으면 OTA를 열지 않음, 토큰 재생성 때 같이 바뀜). 업로드 중 워치독 끔

### DES-NET-07 허브 연결 판정 — 구현

만족: REQ-NET-15, REQ-UI-01 · 결정: DEC-NET-05 · 마지막 두 폴링 간격을 기억해 창 = max(간격 × 2, 120초). 코드 `lib/ui/ui_logic` `HubLink`

## 7. 보안 (SEC)

### DES-SEC-01 API 토큰 — 구현

만족: REQ-SEC-01·02·03·08 · 결정: DEC-SEC-03 · 첫 설정 때 하드웨어 난수로 16진 32자 생성, 메뉴 'API 토큰' 화면에 표시, [재생성] 2초. 상수 시간 비교. GET 응답에 토큰·Wi-Fi 비밀번호 없음

### DES-SEC-02 비밀값 암호화 — 구현 (실물 미확인)

만족: REQ-SEC-05·06·07 · 결정: DEC-SEC-02 · `lib/secure_store`: Wi-Fi SSID·비밀번호, API 토큰(=OTA 비밀번호)을 AES-256-GCM으로 NVS(`aqcfg`/`blob_e`)에 저장. 키 공급원 주입식 (지금은 eFuse 공장 MAC에서 유도, 나중에 eFuse HMAC). 복호화 실패 → 설정 없음 → 설정 모드

### DES-SEC-03 토큰 오답 제한 — 구현

만족: REQ-SEC-09 · 결정: DEC-SEC-05 · 오답 시각을 60초 창으로 셈, 5번 넘으면 60초 동안 🔒 요청에 429. 코드 `lib/api` `AuthLimiter`, 시험 `test_api`

### DES-SEC-05 허브 연결(페어링) 창 — 구현 (실물 미확인)

만족: REQ-SEC-11·12 · 결정: DEC-SEC-06 · `lib/net_logic` `PairWindow` (2분 `kOpenMs`, `take()` 한 번만, "허브에 연결됨" 30초 `recentlyPaired`, `formatMinSec` "1:58"), `lib/api` `Service::pair` (`Route::Pair`, 창 밖 403 → `AuthLimiter::onFail`, 잠김 429), `lib/ui/menu` `ActionType::OpenPairing` ([허브 연결] `kTokenPair` 2초), `src/net` `openPairing`·`closePairing`, `src/main.cpp` (토큰 화면이 아니면 닫음, 재생성 때 닫음), `src/display/screens.cpp` `drawToken`. 시험 `test_net` (test_pair_window_two_minutes_single_use), `test_api` (test_pair_*), `test_menu` (test_token_pairing_needs_long_press). 남은 위험: 창이 열린 2분 동안 같은 LAN의 다른 기기가 허브보다 먼저 요청하면 토큰을 가져갈 수 있음 → 화면에 "허브에 연결됨"이 떴는데 앱이 연결되지 않았으면 [재생성]. 토큰은 평문 HTTP로 오감 (REQ-SEC-10 그대로)

### DES-SEC-04 평문 HTTP 위험 고지 — 구현 (문서)

만족: REQ-SEC-10 · README·`docs/edge/install.md`에 "토큰·OTA 비밀번호가 LAN 안에서 평문 HTTP로 오감, 신뢰할 수 있는 LAN에서만" 문구

## 8. SmartThings Edge 드라이버 (ST)

### DES-ST-01 드라이버 구성 — 구현 (허브 미확인)

만족: REQ-ST-01~14 · 결정: DEC-ST-01 · `edge-driver/`: `config.yml`(LAN, fingerprints 없음), `profiles/aq-monitor.yml`, `capabilities/`(vocIndex·noxIndex·sensorStatus + presentation), `src/init.lua`, `src/aq/` — `convert.lua`·`httpwire.lua`(순수 로직), `client.lua`(HTTP 요청), `push_server.lua`, `discovery.lua`, `custom.lua`. 시험 `edge-driver/.venv/Scripts/python edge-driver/tests/run_tests.py` (lupa 2.8 고정 `tests/requirements.txt`, Lua 5.3), 가짜 장치 `tools/fake_device.py`, 네임스페이스 `tools/set_namespace.py`. 설치 `docs/edge/install.md`

### DES-ST-02 검색·기기 구분 — 구현

만족: REQ-ST-01·02·03 · 결정: DEC-NET-04 · mDNS `_aqmon._tcp`. DNI = `aqmon-<id>` (TXT `id` → 인스턴스 이름 순). 주소가 바뀌면 `/api/info` `device_id`로 확인. 수동 IP 기기 중복 방지, 못 찾으면 'IP 입력 필요' 수동 기기

### DES-ST-03 폴링·오프라인·재검색 — 구현

만족: REQ-ST-04·08·11·12 · preference 주기(기본 30초, 10~3600), `/api/status` 읽기, null 값은 이벤트 안 보냄, 3번 연속 실패 → 오프라인, 2번 실패 → (수동 IP가 비었을 때) mDNS로 IP 재검색, refresh = 즉시 폴링

### DES-ST-04 push 서버·구독 — 구현

만족: REQ-ST-09·10·13·14 · 결정: DEC-NET-02·03 · cosock TCP 서버로 `POST /push` 받기 → 보낸 IP로 기기 찾고 즉시 폴링 (`sensor_error`·`sensor_ok` 모두). 구독 `POST /api/subscribe`를 init·토큰 변경·허브 IP/포트 변경·1시간마다, 본문에 `time: os.time()` (허브 시계 2024 전이면 뺌). 기기 삭제 때 `DELETE /api/subscribe`

### DES-ST-06 허브 연결(페어링)·토큰 선택·다시 구독 — 구현 (허브 확인: 예전 펌웨어 404)

만족: REQ-ST-15~18 · 결정: DEC-SEC-06, DEC-ST-05 · `init.lua`: `token()` = preference(앞뒤 공백 제거) → 없으면 필드 `aq_paired_token`(persist). 폴링 성공 뒤 `subscribe` 다음에 `try_pair` (토큰이 없을 때만, 15초 간격, 200이면 32자 hex 확인·저장·즉시 구독, 403 조용히, 404·405 1시간·안내 한 번, 429 1분). 구독 401이 받은 토큰이면 필드 지움. `resubscribe_reason`: `uptime_s` 감소 / `hub_registered=false` / `time_synced=false` → 강제 구독 (1분 간격, 재시작은 바로). 새로고침 = 강제 구독 + 페어링 대기 초기화. 시험 Edge `test_driver_flow` (허브 연결 5건, 다시 구독 2건), 통합 `/api/pair` (fake_device `pair`)

### DES-ST-05 capability 매핑 — 구현

만족: REQ-ST-05·06·07 · 결정: DEC-ST-02·03 · 상세·단위는 `docs/edge/capabilities.md` (공식 정의로 확인)

| 값 | capability |
|---|---|
| PM1 / PM2.5 / PM10 | veryFineDustSensor / fineDustSensor / dustSensor (정수, `μg/m^3`) |
| CO2 | carbonDioxideMeasurement |
| CO | carbonMonoxideMeasurement |
| HCHO | formaldehydeMeasurement (ppb → ppm) |
| 온도 / 습도 | temperatureMeasurement / relativeHumidityMeasurement |
| VOC 지수, NOx 지수 | 커스텀 (0~500, 단위 없음) |
| 센서 상태 | 커스텀 `sensorStatus` |

## 9. 데이터 (DATA)

### DES-DATA-01 그래프 기록 — 구현 (실물 미확인)

만족: REQ-DATA-01~05·07, REQ-UI-16·17 · 결정: DEC-DATA-01, DEC-UI-06 · `lib/history`: 10분 = 10초 × 60점 (RAM, DEC-UI-31), 1시간 = 1분 × 60점 (RAM), 24시간 = 10분 × 144점, 30일 = 4시간 × 180점 (LittleFS `/h24.bin`·`/h30.bin`). 각 점 평균·최소·최대. 꺼진 시간은 빈 구간, 시각을 모르면 부팅 경계만. 쓰기는 하루 약 150번 수준 (UI_DESIGN §6)

### DES-DATA-02 설정 저장 — 구현

만족: REQ-DATA-05·06, REQ-SEN-04 · `lib/settings`: TLV + CRC 직렬화, 쓰기 지연(바뀐 뒤 일정 시간 모아서 한 번), 비밀값은 DES-SEC-02. 터치 보정·전압 보정·구독 주소·취침·시간대·세정 주기 포함. 마지막 세정 기록은 NVS `aqfan`에 따로 (DES-SEN-05)
