# 설계 (DES)

요구사항(REQ)을 **어떻게** 만족하는지 적은 설계 문서. 각 항목에 만족하는 REQ와 근거 DEC를 적음.
**핀 배정(DES-HW-03)·I2C 주소(DES-HW-04)·HTTP API 스키마(DES-NET-03)의 단일 기준** — 다른 문서는 여기를 링크함.

## 한눈에 보기

- 기준일: 2026-12-03 (2026-12-04 본 보드 NodeMCU-32S 반영, DEC-HW-14)
- 본 MCU 보드: **NodeMCU-32S** (DEC-HW-14, DES-HW-07)[^s3-note]
- 핀·API를 바꾸면 `firmware/include/pins_nodemcu32s.h`·`lib/api`와 함께 고침[^pin-files]
- 보드별 기능 플래그(OTA·PSRAM·SPI 호스트·백라이트·전압 분압기 기본값·BOOT 버튼): `firmware/include/board.h`
- 화면 배치·터치 조작·경고 기준 기본값 표: [UI_DESIGN.md](../../UI_DESIGN.md)가 설계 본문 (DES-UI-01이 가리킴)

| 상태 표기 | 뜻 |
|---|---|
| **구현** | 코드·테스트 있음 (실물 미확인 포함) |
| **설계** | 문서만 |
| **계획** | 승인된 요구사항이 있으나 설계 미완 |
| 실측 필요 | 실물로 재야 정해지는 값 |

| ID | 제목 | 한 줄 요약 | 상태 |
|---|---|---|---|
| [DES-SYS-01](#des-sys-01-시스템-구조통신-구성--구현) | 시스템 구조·통신 구성 | 센서·TFT → ESP32 → Wi-Fi → 허브 v3 Edge 드라이버 | 구현 |
| [DES-SYS-02](#des-sys-02-펌웨어-모듈-구성--구현) | 펌웨어 모듈 구성 | 무관 로직 `lib/`(native 시험), 어댑터 `src/` | 구현 |
| [DES-SYS-03](#des-sys-03-워치독재부팅-기록--구현) | 워치독·재부팅 기록 | task watchdog 5초, 리셋 횟수 NVS 기록 | 구현 |
| [DES-SEN-01](#des-sen-01-센서-드라이버-구조--구현) | 센서 드라이버 구조 | 막지 않는 상태 머신 + `SensorHub` | 구현 |
| [DES-SEN-02](#des-sen-02-scd41-설정-순서--구현) | SCD41 설정 순서 | 고도·ASC·저전력 주기, FRC 400~2000ppm | 구현 |
| [DES-SEN-03](#des-sen-03-센서-오류-복구--구현) | 센서 오류 복구 | 3번 실패 → 버스 복구 → 재초기화 | 구현 |
| [DES-SEN-04](#des-sen-04-ze07-co-파서--구현) | ZE07-CO 파서 | 9바이트 프레임 주동 업로드 해석 | 구현 |
| [DES-SEN-05](#des-sen-05-sen68-설정자동-팬-세정--구현-실물-미확인) | SEN68 설정·자동 팬 세정 | 온도 오프셋, 7일마다 팬 세정 | 구현 (실물 미확인) |
| [DES-PWR-01](#des-pwr-01-전원-트리--설계-실측-필요) | 전원 트리 | USB-C → 보드 5V 핀 → 레인 5V → AMS1117 센서 레일 | 설계 (실측 필요) |
| [DES-PWR-02](#des-pwr-02-센서-레일-분리--설계) | 센서 레일 분리 | 센서 레일(AMS1117)과 MCU 레일(보드 LDO) 분리 | 설계 |
| [DES-PWR-03](#des-pwr-03-전압-측정--구현-분압-저항-없으면---) | 전압 측정 | 5V·센서 3.3V 분압 → GPIO 34·35 | 구현 |
| [DES-PWR-04](#des-pwr-04-전류-예산--분석-실측-필요) | 전류 예산 | 5V 피크 약 0.72A → 5V 2A 어댑터 | 분석 (실측 필요) |
| [DES-HW-01](#des-hw-01-케이스배치-3면-z접기-판--포맥스-케이스-폴드-판-초안-5--설계) | 케이스·배치 | 3면 Z접기 판 + 포맥스 3T 케이스, 폴드 판 초안 5, 바깥 57 × 99 × 66.2 | 설계 |
| [DES-HW-02](#des-hw-02-tft-방향컨트롤러-판별--구현-실물-미확인) | TFT 방향·컨트롤러 판별 | ILI9341/ST7789 자동 판별, 180° 회전 | 구현 (실물 미확인) |
| [DES-HW-03](#des-hw-03-핀-배정-nodemcu-32s--구현) | 핀 배정 (NodeMCU-32S) | **핀 단일 기준** 표 | 구현 |
| [DES-HW-04](#des-hw-04-i2c-버스--구현) | I2C 버스 | **I2C 주소 단일 기준**, 100kHz 고정 | 구현 |
| [DES-HW-05](#des-hw-05-tft-백라이트--설계-실측-필요) | TFT 백라이트 | GPIO 32 PWM 직결 여부는 전류 실측 후 | 설계 (실측 필요) |
| [DES-HW-06](#des-hw-06-시제품bring-up--구현) | 시제품·bring-up | 브레드보드, 시험 펌웨어 env | 구현 |
| [DES-HW-07](#des-hw-07-nodemcu-32s-본-mcu-보드--구현--실물-확인-2026-12-03) | NodeMCU-32S 본 MCU 보드 | 보드 사양·파티션·업로드, 변경 영향 | 구현 · 실물 확인 |
| [DES-UI-01](#des-ui-01-화면-설계-본문--설계) | 화면 설계 본문 | UI_DESIGN.md를 가리킴 | 설계 |
| [DES-UI-02](#des-ui-02-메뉴-상태-머신터치-영역--구현) | 메뉴 상태 머신·터치 영역 | 터치 이벤트 → 화면 전환 | 구현 |
| [DES-UI-03](#des-ui-03-터치-제스처--구현) | 터치 제스처 | 탭·스와이프·끌기·길게·2초 누름 | 구현 |
| [DES-UI-04](#des-ui-04-경고-판정--구현) | 경고 판정 | 조건·기본값·히스테리시스 2% | 구현 |
| [DES-UI-05](#des-ui-05-그리기--구현) | 그리기 | LovyanGFX 스프라이트, efontKR 서브셋 | 구현 |
| [DES-UI-06](#des-ui-06-화면-켜짐밝기취침-모드--구현-실물-미확인) | 화면 켜짐·밝기·취침 모드 | 유지 시간·밝기·취침 시간대 | 구현 (실물 미확인) |
| [DES-UI-07](#des-ui-07-공장-초기화--구현-실물-미확인) | 공장 초기화 | 2초 누름 → 설정 삭제 → 설정 모드 | 구현 (실물 미확인) |
| [DES-NET-01](#des-net-01-wi-fi설정-모드--구현-실물-미확인) | Wi-Fi·설정 모드 | AP `AQMON-XXXX` + 캡티브 포털 → STA | 구현 (실물 미확인) |
| [DES-NET-02](#des-net-02-장비-idmdns--구현) | 장비 ID·mDNS | MAC 끝 2바이트 → `aqmon-1a2b.local` | 구현 |
| [DES-NET-03](#des-net-03-http-api--구현--스키마-단일-기준) | HTTP API | **API 스키마 단일 기준** | 구현 |
| [DES-NET-04](#des-net-04-이벤트-푸시--구현) | 이벤트 푸시 | 센서 상태 변화 → 허브 `POST /push` | 구현 |
| [DES-NET-05](#des-net-05-허브-시각--구현-허브실물-미확인) | 허브 시각 | `/api/subscribe`의 `time`으로 시각 맞춤 | 구현 (허브·실물 미확인) |
| [DES-NET-06](#des-net-06-ota--구현-본-보드-envesp32는-2026-12-04부터-기기-확인-필요) | OTA | ArduinoOTA, 비밀번호 = API 토큰 | 구현 (기기 확인 필요) |
| [DES-NET-07](#des-net-07-허브-연결-판정--구현) | 허브 연결 판정 | 창 = max(폴링 간격 × 2, 120초) | 구현 |
| [DES-NET-08](#des-net-08-wi-fi허브-연결-끄기--구현-040-dev-실물-미확인) | Wi-Fi·허브 연결 끄기 | 설정 `wifi_enabled`·`hub_enabled`, 허브 끔은 허브 요청 503 | 구현 (0.4.0-dev, 실물 미확인) |
| [DES-SEC-01](#des-sec-01-api-토큰--구현) | API 토큰 | 16진 32자, 상수 시간 비교 | 구현 |
| [DES-SEC-02](#des-sec-02-비밀값-암호화--구현-실물-미확인) | 비밀값 암호화 | AES-256-GCM으로 NVS 저장 | 구현 (실물 미확인) |
| [DES-SEC-03](#des-sec-03-토큰-오답-제한--구현) | 토큰 오답 제한 | 60초에 5번 넘으면 60초 잠금 | 구현 |
| [DES-SEC-05](#des-sec-05-허브-연결페어링-창--구현-실물-미확인) | 허브 연결(페어링) 창 | 2분 창에서 토큰 한 번 건넴 | 구현 (실물 미확인) |
| [DES-SEC-04](#des-sec-04-평문-http-위험-고지--구현-문서) | 평문 HTTP 위험 고지 | README·설치 문서에 경고 문구 | 구현 (문서) |
| [DES-ST-01](#des-st-01-드라이버-구성--구현-허브-미확인) | 드라이버 구성 | `edge-driver/` 파일 구성·시험 | 구현 (허브 미확인) |
| [DES-ST-02](#des-st-02-검색기기-구분--구현) | 검색·기기 구분 | mDNS `_aqmon._tcp`, DNI `aqmon-<id>` | 구현 |
| [DES-ST-03](#des-st-03-폴링오프라인재검색--구현) | 폴링·오프라인·재검색 | 30초 폴링, 3번 실패 → 오프라인 | 구현 |
| [DES-ST-04](#des-st-04-push-서버구독--구현) | push 서버·구독 | cosock 서버 + 1시간마다 구독 | 구현 |
| [DES-ST-06](#des-st-06-허브-연결페어링토큰-선택다시-구독--구현-허브-확인-예전-펌웨어-404) | 허브 연결·토큰 선택·다시 구독 | 토큰 자동 받기, 구독 유실 감지 | 구현 (허브 확인) |
| [DES-ST-05](#des-st-05-capability-매핑--구현) | capability 매핑 | 측정값 → 표준·커스텀 capability | 구현 |
| [DES-DATA-01](#des-data-01-그래프-기록--구현-실물-미확인) | 그래프 기록 | 10분·1시간·24시간 3단 (30일은 0.3.2에서 삭제) | 구현 (실물 미확인) |
| [DES-DATA-02](#des-data-02-설정-저장--구현) | 설정 저장 | TLV + CRC, 쓰기 지연 | 구현 |

## 1. 시스템 (SYS)

### DES-SYS-01 시스템 구조·통신 구성 — 구현

센서·터치·TFT를 ESP32(NodeMCU-32S)가 묶고, Wi-Fi LAN으로 허브 v3의 Edge 드라이버와 통신함.

만족: REQ-SYS-01·03·04 · 결정: DEC-SEN-01, DEC-NET-03

```
[센서·터치] ─I2C/UART/SPI─ [ESP32(NodeMCU-32S) 펌웨어 + TFT] ─Wi-Fi/LAN─ [SmartThings Hub v3: Edge 드라이버] ─ SmartThings 앱

                    [SmartThings Hub v3]
                            │ Wi-Fi (HTTP 폴링, mDNS, 이벤트 즉시 전달, 허브 시각)
 I2C (SDA 21, SCL 22) ── [NodeMCU-32S] ── UART1 (RX 16 수신 전용, 9600bps) ── ZE07-CO
  SEN68  0x6B               │     ── VSPI (SCK 18, MOSI 23, MISO 19, CS 27, DC 26, RST 25) ── TFT, 백라이트 PWM 32, 터치 (CS 33, IRQ 4)
  SCD41  0x62               │
  SHT45  0x44               ├── ADC1 (GPIO 34 ← 5V 분압, GPIO 35 ← 센서 3.3V 분압)
                            └── USB-UART (CP2102/CH340, UART0) ── 디버그 로그, 펌웨어 업로드
```

- MCU: **NodeMCU-32S** (DEC-HW-14) — 상세 DES-HW-07
  - ESP-32S 모듈 = 클래식 ESP32, 4MB 플래시, PSRAM 없음, USB-C 변형 (2026-12-04)
- 펌웨어: PlatformIO + Arduino (espressif32 7.1.3), ESPHome 안 씀
- 클라우드·인터넷 서비스 호출 없음. 시각도 허브에서 받음 (DES-NET-05)
- UART: UART1만 씀. 로그는 UART0 → 보드 USB-UART 칩
- SPI: TFT와 터치(XPT2046)가 VSPI 공유, CS로 구분
  - 터치 ≤2.5MHz, TFT 40MHz부터

<details><summary>지난 안: ESP32-S3-DevKitC-1-N8R8 (2026-12-04까지)</summary>

- I2C 1·2, SPI2 12·11·8, TFT CS 10·DC 9·RST 14·백라이트 13, 터치 21·39, ADC 4·5, 네이티브 USB CDC
- 표는 DES-HW-03 옛 표

</details>

### DES-SYS-02 펌웨어 모듈 구성 — 구현

하드웨어 무관 로직은 `firmware/lib/`에 두고 `pio test -e native`로 시험함. 하드웨어 어댑터는 `firmware/src/`.

만족: REQ-SYS-03

| 모듈 | 역할 | 시험 |
|---|---|---|
| `lib/sensors` | 센서 드라이버·SensorHub (DES-SEN-01) | `test_sensors` |
| `lib/ze07` | ZE07-CO UART 파서 (DES-SEN-04) | `test_ze07` |
| `lib/sensirion_data` | SEN68·SCD41 응답 해석 (bring-up 공용) | `test_sensirion_data` |
| `lib/i2c_check` | 풀업·버스 붙잡힘 점검, 9펄스 복구 도우미 | `test_i2c_check` |
| `lib/ui` | 등급·경고 판정, 메뉴 상태 머신, 터치 영역, 화면 로직, 패널 판별 | `test_ui`, `test_menu` |
| `lib/touch` | 터치 제스처 | `test_touch` |
| `lib/history` | 그래프 기록 3단 (10분·1시간·24시간, DES-DATA-01), 단마다 점 버퍼 할당 (`setTierAllocator`) | `test_history` |
| `lib/sysstat` | 여유 힙 최근 24시간 최소·최대 (`MinMaxWindow`, 1시간 칸 24개, millis 넘침 안전, 2026-12-06) | `test_sysstat` |
| `lib/settings` | 설정 직렬화·쓰기 지연 (DES-DATA-02) | `test_settings` |
| `lib/secure_store` | 비밀값 암호화 층 (DES-SEC-02) | `test_secure_store` |
| `lib/api` | HTTP API 처리 (DES-NET-03) | `test_api` |
| `lib/net_logic` | Wi-Fi·설정 모드·재연결·장비 ID·시각 맞춤 규칙, 제한 시간 송신 `BoundedSend`·`SendStats`·`LogThrottle` (DEC-NET-08, fw 0.3.2) | `test_net` |
| `lib/power_monitor` | 전압 평균·최저/최고·경고 (DES-PWR-03) | `test_power` |
| `lib/bridge` | 센서 값 → 화면 스냅샷 변환 | `test_bridge` |
| `src/main.cpp` | 조립: 센서·터치·화면·네트워크·워치독 | 빌드 (본 보드 `env:esp32`, 옛 S3 `env:esp32s3`) |
| `src/display/` | LovyanGFX 그리기 (DES-UI-05) | 빌드 |
| `src/net/` | Wi-Fi·mDNS·HTTP 서버·OTA·푸시 어댑터 | 빌드 |
| `src/sensors/arduino_sensors.h` | I2C·UART 실물 어댑터 | 빌드 |
| `src/storage/` | NVS·LittleFS 어댑터 | 빌드 |
| `src/power/voltage.*` | ADC 어댑터 | 빌드 |
| `src/bringup/` | 시험 펌웨어 `env:esp32_i2cscan`·`esp32_tfttest` (본 보드), `env:i2cscan`·`tfttest` (옛 S3)·`nodemcu` (ESP8266) (DES-HW-06) | 빌드 |

### DES-SYS-03 워치독·재부팅 기록 — 구현

ESP-IDF task watchdog 5초로 `loop`를 감시하고, 리셋 횟수를 NVS에 기록함.

만족: REQ-SYS-08·09

- 감시: task watchdog 5초. 터치 보정·OTA 동안은 끔
- 기록: 리셋 이유·부팅·저전압·워치독 횟수를 NVS에 셈
- 표시: `/api/info`(`reset_reason`, `boot_count`, `brownout_count`, `watchdog_count`)와 기기 정보 화면

## 2. 센서 (SEN)

### DES-SEN-01 센서 드라이버 구조 — 구현

센서마다 막지 않는(non-blocking) 상태 머신을 두고 `SensorHub`가 묶음.

만족: REQ-SEN-01·08·09·12·16 · 결정: DEC-SEN-01

- 버스 추상화: I2C·UART `bus.h` + 가짜 버스 `fake_bus.h`로 native 시험
- 실물 어댑터: `src/sensors/arduino_sensors.h` (`setupSensors()`)
- 상태: `Missing / Warmup / Ok / Error`
- `SensorHub`: `Readings` 묶음, `scanI2c()`(I2C ID 스캔), 상태 변화 콜백(→ 이벤트 푸시 DES-NET-04), 드라이버별 `stats()`
  - `stats()` 항목: 성공·NACK·CRC·타임아웃·재초기화
  - `stats()`는 `/api/info`의 `link`로 내보냄 (REQ-SEN-16, DES-NET-03)
  - API 상세는 `docs/dev-split.md` §2

| 센서 | 측정 주기 |
|---|---|
| SEN68 | 1초 |
| SCD41 | 30초 (저전력 주기) |
| SHT45 | 2초 (고정밀) |
| ZE07 | 1초 (주동 업로드) |

- 값 사용: 화면·API는 센서 최신값, 그래프는 1분 평균 (DEC-SEN-06)
- 대표 온습도: SHT45 (REQ-SEN-03)
- 오류 상태 값: null / "--"
- SEN68 상태 레지스터 경고: 값 유지 + 상태만 오류
- 시작 때 읽는 ID: SCD41 변종(`get_sensor_variant` 0x202F)·시리얼, SEN68 제품명·시리얼, SHT45 시리얼

### DES-SEN-02 SCD41 설정 순서 — 구현

고도·ASC를 부팅마다 보내고 저전력 주기로 측정, FRC는 400~2000ppm만 받음.

만족: REQ-SEN-04·05·06 · 결정: DEC-SEN-03, DEC-SEN-08

- 시작 순서: stop → `set_sensor_altitude`(설정 `altitude_m`) → ASC 켜기 → 시리얼·변종 → 저전력 주기 측정 시작
  - 기압 센서 없음
  - 고도·ASC는 부팅마다 보내고 persist 안 함
- FRC
  - 측정 시작 3분 뒤부터만
  - 기준 400~2000ppm (드라이버·메뉴·API 같은 범위, DEC-SEN-08)
  - 비동기, 보정량 반환 → `/api/info`의 `frc`
- 진품 검증 절차 (DEC-SEN-02): 0x62 → 변종 → single-shot(0x219D, SCD41 전용) → 실외 10분 약 420ppm → 입김 수천 ppm

### DES-SEN-03 센서 오류 복구 — 구현

3번 연속 실패 → 오류 → I2C 9펄스 버스 복구 → 5초 뒤 재초기화. 재부팅 없음.

만족: REQ-SEN-10 · 결정: DEC-HW-06

### DES-SEN-04 ZE07-CO 파서 — 구현

ZE07-CO 주동 업로드 9바이트 프레임을 해석함 (Winsen 매뉴얼 v1.7).

만족: REQ-SEN-11

- 통신: 9600bps, 9바이트 프레임
- 농도 = (High×256+Low)/10^소수점 (ZE07은 ×0.1ppm)
- 체크섬 = 바이트 1~7 합의 2의 보수
- 재동기화: 잡음·끊긴 프레임·데이터 안의 0xFF
- 5초 무응답 → 오류
- 예열: 전원 인가 후 3분 (매뉴얼 사양). 처음 쓰는 모듈은 5분 이상 권장
- 질의응답 모드는 안 씀 (ZE07 RXD 미연결, DEC-HW-09)

### DES-SEN-05 SEN68 설정·자동 팬 세정 — 구현 (실물 미확인)

시작 때 온도 오프셋을 적용해 연속 측정하고, 가동 7일(기본)마다 자동 팬 세정함.

만족: REQ-SEN-02·07·13·15 · 결정: DEC-SEN-04, DEC-SEN-07

- 시작: 온도 오프셋 `sen68_temp_offset_c` (−10~10°C) 적용 → 연속 측정
- 측정을 끄지 않음 (세정 때만 예외)

**자동 팬 세정** (드라이버 구현 2026-12-03)

- 조건: 세정 뒤 누적 가동시간이 주기(기본 7일, 1~30일)가 되고 SEN68이 Ok
- 순서: stop `0x0104` → 1400ms → `start_fan_cleaning` `0x5607` → 10.5초 → start `0x0021`
- 세정 중: 상태 '예열', 값은 마지막 값 유지
- 명령 실패: 3번 재시도 → 초기화부터 (측정 다시 시작) + 1시간 뒤 재시도
- 저장: 마지막 세정 시각(epoch, 모르면 0)과 세정 뒤 누적 가동시간
  - `SensorHub::takeFanCleanSave()`로 통합 쪽이 NVS에 저장
  - 저장 시점: 세정 직후 · 거꾸로 계산 때 · 가동 1시간마다
  - 부팅 때 `HubConfig.fan_clean`으로 되돌림
- 허브 시각 전에 세정했으면: 같은 부팅 안에 `hub.setClock()`을 받을 때 거꾸로 계산
  - 그 전에 재부팅되면 일시 '모름' + 누적 가동시간
- 꺼져 있던 시간은 주기에 세지 않음

**데이터시트 확인** (SEN6x v1.0 2026-10, [docs/datasheets](../datasheets/README.md))

- `start_fan_cleaning`: idle에서만, 팬 최대 10초 후 자동 정지, 10초 이상 기다린 뒤 측정 시작 (§4.8.23)
- stop 실행 1400ms (§4.8.2)
- VOC 알고리즘 상태는 stop/start 사이에 유지 (§4.8.28)
- **SEN6x 권장 세정 주기와 NOx 상태 유지는 데이터시트에 없음**
  - 7일은 SEN5x 기본값 유지
  - NOx는 세정 뒤 다시 나올 때까지 '예열'[^sen-link]

## 3. 전원 (PWR)

### DES-PWR-01 전원 트리 — 설계 (실측 필요)

보드 USB-C로 받은 5V를 보드 5V/VIN 핀에서 레인 5V로 꺼내, AMS1117 센서 레일·ZE07·TFT에 나눔.

만족: REQ-PWR-01·02 · 결정: DEC-PWR-02, DEC-PWR-04, DEC-PWR-05, DEC-PWR-08

```
시험 단계 (지금): 5V 2A 충전기 ──USB-C──> NodeMCU-32S 보드 USB-C 포트 ①
   ├──> 보드 LDO ② ──> MCU 3.3V 레일 (ESP32)
   └──> 보드 5V/VIN 핀 (출력) ──> 레인 5V 단 ── 1000µF ③
          ├──> AMS1117-3.3 모듈 ──> 레인 3.3V 단 ── 1000µF ──> 센서 3.3V 레일 ──> SEN68, SCD41, SHT45
          ├──> ZE07-CO Vin
          └──> TFT 모듈 VCC ④ ──> 모듈 자체 3.3V 레귤레이터 ──> TFT+백라이트 (DEC-PWR-07)
```

- USB-C 전원 브레이크아웃은 쓰지 않기로 함 (DEC-PWR-08, 2026-12-05)[^pwr-bo-old]

- ① 2026-12-04 DEC-HW-14. 왼쪽 옆벽 USB-C 구멍으로 앵글 플러그 (DES-HW-01)
- ② 원판은 AMS1117-3.3 약 800mA, USB-C 변형은 실물 확인 필요
- ③ 레인 = 눕힌 6핀 암 핀헤더 5단 + 세운 띠 (DES-HW-01)
- ④ 듀폰, 레인 칸 4 5V 단 · GND 단 (DES-HW-01). 2026-12-05 사용자, J1 점퍼 열림 확인됨
- 그림에서 뺀 옛 값은 각주[^pwr01-old]
- NodeMCU-32S USB VBUS ↔ 5V/VIN 핀 경로: **실측 필요**
  - 다이오드·퓨즈 유무와 0.72A에서의 전압 강하 (보드 회로가 변형마다 다를 수 있음)
  - 다이오드가 있으면 5V 레인이 그만큼 낮아져 AMS1117 드롭아웃 여유(DES-PWR-02)가 줄어듦
- 어댑터: 5V 2A 권장 (최소 1A). PC USB 2.0 포트(500mA)는 피크에서 부족할 수 있음
- 큰 캡은 수 ms 강하만 메움 → 짧고 굵은 케이블
- 강하 확인: NodeMCU A0 기록(`[vbus]` 최저값)과 DES-PWR-03

<details><summary>지난 안: ESP32-S3-DevKitC-1 (2026-12-04까지)</summary>

- USB 포트 → 온보드 LDO SGM2212 800mA → 보드 5V 핀. 구성은 같음

</details>

### DES-PWR-02 센서 레일 분리 — 설계

센서 레일(AMS1117 모듈)과 MCU 레일(보드 LDO)을 잇지 않아 Wi-Fi 송신·백라이트 전류 변동을 막음.

만족: REQ-PWR-03 · 결정: DEC-PWR-06 (DEC-PWR-03 대체)

- 접지: GND 공통, USB GND 근처 한 점 접지

**AMS1117-3.3 모듈**

- 핀: GND·OUT·VIN (2.54mm). 앵글 핀헤더(콘덴서 면 쪽, 핀 VIN·VOUT·GND 실물 확인) 그대로 씀
- 크기: 모듈 12.5 × 8.3 × 4 (실측 2026-12-05)[^ams-size]
- 장착: 모듈을 세워 (PCB ⟂ 판1) 레인 5단 한 덩어리 맨 위 칸 6의 GND·3.3V·5V 단에 오른쪽에서 꽂음 (DEC-PWR-06)[^ams-mount-old]
  - 레인 5단 = 눕힌 6핀 암 핀헤더 5단, 아래부터 GND·3.3V·5V·SCL·SDA
  - 배치안 `docs/lane-socket-option.svg`
- 모듈에 있는 것: 0805 세라믹 캡 4개(입력·출력), 전원 LED(D1 + R1 1kΩ, 약 1mA)
  - LED 빛이 거슬리면 D1을 떼어냄
- 드롭아웃: 약 1.0V (320mA) → VIN 4.3~4.4V 이상이면 3.3V 유지
  - 보드 5V 핀 4.7~4.9V라 여유 0.3~0.5V
  - 5V 측정으로 확인: NodeMCU-32S GPIO 34 (옛 S3 IO4)
- 발열: 평균 0.14W, 방열판 불필요

**캡**

- 출력 캡: 모듈 세라믹만 있으면 ESR이 너무 낮아 발진할 수 있음
  - → 레인 3.3V 단 (AMS1117 VOUT 칸 바로 옆 띠 뒤)에 1000µF 일반 전해 (저ESR 고분자 아님)[^cap-out-old]
  - ESR을 채우고 부하 변동도 완충함
  - 10µF 탄탈은 기본으로 달지 않음. VER-PWR-03에서 3.3V 잡음이 30mV p-p를 넘거나 발진하면 OUT–GND에 추가
- 전해 캡: 16V **1000µF ×2** (Ø10.3 × 17.5 실측, 2026-12-05 사용자, DEC-PWR-05)[^cap-old]
  - 레인 5V 단 1개 · 3.3V 단 (AMS1117 출력) 1개
  - 판 1 띠 왼쪽에 세로로 눕혀 다리를 띠 뒤 해당 단에 납땜
- 100nF: 각 단에는 생략 (2026-12-05 사용자: 모듈·보드에 디커플링 있음). 3.3V 잡음 실측에서 문제 있을 때만 추가
- **100nF는 ADC 2곳만** (IO34·IO35, DES-PWR-03): 분압 50kΩ 출력이라 ADC 샘플 순간 전하 공급
- 센서 보드에 100nF가 없으면 센서 VDD–GND에 추가 (SCD41 리플 30mV p-p, VER-PWR-03에서 확인)

**SEN68 전원 핀**

- 핀 1 VDD, 2 GND, 3 SDA, 4 SCL, 5 GND, 6 VDD → VDD 2개·GND 2개 모두 연결

### DES-PWR-03 전압 측정 — 구현 (분압 저항 없으면 "--")

5V 레인과 센서 3.3V를 100kΩ/100kΩ로 나눠 ADC1(GPIO 34·35)로 1초마다 잼.

만족: REQ-PWR-04~07, REQ-UI-01 · 결정: DEC-PWR-01

| 측정 | 분압 | 핀 (NodeMCU-32S) | 핀 전압 |
|---|---|---|---|
| 5V 레인 | 100kΩ/100kΩ | **GPIO 34** (ADC1_CH6) | 약 2.5V |
| 센서 3.3V | 100kΩ/100kΩ | **GPIO 35** (ADC1_CH7) | 약 1.65V |

- 본 보드 NodeMCU-32S (2026-12-04 DEC-HW-14). 옛 S3는 GPIO 4 (ADC1_CH3)·GPIO 5 (ADC1_CH4)
- 각 ADC 핀에 100nF. 34·35는 입력 전용 핀
- ADC1만 씀 (ADC2는 Wi-Fi와 충돌)
- 읽기: 감쇠 11dB, `analogReadMilliVolts()` × 2, 16회 평균, 1초마다. 부팅 후 최저·최고
- 정확도: 클래식 ESP32 ADC는 S3보다 비선형이 큼
  - 11dB 감쇠 위쪽(약 2.5V 이상)·아래쪽 끝에서 오차가 큼
  - 5V 분압 2.5V가 그 경계 → ±2% 기준(DEC-SYS-02)을 맞추려면 `v5_scale` 보정이 필요할 수 있음 (실측 필요)
- 경고: 5V < 4.75V, 센서 3.3V가 3.20~3.40V 밖
- 보정 배율: `v5_scale`·`v33_scale` (멀티미터 실측)
- 분압기 장착 빌드 플래그: `-DAQ_HAS_VSENSE=1`
  - 본 보드 `env:esp32`는 지금 `AQ_HAS_VSENSE=0` (분압기 미장착)이라 전압이 "--"
  - 분압기를 달면 플래그를 켬
- 코드: `lib/power_monitor`, `src/power/voltage.*`

### DES-PWR-04 전류 예산 — 분석 (실측 필요)

5V 피크 약 0.72A, 평균 약 0.15~0.27A → 5V 2A 어댑터로 충분함.

만족: REQ-PWR-02

| 장치 | 레일 | 평균 | 피크 | 근거 |
|---|---|---|---|---|
| SEN68 | 센서 3.3V | 75mA | 약 110mA (팬 기동, 가정) | Sensirion 사양. 피크는 SEN5x 값 준용 |
| SCD41 | 센서 3.3V | 3.2mA (저전력 30초) | 175mA (최대 205mA) | 데이터시트 |
| SHT45 | 센서 3.3V | 0.1mA 미만 | 약 1mA | |
| **센서 레일 합** | AMS1117 | **약 80mA** | **약 320mA** | SCD41+SEN68 동시 가정 |
| ESP32 (NodeMCU-32S) | MCU 3.3V | 40~100mA | 약 340mA (Wi-Fi 송신) | S3 때 값 준용, 클래식 ESP32 송신 피크도 비슷한 수준 (실측 필요) |
| TFT 패널+백라이트 | **5V (레인) → TFT 모듈 자체 3.3V 레귤레이터** (DEC-PWR-07)[^tft-rail] | 꺼짐 0 / 켜짐 30~80mA | 80mA | 실측 필요 |
| **MCU 레일 합** | 보드 LDO | **40~100mA**[^mcu-sum] | **약 340mA**[^mcu-sum] | TFT가 5V로 옮겨 빠짐 |
| ZE07-CO | 5V | 수 mA | 10mA 이하 추정 | 매뉴얼 미표기 |
| **5V 합** | 5V | **약 0.15~0.27A** | **약 0.72A** | 선형 LDO라 5V 전류 ≈ 3.3V 합[^5v-sum] |

| 공급 장치 | 정격 | 요구 (최악) | 판정 |
|---|---|---|---|
| USB 어댑터 5V | 2A 권장 (최소 1A) | 0.72A | ✅ |
| NodeMCU-32S USB-C → 5V/VIN 핀 경로 | 보드 정격 확인 필요 | 0.72A | ⚠️ 실측 (다이오드·퓨즈 전압 강하) |
| NodeMCU-32S 보드 LDO (원판 AMS1117-3.3, 변형은 확인 필요) | 약 800mA | 340mA (TFT 5V로)[^mcu-sum] | ✅ 예상 (평균 약 0.26W, 실물 부품 확인 필요). 옛 S3는 SGM2212 800mA |
| AMS1117-3.3 모듈 | 800mA | 320mA | ✅ (평균 0.14W, 드롭아웃 여유 0.3~0.5V) |

## 4. 하드웨어 (HW)

### DES-HW-01 케이스·배치 (3면 Z접기 판 + 포맥스 케이스, 폴드 판 초안 5) — 설계

부품을 3장의 Z접기 판(판 1·2·3)에 달고 포맥스 3T 케이스에 끼움. 현재 기준은 폴드 판 초안 5 (생성기 현재 값, 2026-12-09 3T·엔드밀 Ø2.7 반영 76f909e, 2026-12-12 가공 보정 규칙 DEC-HW-21·도면 v2 cc7238e·16952de)[^case-3t].

만족: REQ-HW-03·04·05·07 · 결정: DEC-HW-10 (초안 4 DEC-HW-04 대체), DEC-HW-13 (포맥스 CNC·슬라이드 끼움, 초안 5 보충), DEC-HW-14 (본 보드 NodeMCU-32S), DEC-HW-15 (고정: 접착·끼움), DEC-HW-16 (받침판 덧판·인서트), DEC-HW-17 (공구 지름·도그본), DEC-HW-20 (3T·Ø2.7), DEC-HW-21 (가공 보정 규칙), DEC-HW-08, DEC-HW-11

| 항목 | 값 (mm, 폭 × 높이 × 깊이) |
|---|---|
| 케이스 안쪽 | **51 × 86 × 63.2** |
| 케이스 바깥 | **57 × 99 × 66.2** (높이 = 몸통 92 + 발 7)[^case-old][^case-fab] |
| 재료 | Z접기 판·케이스 판·TFT 받침판·덧판·SCD41 받침 모두 포맥스 3T (DEC-HW-20) |
| 공구 | 엔드밀 Ø2.7 (업체 확인 2026-12-09), 실제 절삭 약 Ø3.0 (시험 조각 실측, DEC-HW-21) |
| 무게 | 약 63g (어림, 포맥스 판만) |
| 판 순서 (앞 → 뒤) | TFT 받침판 · 판 1 (NodeMCU-32S·레인) · 판 2 (ZE07·SCD41) · 판 3 = 뒷면 (SEN68·SHT45) |
| 판 2 ↔ 판 3 틈 | 23.3 |

#### 현재 기준: 폴드 판 초안 5 (2026-12-05 갱신, 생성기 현재 값)

**그림·생성기**

- 도면 판: `docs/draft/v2/` = 현재 (가공 보정 반영), `docs/draft/v1/` = 보정 전·시험 조각 실측 전 (커밋 4a98b63 출력 보존). 생성기는 v2만 만듦
- `docs/draft/v2/fold-panel-top.svg`: Z접기 판 펼친 평면도
- `docs/draft/v2/fold-panel-wiring.svg`: 배선
- `docs/draft/v2/case-fold-assembly.svg`: 평면·정면·측면 단면, 바닥·뚜껑, 옆벽, 앞벽, TFT 받침판, 핑거 조인트, 깊이 쌓기 표, 겹침 검사
- `docs/draft/v2/case-sheet-layout.svg`: 포맥스 200 × 300 한 장 배치
- 생성 `docs/gen_fold_case_draft.py`: 치수는 맨 위 상수, 실행하면 깊이 쌓기·겹침 검사도 출력
- 부품 치수 기준: `docs/parts/<부품>/README.md`
  - 공식 값 우선, 자리·창·구멍은 + 여유 0.2, 가정 값 부품은 한쪽 0.2
  - 생성기에 상수로 옮겨 적음 (import 안 함)
  - 그림 각주: 1) 그림 추정 2) 사진 추정 3) 가정 4) 해석 5) 계산

**케이스 판**

- 발: 앞벽·옆벽을 바닥 아래로 7 연장, 앞벽 가운데 사다리꼴 따냄 (바닥 통기구 공기 입구)
- 조인트: 케이스 판끼리 핑거 조인트 (톱니 깊이 3 = 판 두께, 받는 노치 자를 선 한쪽 −0.2 → 실제 ≈ 톱니, DEC-HW-21)[^fj-v2]
- 고정 (DEC-HW-15): 앞벽·옆벽·바닥 = 포맥스 접착제로 붙인 통, 뚜껑·Z판 묶음·TFT 받침판 = 끼움 (뺄 수 있음)
- 뒷벽 없음: 판 3이 장치 뒷면 (센서 창이 바로 바깥)
  - 옆벽·바닥·뚜껑은 판 3 뒷면보다 뒤로 3.5 더 나옴 (슬라이드 홈 살, 도그본 포함)[^ext-old]
- 통기구: 뚜껑·바닥 7개 × 2줄, 폭 2.7 (= 공구 지름), 사이 살 3.7, X 4.95~46.05[^vent-old]
  - 판 2 ~ 판 3 사이: 2.7 × 15 (Z 37.55~52.55)
  - 앞 칸 (TFT 받침판 ~ 판 1, NodeMCU·AMS1117 열): 2.7 × 7.6 (Z 15.90~23.50, 2026-12-05 추가, 2026-12-12 슬롯 실제 끝 기준 살 3.7로 다시 계산)[^vent-v2]
- 판 끼움 (DEC-HW-13)
  - 옆벽 위 끝 노치에 귀(길이 10), 뚜껑이 귀를 누름
  - 판 ↔ 옆벽 틈 0.1[^gap-old], 슬롯·노치 두께 방향 틈 0 (DEC-HW-21)
  - 바닥·뚜껑 슬롯에 혀
  - 옆벽 노치 3곳 (앞에서 Z, 자를 선): TFT 받침판 9.15~11.85, 판 1+2 27.60~33.20, 판 3 56.85~59.55[^notch-old]
  - **가공 보정 규칙** (DEC-HW-21, 2026-12-12): 실제 절삭 약 Ø3.0
    - 한 장 홈·노치 자를 선 2.7 (공구 한 번 → 실제 3.0 = 실두께 3.00, 틈 0), 두 장 5.6 (→ 6.0)
    - 슬롯 자를 선 21.2 × 2.7 (판 3·받침판)·21.1 × 5.6 (판 1+2), 실제 21.5 × 3·21.5 × 6
    - 판 끝이 앉는 닫힌 홈 끝·귀 노치 바닥은 0.75 더: 귀 노치 깊이 자를 선 10.75 (귀 10), 옆벽 바닥 혀 구멍 8.22 × 2.7
    - 깊이 방향 보정 0, 크기가 중요한 구멍 = 원하는 실제 − 0.4, USB-C·통기구·바깥선 보정 없음
- 경첩·선 따냄 2 × 19.5 (오른쪽 가장자리, Y 56.5~76, 판 1·2 같이)[^groove-old]
  - 경첩 1 tesa 천 테이프와 판 사이 선 (ZE07 3가닥, QT②)이 지나감
  - 경첩 1 테이프는 판 가장자리에서 4.5 (따냄 2 + 판 면에 붙는 2.5)[^hinge1-old]

**판 1** (부품 → 앞, 2026-12-05)[^p1-old]

- **NodeMCU-32S 가로**: PCB 48.5 × 26, USB-C 포함 50, 높이 5, 양면 테이프. 아래쪽 Y 11~37
  - USB-C 끝 X 0.5로 왼쪽 옆벽을 봄
  - 안테나는 오른쪽 끝 (위 X 38.15~50.9 · Y 37~47 비움)
- **1000µF ×2 세로로 눕힘**: 왼쪽 X 0.75~11.05 (Ø10.3 × 17.5 실측)
  - 아래 5V Y 37.3~54.8 · 위 3.3V Y 57~74.5
  - 다리는 둘 사이 틈에서 띠 뒤 납땜
- **레인 5단 한 덩어리** (가운데): 눕힌 6핀 암 핀헤더 5개를 쌓음
  - 높이 Z 2.54, 단 아래부터 GND·3.3V·5V·SCL·SDA
  - 세운 PCB 띠 X 14~15.6 (띠 뒤 = 납땜 면)
  - 핀헤더 X 15.6~24.1, Y 49.1~65.6, 입구 오른쪽 (+X)
  - 칸 15/30 사용. 꽂힌 듀폰 하우징 14 (끝 X 38.1, 굽힘 5 여유)

| 레인 칸 | 꽂는 것 |
|---|---|
| 1 | NodeMCU GND·5V·SCL·SDA |
| 2 | ZE07 GND·Vin |
| 3 | QT② GND·3.3V·SCL·SDA |
| 4 | TFT GND·VCC |
| 5 | 빈 칸 |
| 6 | AMS1117 (세움, 몸통 +Y로 덩어리 밖 Y 62.9~70.7, 칸 6 SCL 단은 몸통에 막힘) |

- 분압 2조 (100k/100k, 5V → IO34 · 센서 3.3V → IO35): 레인 아래 X 16.6~30.1 · Y 39~46
- 선 경로
  - NodeMCU GND·5V: 분압 왼쪽 X 15.3·15.9로 올라감
  - SCL·SDA: 안테나 비움 왼쪽 X 34.9·36.2로 올라감
  - ZE07 TXD: 보드 IO16에 바로 납땜
- 깊이: 판 1 앞면 Z 27.4[^p1z-old]
  - 한계 = 1000µF 3.3V (TFT 왼쪽 위 덧판 뒤 15.1 + 1 + 11.3). 레인 5단 12.7 + 테이프 1 = 13.7은 받침판 뒤 12.0 + 1 + 13.7 = 26.7
- 선 교차 (그림 기준, 띠 뒤 납땜 선 제외): 판 1 12 · 판 2 0

**판 2** (부품 → 뒤)[^p2-old]

- ZE07-CO: 선 따냄 반대쪽 벽 쪽 X 4.6~30, Y 59.5~81.9. 핀을 2.8로 잘라 판 2 (3T) 안에서 끝냄 (2T 때 1.8)
- SCD41 세로: 왼쪽 아래 X 0.5~13.7, Y 1~23.2, 포맥스 3T × 4 = 12 받침 위 (2T × 6에서). 덮개 ↔ 판 3 1.45

**판 3** (= 뒷면, 부품 → 앞)

- SEN68: 면 A를 판 3 창에 테이프 1, X 24.2~. 면 B ↔ 판 2 1.0
- SHT45 + SEN6x 브레이크아웃 스택: X 3.5~21.3, Y 30~55.4. 핀헤더 4핀 위아래 납땜, 사이 약 5
- 창: SEN68 팬 Ø21.5·Ø7·□8, SHT45 □7, SCD41 □10, ZE07 가스 창 Ø12 (가정)
- 판 2 ↔ 판 3 틈 23.3 = 면 B 여유 1 + SEN68 21.3 + 테이프 1
- 판 2·판 3 부품은 정면에서 겹치지 않게 배치 (생성기 겹침 검사)

**STEMMA QT 케이블** (2026-12-05 사용자)

- 둘 다 **암 - 점퍼핀 수 200mm**, QT-QT 케이블은 안 씀[^qt-old]
- 남는 길이 처리는 생성기 출력과 같음

| 케이블 | 연결 | 경로 계산 | 남는 길이 |
|---|---|---|---|
| QT① | 브레이크아웃 → SCD41 (점퍼 끝 잘라 납땜) | 72 + 15 % = 83 ≤ 200 | 약 128, 잘라 냄 |
| QT② | 브레이크아웃 → 레인 칸 3 (점퍼 핀 꽂음, 경로 경첩 2 → 판 2 → 경첩 1 그대로) | 121 + 판1 칸까지 10 = 131 + 15 % = 151 ≤ 200 | 약 69, 묶어 정리 |

**전원·업로드 플러그**

- 왼쪽 옆벽 USB-C 구멍 12.8 × 6.9, 중심 Y 24 · Z 23.2 (판 1 깊이에 따라 옮김)[^usbz-old]. 보정 없이 유지 (2026-12-12 사용자: 시험 조각 실제 13.10 × 7.25에 다른 USB-C 케이블도 충분히 들어감)
  - 일반 USB-C 플러그 몸통 12.4 × 6.5 가정 + 0.2/쪽
  - 끝까지 들어감 (생성기 검사): 몸통이 벽 3 + 리셉터클 입구 0.5 = 3.5 들어가 입구에 닿음, 몸통 길이 20 (가정) → 밖에 16.5, 금속 혀 6.65 ≤ 리셉터클 깊이 7.3 (가정), 몸통 앞 ↔ PCB 끝 1.5
  - 앵글 케이블을 사면 몸통 실측 후 고침
- BOOT/EN 구멍 없음 (판을 빼서 누름)

**TFT 받침판** (감압식 저항막 터치를 누를 때 휘지 않게)

- 포맥스 3T를 TFT SD 슬롯 윗면에 댐 (Z 9.0~12.0)
- 고정: 양 옆벽 노치에 귀로 위, 바닥 슬롯 혀로 아래를 잡음
- 핀헤더 위 유지 (180° 장착) → 핀헤더 창: 장원형 X 8.09~42.91 (자를 선, 2026-12-12 원하는 실제 − 0.4) × 높이 2.8 (≥ 공구 2.7, 핀 줄 가운데, 양 끝 반원)[^pinwin-old]
  - 받침판 앞면은 헤더 플라스틱 뒤라 핀과 핀 끝 납땜 선만 지남 (선은 판 뒤로 곧게)
  - 인서트 구멍 **Ø4.2** (2026-12-12 확정) ↔ 창 살 1.81 (≥ 1.5), 실제 약 1.41 (구멍 커짐 포함)
- TFT 고정: 받침판에 M3 볼트 4[^tft-nut-old]
  - **뒤에서 박은 M3 × 8 황동 인서트** (인두 열 압입, 2026-12-12 에폭시에서 DEC-HW-16, 가정 길이)가 SD 슬롯 높이 3.4만큼 앞으로 나와 스페이서 역할[^ins-old]
  - **덧판** (DEC-HW-16): 포맥스 3T 10 × 10 ×4 (배치는 여분 포함 8장)를 받침판 뒤 인서트 둘레에 접착 (Z 12~15) → 인서트가 포맥스 6 중 4.6을 묾, 덧판 뒤 면보다 1.4 안에서 끝남 (Z 13.6)
  - 위 덧판 2장은 핀헤더 창 끝 반원을 따라 따냄 (살 1.61). 덧판 뒤 ↔ 판 1 1000µF 앞 끝 1.1 (= TFT 핀 선 Ø1.1)
  - 덧판도 포맥스 한 장 배치에서 CNC로 자름 (구멍 위치 정확)
- 조립: 받침판째 위에서 밀어 넣음 (끼움)
- 앞벽 ↔ 터치 (헛터치 방지): 액정·터치 앞면과 앞벽 안쪽 사이 틈 0.5 (가정, 노치 놀음 0.1을 빼도 0.4)[^touch-old]
  - 터치 면은 케이스 앞면에서 3.5 들어감 (앞벽 3 + 틈 0.5, 2T 때 2.5). 화면 가장자리 터치는 실물로 확인 필요
  - TFT는 받침판 인서트에만 매달리고, 누르는 힘은 받침판이 SD 슬롯으로 받음
- 앞벽: 창(보이는 영역 + 0.5/쪽, 자를 선 37.32 × 49.56 = 원하는 실제 − 0.4)만, 볼트 구멍 없음
- 핀헤더 방향은 생성기 상수 `TFT_HEADER_UP` 하나로 바꿈

**포맥스 한 장 200 × 300 배치**

- 위 두 열 (왼쪽 앞벽·옆벽 오른·옆벽 왼 / 오른쪽 판 3·판 2·판 1, 눕힘) + 아래 띠 (TFT 받침판·바닥·뚜껑, 세움), 작은 조각은 남는 칸
- 조각 33장 = 판 9 + 덧판 8 (필요 4 + 여분 4) + SCD41 받침 조각 16 (필요 4 + 여분 12). 업체가 가공 자투리를 돌려주지 않아 작은 조각도 모두 배치 (2026-12-12)
- 간격 = 공구 지름 `TOOL_D` 2.7, 사용률 70%, 가장 큰 남는 칸 9.0 × 44.0[^sheet-old]
- 도면에 실제 크기 Ø2.7 원과 "엔드밀 지름 Ø2.7 (업체 확인 2026-12-09)" (DXF LABEL 레이어, 시트 밖, 안 자름). DXF 글자 Ø는 `%%c`
- 도면 출력은 `docs/draft/` (2026-12-08 사용자, 생성기는 `docs/`). DWG는 ODA File Converter가 있으면 생성기가 DXF 옆에 `.dwg` (R2018)도 만듦 — 지금은 변환기 없어 DXF만
- **업체 도면 DXF** `docs/draft/v2/case-sheet-layout.dxf` (2026-12-05): 배치도와 같은 배치, AutoCAD R12, mm (한글 글자는 코드 페이지 ANSI_949)
  - 레이어 CUT = 자를 선 (닫힌 POLYLINE, 호는 bulge, 원은 CIRCLE), LABEL = 이름, SHEET = 원판 테두리 (자르지 않음)
  - 생성기가 다시 읽어 확인 (닫힘·시트 안·넓이 = 배치도)
  - 2026-12-05 ezdxf 1.4.5로 따로 검사 통과: audit 오류 0, 경로 77개 닫힘·자기 교차 없음, 판 사이 2.0, 지름 2 공구가 모든 구멍에 들어감 (build-manual §4.2). 2026-12-09 3T·Ø2.7 판도 audit 0 (76f909e), 2026-12-12 v2도 audit 0 (16952de)
  - 판 이름·안내는 한글 (R12 + `$DWGCODEPAGE` ANSI_949 + 글꼴 malgun.ttf)[^dxf-name], 시트 아래에 단위 mm·공구 보정 방향 (바깥선 바깥, 구멍 안) 안내

**제작성 (2026-12-05, DEC-HW-17)**

- 엔드밀 지름 Ø2.7 (업체 확인 2026-12-09) = 생성기 상수 `TOOL_D` 하나에서 계산
  - 판 간격 = `TOOL_D` 2.7, 도그본 반지름 = `TOOL_D`/2 = 1.35, 최소 절단 폭 ≥ `TOOL_D` (가장 좁은 곳 통기구 2.7)
- 도그본: 끼우는 판이 끝까지 들어가야 하는 안쪽 모서리 116곳 (2026-12-12 전 180곳)
  - 판 끝이 앉는 귀 노치 바닥·바닥 혀 구멍 끝·바닥·뚜껑 슬롯 끝은 도그본 대신 0.75 더 깎음 (DEC-HW-21)
  - 실제 공구 반지름 1.5는 모서리보다 0.15 더 나가 그대로 모서리까지 깎임
  - 원이 모서리 점을 지남. 도그본이 없으면 귀가 0.84, 톱니·혀가 1.35 떠서 뚜껑이 약 1.35 뜸 → 0
  - 폭 3.2 노치·슬롯은 양 끝 도그본이 겹쳐 바닥이 0.09 낮음 (판은 바닥판에 앉고 뚜껑이 귀를 누름)
  - 통기구·창·USB 구멍·경첩 따냄은 끼우는 판이 없어 도그본 없음
  - 도그본은 배치도·DXF(자를 선)에만, 조립도·펼친 판 그림은 생략
- 살 검사 (도그본 포함 실제 모양): 모든 판 ≥ 1.5, 케이스 판 가장자리·구멍 둘레 ≥ 3, 통기구·슬롯 사이 ≥ 3.7 (= `TOOL_D` + 1)
  - 가장 좁은 곳: 받침판·덧판 인서트 ↔ 창 1.56, 판 3 SCD41 창 ↔ 가장자리 2.0 (사용자 값), 옆벽 판 3 노치 뒤 3.0
- 톱니 ↔ 귀 노치 살 2.0 (도그본 자리 √2R = 1.41 + 0.5)[^fjm-old]

**미결·가정**

- 레인 띠·핀헤더 치수 (8.5·1.6 가정)·하우징 14·굽힘 5
- AMS1117 핀이 폭 가운데인지, 분압 패드 배치, 1000µF 다리 방향
- QT② 케이블 길이 (위)
- USB-C 플러그 몸통, USB-C 리셉터클 높이
- TFT 두께 나눔(액정 3.5)·보이는 영역·뒷면 칩 위치
- SEN68 커넥터 위치·플러그 높이
- 테이프 두께 (포맥스 3T 실두께 3.00은 2026-12-12 시험 조각 실측, 공구 지름 `TOOL_D` 2.7은 2026-12-09 업체 확인), M3 인서트 길이 8, 앞벽 ↔ 터치 틈 0.5

**남은 일**

- 위 미결 값 실측·확인 → `docs/gen_fold_case_draft.py` 상수 수정 → `docs/draft/v2/case-sheet-layout.dxf`를 업체에 (포맥스 CNC, DEC-HW-13). 시험 조각으로 가공 보정 규칙 확정 (2026-12-12, DEC-HW-21) → 다음은 v2 본 가공 요청
  - 시험 조각 도면 `docs/draft/fit-coupon.dxf`·`.svg` ← `docs/gen_fit_coupon.py` (2026-12-05): 슬롯·귀 노치·핑거·인서트 구멍·USB 구멍·통기구, 한쪽 틈 0.05~0.30 여섯 칸 (2026-12-09 0d49b2a, 공차 시험 겸함, 시트 187 × 74) (build-manual §4.2.1)
  - **2026-12-09 시험 조각 가공 주문** → 2026-12-12 실측 끝 (DEC-HW-21) (사용자, 포맥스 3T·Ø2.7, 0d49b2a 도면): 받은 뒤 실두께·홈 실제 폭·끼움 → 틈 확정 → 본 가공 요청. 측정 양식 `docs/measurements/2026-12-09-fit-coupon.md`
- 부품별 3면도 + 등각도는 `docs/parts/` (완료)
- 옛 초안 5의 `PARTS` 표·패널 CAD 계획은 폴드 판 초안으로 대체

<details><summary>지난 안: 패널 구성 (DEC-HW-10, 이전 그림 <code>case-layout-v5.svg</code> 기준 내용, 폴드 판 초안에도 이어짐)</summary>

- 이전 초안 그림 `docs/case-layout-v5.svg` (생성 `docs/gen_case_layout_v5.py`, 부품 치수는 `PARTS`·`P3_PARTS` 표)
  - 안쪽 50×86×≈41.6mm, 바깥 약 54.8×90.8×46.4mm + 받침 12mm
  - **이 그림의 MCU는 옛 ESP32-S3 보드이고 3D 프린트 케이스 기준** (그대로 둠, 폴드 판 초안 4로 대체)
  - 아래 패널 배치(어느 판에 무엇)는 폴드 판 초안에서도 같음. 단 MCU 위치·USB 방향은 위 "현재 기준"을 따름
- 앞뚜껑 = TFT (따로 고정, 패널 1과 선 11가닥)
- 패널 48×82 세 장을 펼친 띠 [TFT][1][2][3]로 두고 TFT|1 골접기, 1|2 산접기, 2|3 골접기 → 앞에서 뒤로 TFT·1·2·3
  - 패널 1 = ESP32 (왼쪽 세로, 헤더 없음, 안테나 위·옆 비움, USB 아래 받침으로) + 오른쪽 줄에 레인 기판 6줄×6구멍 (3.3V 센서·GND A·SDA·SCL·5V·GND B)·AMS1117 모듈·470µF ×4 (5V 입력 2, AMS1117 출력 1, SEN68 1)·분압 2조. 부품면이 앞 (TFT 뒷면과 ≈1mm, 절연)
  - 패널 2 SEN68·ZE07: 부품면이 뒤 (흡·배기 면, 캔이 패널 3 창으로). 판 1과 등을 맞댐
  - 패널 3 SCD41(+470µF)·SHT45를 뒤집어 달아 감지부가 창·뒷벽 통풍구를 봄. 패널 2 부품과 마주봄, SHT45는 아래 오른쪽 막힌 칸
- 핀헤더를 쓰지 않고 패드에 직접 납땜 (DEC-HW-11)
- 접는 선을 건너는 선은 실리콘 28AWG에 여유 고리, UART(ZE07 TXD → IO16)는 레인 기판을 거치지 않고 직접
- 펼치면 모든 부품면이 위로 보여 디버깅·납땜, 접어서 케이스에 넣음

**이전 초안 4 `case-layout-v4.svg` (DEC-HW-04, 초안 5로 대체)**

- 그림 `docs/case-layout-v4.svg` (생성 `docs/gen_case_layout_v4.py`, 부품 치수는 `PARTS` 표)
  - 안쪽 50×86×56mm, 바깥 약 55×91×61mm + 받침 12mm (USB 플러그 칸, 케이블 홈)
- 앞층: TFT(180° 장착) + L자 레인 기판 46×75 (왼쪽 ESP32 세로, USB 아래, 안테나 위 비움 / 오른쪽 캡·LM1117·커넥터). 칸막이
- 뒤층: SEN68(왼쪽 아래), SEN6x 브레이크아웃, SCD41, ZE07(캔을 뒷벽으로), SHT45 막힌 칸(오른쪽 아래 구석)
- 규칙
  - SHT45는 ESP32·AMS1117·TFT·SEN68 배기에서 최대한 멀리
  - SEN68 흡·배기 면(55.2×25.6)을 뒷벽에 대고 폼 개스킷, 흡기 구멍 ≥56mm², 배기 ≥148mm², 구멍이 위를 보면 안 됨
  - ESP32 안테나(PCB 끝 약 6.2mm) 둘레에 구리·캡·금속 없음

**이전 초안 3 (가로)**: `docs/case-layout.svg`

</details>

### DES-HW-02 TFT 방향·컨트롤러 판별 — 구현 (실물 미확인)

부팅 때 컨트롤러를 읽어 ILI9341/ST7789를 고르고, 화면·터치를 180° 돌림.

만족: REQ-HW-01·06 · 결정: DEC-HW-02, DEC-HW-03

- 판별: 부팅 때 RDDID(0x04)·RDDST(0x09)를 읽어 ILI9341/ST7789 선택
  - MISO 필요, 실패 시 ILI9341
  - 강제: `-DAQ_TFT_FORCE_*`
  - 색 보정: `-DAQ_TFT_INVERT_FLIP=1`, `-DAQ_TFT_BGR=1`
- 방향: `AQ_TFT_ROTATION` 기본 2 (180°), 터치 좌표도 같이 회전 (`src/display/lgfx_config.h`)
  - 거꾸로면 `-DAQ_TFT_ROTATION=0`
  - 시리얼 `[tft]` 로그
- 터치: XPT2046 저항막 (T_CLK·T_CS·T_DIN·T_DO·T_IRQ), 10ms마다 읽기, 보정값 8개는 NVS

### DES-HW-03 핀 배정 (NodeMCU-32S) — 구현

**핀 단일 기준**. 실물 확인 2026-12-03 (ZE07·전압 분압 제외).

만족: REQ-HW-01, REQ-PWR-04, REQ-SEN-01 · 결정: DEC-HW-14 (2026-12-04)

- 코드: `firmware/include/pins_nodemcu32s.h` (`-DAQ_BOARD_NODEMCU32S=1`, `env:esp32`·`esp32_i2cscan`·`esp32_tfttest`)
- 배선도: `docs/wiring-nodemcu32s.svg`

| 기능 | GPIO | 연결 |
|---|---|---|
| I2C SDA | 21 | SEN68, SCD41, SHT45 (기본 I2C 핀) |
| I2C SCL | 22 | 〃 |
| 5V 전압 (ADC) | 34 | 5V 레인 100kΩ/100kΩ 분압 → ADC1_CH6 (입력 전용) |
| 센서 3.3V 전압 (ADC) | 35 | AMS1117 출력 100kΩ/100kΩ 분압 → ADC1_CH7 (입력 전용) |
| UART RX | 16 | ZE07-CO TX (3V TTL, UART1 수신 전용) |
| TFT SCK | 18 | VSPI 기본 (터치 T_CLK 공유) |
| SPI MISO | 19 | TFT SDO + 터치 T_DO (공유) |
| TFT MOSI | 23 | (터치 T_DIN 공유) |
| TFT RST | 25 | |
| TFT DC | 26 | |
| TFT CS | 27 | |
| TFT 백라이트 (PWM) | 32 | LEDC PWM (DES-HW-05) |
| 터치 CS | 33 | XPT2046 T_CS |
| 터치 IRQ | 4 | XPT2046 T_IRQ (눌리면 LOW, 하강 에지로 화면 깨우기. 내부 풀업 가능한 핀) |
| 비움 | 13, 14, 17 | 17은 ZE07 RXD 미연결이라 비움 (DEC-HW-09) |
| 비움 (입력 전용) | 36 (VP), 39 (VN) | 풀업 없음 |
| 사용 금지 | 6~11 (내장 플래시), 0·2·5·12·15 (스트래핑. 0은 BOOT 버튼으로만 읽음, 2는 보드 LED), 1·3 (UART0 = USB-UART 로그·업로드) | |

- 남는 핀: 출력 가능 13·14·17, 입력 전용 36·39뿐 → 기능을 더하려면 핀이 빠듯함 (S3 때는 6·7·15·17·18 등 여유)
- ADC: ADC1(32~39)만 Wi-Fi와 같이 쓸 수 있음. 34·35는 입력 전용·풀업 없음이라 분압 입력에 적합

<details><summary>지난 안: 옛 표 ESP32-S3-DevKitC-1 (2026-12-04 폐기 → DEC-HW-14)</summary>

- 코드 `firmware/include/pins_esp32s3.h` (`env:esp32s3`·`i2cscan`·`tfttest`, 코드는 남아 있음)
  - 2026-12-04 리팩토링 C1에서 `pins.h`에서 분리
- 배선도 `docs/wiring-fritzing.svg`·`docs/wiring-bringup.svg`와 케이스 초안 3~5 그림(`case-layout*.svg`)은 이 S3 보드를 그린 것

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

</details>

### DES-HW-04 I2C 버스 — 구현

**I2C 주소 단일 기준**. 3.3V 레벨, 100kHz 고정.

만족: REQ-SEN-01·10 · 결정: DEC-HW-06

| 주소 | 장치 |
|---|---|
| 0x44 | SHT45 |
| 0x62 | SCD41 |
| 0x6B | SEN68 |

- 레벨: 모두 3.3V, 센서 레일·MCU 레일 GND 공통
- 속도: **100kHz 고정** (SEN6x 최대 SCL 100 kbit/s, 데이터시트 v1.0 §4.4). 400kHz 금지
- 선 길이: 20cm 이내
- 풀업: 보드별 풀업을 먼저 셈
  - 10kΩ 3개면 합성 약 3.3kΩ (1mA, 허용 3mA 안)
  - 외부 4.7kΩ는 불안정할 때만
  - 더 낮아지면 일부 보드 풀업 점퍼를 끊음

### DES-HW-05 TFT 백라이트 — 설계 (실측 필요)

LED 핀 전류를 먼저 재고, 작으면 GPIO PWM 직결, 크면 3V3_MCU 고정.

만족: REQ-UI-30·39 · 결정: DEC-HW-05

- 먼저: LED 핀을 3.3V에 물렸을 때 전류를 잼
- 약 10mA 이하: GPIO 32 (NodeMCU-32S, 옛 S3는 GPIO 13) LEDC PWM 직결
  - 지금 `env:esp32`는 `AQ_BACKLIGHT_PWM=1`로 실물 동작 중이나 전류는 미측정
- 크면: LED 핀을 3V3_MCU에 고정하고 `AQ_BACKLIGHT_PWM=0`으로 빌드
  - 밝기·취침 밝기 메뉴 숨김, 화면 끔은 패널 sleep

### DES-HW-06 시제품·bring-up — 구현

브레드보드에서 시험 펌웨어로 센서·화면을 하나씩 확인함.

만족: REQ-SEN-12 (진품 검증) · 검증 수단

- 브레드보드 830홀 2개
  - 전원부(AMS1117 모듈, 캡)는 레인 기판에 납땜, 신호선만 점퍼
  - SEN68은 SEN6x 브레이크아웃 + JST-GH 6핀 (핀 순서 1:1 확인)
  - ZE07은 좁은 핀 간격이라 소켓·암 점퍼
- 본 보드 NodeMCU-32S (DES-HW-07, 2026-12-04 DEC-HW-14) 시험 env

| env | 파일 | 확인 내용 |
|---|---|---|
| `env:esp32` | 본 펌웨어 | |
| `env:esp32_i2cscan` | `src/bringup/i2c_scan.cpp` | 풀업·붙잡힘·스캔·ID |
| `env:esp32_tfttest` | `tft_touch_test.cpp` | 패널 판별·색·터치 보정·백라이트 |

- 그대로 남은 것: 옛 S3용 `env:i2cscan`·`env:tfttest`, ESP8266 임시 시험 `env:nodemcu` (`nodemcu_test.cpp`, A0 전압 기록)
- 배선도
  - `docs/wiring-nodemcu32s.svg` (본 보드), `docs/wiring-nodemcu.svg` (ESP8266)
  - `docs/wiring-bringup.svg`·`docs/wiring-fritzing.svg`는 옛 S3 보드를 그린 그림 (다시 그리지 않음, 연결 관계 참고용)

### DES-HW-07 NodeMCU-32S 본 MCU 보드 — 구현 · 실물 확인 (2026-12-03)

클래식 ESP32 보드 NodeMCU-32S가 본 보드. 4MB 플래시·PSRAM 없음이라 파티션·화면 색이 S3와 다르고, 업로드는 BOOT/EN 버튼으로 함.

만족: REQ-HW-02 · 결정: DEC-HW-14 (2026-12-04, 본 보드로 확정)[^hw07-history]

- 코드: `firmware/include/pins_nodemcu32s.h` (`-DAQ_BOARD_NODEMCU32S=1`)
- 배선도: `docs/wiring-nodemcu32s.svg` (생성 `docs/gen_wiring_nodemcu32s.py`)

| 항목 | 내용 |
|---|---|
| 모듈 | ESP-32S = 클래식 ESP32, 4MB 플래시, PSRAM 없음 |
| USB-UART | CP2102/CH340 |
| 커넥터 | 사용자 보드는 **USB-C 커넥터 변형** |
| 크기 | **실측 필요**[^board-size] |
| 핀 | DES-HW-03 표 |
| 확인 순서 | `esp32_i2cscan` → `esp32_tfttest` → `esp32` |

- 핀 요약: I2C SDA 21·SCL 22, SPI(VSPI) SCK 18·MOSI 23·MISO 19, TFT CS 27·DC 26·RST 25·백라이트 32, 터치 CS 33·IRQ 4, ZE07 RX 16, 전압 ADC 34(5V)·35(센서 3.3V)
- 전원 (본 설계): USB-C 5V → 보드 LDO 3.3V(MCU) + 보드 5V/VIN 핀 → 레인 5V → AMS1117 센서 레일·ZE07·TFT 모듈 VCC (DES-PWR-01, DEC-PWR-07)[^hw07-tft]
- 전원 (지금 bring-up 배선, 임시 구성): AMS1117 모듈 없이 보드 3.3V로 TFT·센서 3개 모두, ZE07은 보드 5V 핀 (3.3V 최대 약 700mA)
- 펌웨어 차이
  - 파티션 `partitions_aq_4mb.csv` (앱 1.75MB × 2 + LittleFS 384KB, 2026-12-04 리팩토링 4단계, DEC-NET-07) → OTA 있음 (`AQ_HAS_OTA=1`)
  - 그 전에는 `huge_app.csv` (앱 3MB 한 칸, OTA 없음)
  - PSRAM이 없어 화면 버퍼(240×320)를 16비트 150KB 대신 8비트 색 77KB로 잡음 (색이 256색으로 줄어듦)
  - 그래프 기록은 내부 RAM. SPI 호스트 VSPI
- 업로드: 실물 보드(CP2102)는 첫 업로드 뒤 자동 리셋으로 다운로드 모드에 안 들어감
  - BOOT 누른 채 EN 눌렀다 떼고 BOOT 뗌 → `esptool --before no_reset` (COM8)
  - BOOT만 누른 채 `pio run -t upload`는 실패했음
  - 새 파티션 첫 업로드는 USB로 4개 이미지, 이후 OTA `env:esp32_ota` (`docs/firmware-upload.md`)

#### 본 보드 변경 영향 (2026-12-04, DEC-HW-14) — 미결

1. **OTA** — 해결 (2026-12-04 리팩토링 4단계, DEC-NET-07)[^ota-old]
   - 용량 다이어트로 앱이 약 1.2MB가 되어 파티션을 `partitions_aq_4mb.csv`로 바꾸고 `AQ_HAS_OTA=1`
   - 파티션: nvs 0x9000 20KB · otadata 0xE000 8KB · app0 0x10000 1.75MB · app1 0x1D0000 1.75MB · spiffs 0x390000 384KB · coredump 0x3F0000 64KB
   - nvs 자리가 huge_app과 같아 설정은 유지. LittleFS는 위치가 바뀌어 첫 부팅에 포맷 (그래프 기록 지워짐)
   - 첫 번째만 USB로 4개 이미지, 이후 OTA (`docs/firmware-upload.md`)
   - REQ-NET-14·SEC-04 구현, 기기 확인 필요
2. **PSRAM 없음**
   - 화면 스프라이트가 16비트 150KB 대신 8비트 색 77KB (256색, 그라데이션·중간색이 거칠어짐)
   - 그래프 기록(`sizeof(hist::Recorder)` 27,912 B)도 내부 RAM[^hist-ram]
   - 깜빡임 없음(REQ-UI-33)은 유지
   - 24시간 시험(REQ-SYS-07)에서 내부 RAM 여유(`free_heap`)를 볼 것. `/api/info` `free_psram`은 0
3. **핀·ADC**
   - 남는 핀이 13·14·17(출력 가능)·36·39(입력 전용)뿐
   - 전압 ADC는 GPIO 34·35 (ADC1). 클래식 ESP32 ADC 비선형으로 5V 분압(약 2.5V) 정확도 실측 필요 (DES-PWR-03)
   - `env:esp32`는 `AQ_HAS_VSENSE=0`이라 분압기를 달면 켬
4. **USB·전원**
   - 보드 USB-C로 급전하고 보드 5V/VIN 핀에서 레인 기판 5V로 (DES-PWR-01)
   - USB VBUS ↔ 5V 핀 사이 다이오드·퓨즈와 0.72A 전압 강하, 보드 LDO 부품·정격은 실측 필요
   - 케이스는 보드를 가로로 눕히고 USB-C 플러그를 왼쪽 옆벽 구멍으로 (폴드 판 초안 5, 구멍 12.8 × 6.9, DES-HW-01)
5. **업로드**
   - 자동 리셋으로 다운로드 모드에 안 들어감 → BOOT 누른 채 EN → esptool `--before no_reset` (위)
   - 자동 리셋 회로는 고치지 않고 버튼으로 올리기로 함 (2026-12-04 사용자, DEC-NET-07)
6. **옛 S3 그림**
   - `docs/wiring-fritzing.svg`·`docs/wiring-bringup.svg`, 이전 케이스 초안 3~5 (`case-layout.svg`·`case-layout-v4.svg`·`case-layout-v5.svg`)는 S3 보드를 그린 그대로 둠
   - NodeMCU-32S 기준 그림은 `docs/wiring-nodemcu32s.svg`, 폴드 판 초안 5 `docs/draft/v2/fold-panel-top.svg`·`docs/draft/v2/case-fold-assembly.svg` (DES-HW-01)
7. **펌웨어 주석** — 정리됨[^fw-comments]

## 5. 화면·터치 (UI)

### DES-UI-01 화면 설계 본문 — 설계

화면 설계 본문은 [UI_DESIGN.md](../../UI_DESIGN.md).

만족: REQ-UI-01~41 · 결정: DEC-UI-01~34

| UI_DESIGN.md 절 | 내용 |
|---|---|
| §2 | 공통 규칙 |
| §3 | 화면 (메인 전체·선택 구성, 그래프, 메뉴, 경고 기준, 센서 값, Wi-Fi) |
| §4 | 경고 기준 조건·기본값 표 |
| §5 | 터치 조작 |
| §6 | 그래프 기록 |

- 그림 `docs/ui/*.png`
- 픽셀 시뮬레이터 `docs/ui/simulator.html` (실물 글꼴 비트맵 `fonts.js` ← `gen_fonts.py`)

### DES-UI-02 메뉴 상태 머신·터치 영역 — 구현

터치 이벤트를 받아 화면을 전환하는 상태 머신.

만족: REQ-UI-15·21·22·24·27·28·29·31·32 · 결정: DEC-UI-10

- `lib/ui/menu`: 터치 이벤트 → 화면 전환
- `lib/ui/touch_layout.h`: 시뮬레이터와 같은 좌표, 누름 영역 최소 크기는 REQ-UI-32 (폭 30·높이 22, 메뉴 줄 28, 2초 버튼 88×34)
- 2초 누름 진행 막대
- 꺼진 화면의 첫 터치는 켜기만
- 화면 꺼지면 메인으로·편집 값 버림

### DES-UI-03 터치 제스처 — 구현

`lib/touch`: 탭, 좌우·위아래 스와이프 (그래프 시간 이동·항목, DEC-UI-40), 위아래 끌기, 길게 누름 반복, 2초 누름.

만족: REQ-UI-24·27·46 (REQ-UI-21 폐기 → 45·46)

### DES-UI-04 경고 판정 — 구현

`lib/ui/alert`가 항목별 경고 기준으로 경고·위험을 판정함.

만족: REQ-UI-05·07·08·09·10·13·14 · 결정: DEC-UI-07·08·09·11·12·17~21

- 조건: 초과·미만·범위 내·범위 외
- 기본값 = UI_DESIGN §4.2 표
- 히스테리시스 2%
- 저장 검사: 위험이 경고보다 느슨하면 거부
- 항목별 기본값 복원

### DES-UI-05 그리기 — 구현

LovyanGFX 1.3.0 스프라이트로 전체 갱신해 깜빡임 없음. 코드 `src/display/`.

만족: REQ-UI-03·06·17·18·19·20·33·34 · 결정: DEC-UI-14·15·16·22·23·34

- 스프라이트: 본 보드 NodeMCU-32S는 PSRAM이 없어 내부 RAM 8비트 색 77KB (DEC-HW-14). 옛 S3는 PSRAM 16비트
- 글꼴: efontKR 서브셋 (12·14·16, 굵게 없음, DEC-UI-41) + FreeSansBold 12·18·24pt (숫자)
  - 쓰는 글자만, 없는 글자는 '?' (DEC-UI-34)
  - `tools/font_subset.py`로 재생성
- 그래프 눈금: 1·2·2.5·5×10ⁿ 4~6칸

### DES-UI-06 화면 켜짐·밝기·취침 모드 — 구현 (실물 미확인)

화면 유지 시간·밝기와, 허브 시각 기준 취침 시간대 밝기를 정함.

만족: REQ-UI-29·30·38·39, REQ-SYS-10 · 결정: DEC-UI-25, DEC-HW-05

- 유지 시간 10~300초 (기본 30), 상시 켜기, 밝기 10~100% (`lib/ui/ui_logic`)

**취침**

| 설정 | 값 |
|---|---|
| `sleep_enabled` | 켜기/끄기 |
| `sleep_start`·`sleep_end` | 분, 10분 단위, 자정 넘김. API는 "HH:MM" |
| `sleep_brightness_pct` | 5~100, 기본 10 |
| `tz_offset_min` | 기본 +540 |

- 판정 = 허브 시각(UTC) + 시간대. 시각 모르면 적용 안 함
- 취침 중엔 상시 켜기 무시
- 코드: `lib/ui/ui_logic` (`inSleepWindow`, `effectiveBrightnessPct`, `localMinuteOfDay`), `lib/ui/menu` (취침 모드 화면)
- 조도(lux) 밝기 곡선·동작 감지 취침 로직은 삭제 (REQ-HW-91 폐기)

### DES-UI-07 공장 초기화 — 구현 (실물 미확인)

기기 정보 화면 [공장 초기화] 2초 → 설정 삭제 → 재부팅 → 설정 모드 (새 토큰).

만족: REQ-UI-37 · 결정: DEC-UI-24, DEC-SEC-03

- 삭제: 설정·경고 기준·토큰·Wi-Fi·구독·그래프 기록(LittleFS)·세정 기록
- 유지: 터치 보정·전압 보정
- 코드: `lib/ui/menu` (`kFactoryReset` 2초), `src/storage` (`factoryReset`)

## 6. 네트워크 (NET)

### DES-NET-01 Wi-Fi·설정 모드 — 구현 (실물 미확인)

자격 증명이 없으면 설정 모드 AP + 캡티브 포털을 열고, 저장 후 STA로 연결함.

만족: REQ-NET-01·02·03·04·05 · 결정: DEC-NET-01·06, DEC-SEC-01

- 설정 모드 AP `AQMON-XXXX` (WPA2) + 캡티브 포털
  - 비밀번호: 열 때마다 하드웨어 난수 숫자 8자리, 저장 안 함
  - 화면에 비밀번호·Wi-Fi QR 1분 (탭하면 다시 1분)
- 새 설정 저장 전까지 기존 유지. 자격 증명이 있으면 10분 뒤 닫힘
- STA 재연결 10→120초 간격, 모뎀 절전
- Wi-Fi 끔 (0.4.0-dev, REQ-NET-18): 무선·mDNS·OTA 멈춤, 설정 모드는 그동안만 AP (DES-NET-08)
- 코드: `lib/net_logic`, `src/net/`

### DES-NET-02 장비 ID·mDNS — 구현

장비 ID = 공장 MAC 끝 2바이트 소문자 hex (`1a2b`).

만족: REQ-NET-06·07 · 결정: DEC-NET-04

| 쓰는 곳 | 형식 |
|---|---|
| 호스트 | `aqmon-1a2b.local` |
| 서비스 | `_aqmon._tcp` 인스턴스 `aqmon-1a2b` |
| TXT | `id=1a2b`·`fw=<버전>` |
| AP | `AQMON-1A2B` |
| `/api/info` | `device_id` |

### DES-NET-03 HTTP API — 구현 · **스키마 단일 기준**

HTTP API 경로·요청·응답 키의 단일 기준. 🔒 = `X-Auth-Token` 헤더 필수, 틀리면 401. 오답이 많아 잠긴 동안(DES-SEC-03)은 🔒 요청에 `429 Too Many Requests` + `Retry-After: <초>` 헤더, 본문 `{"error", "retry_after_s"}`.

만족: REQ-NET-08~12, REQ-SEC-01·08 · 코드 `lib/api` (ArduinoJson 7.4.3), 시험 `test_api`

**응답 송신 제한 시간** (fw 0.3.2, DEC-NET-08)

- API 응답·404·429는 소켓에 직접 씀 (MSG_DONTWAIT, 쓸 수 없으면 select 최대 50ms씩), 머리+본문 0.8초 안. 넘으면 그 연결만 닫음
- 설정 모드 포털·"/" 안내문은 WebServer 그대로
- `reasonPhrase`에 202 Accepted·204 No Content 추가

**허브 연결 끔** (0.4.0-dev fc8e69c, REQ-NET-19, DES-NET-08)

- 503 `{"error": "hub_disabled"}`: 구독 등록·해제·`/api/pair`는 누구든, 그 밖은 구독 주소에서 온 요청
- 경로 확인 뒤·토큰 확인 전에 판정, 토큰 오답으로 세지 않음

**요청 본문 제한** (2026-12-04, 스키마 변경 아님)

- 본문이 2048 B(`Service::kMaxBody`)를 넘으면 413 `{"error": "본문이 너무 김"}`
  - 경로 확인 뒤·토큰 확인 전에 판정, 토큰 오답으로 세지 않음
- JSON 중첩이 4단계(`thresholds.<항목>.warn[]`)보다 깊으면 400 `{"error": "JSON 객체가 아님"}`
- 시험: `test_body_too_large_413`·`test_deep_nesting_400`

| 메서드·경로 | 인증 | 내용 |
|---|---|---|
| `GET /api/status` | | 측정값·센서 상태·RSSI·가동시간 (아래 예시, 키 이름 고정, 값 없으면 null) |
| `GET /api/info` | | `fw`, `uptime_s`, `device_id`, `hostname`, `mac`, `ip`, `sensors`, `scd41_variant`, `supply` {`v5`, `v5_min`, `v5_max`, `v3v3_sensor`, `v3v3_sensor_min`, `v3v3_sensor_max`} (분압기 없으면 null), `reset_reason`, `boot_count`, `brownout_count`, `watchdog_count`, `time_synced`, `epoch`, `hub_registered`, `hub_online`, `frc` {`status`: none·running·done·failed, `correction_ppm`}, `fan_clean` {`last_epoch`(모르면 null), `since_s`, `days`, `running`}, `link` {센서별 {`ok`, `nack`, `crc`, `timeout`, `restarts`}, `i2c_recoveries`, `ze07_frames`, `ze07_bad_frames`}, `panel`, `free_heap`, `heap_total` (힙 전체, 2026-12-06), `free_heap_min_24h`·`free_heap_max_24h` (정수 바이트, 가동시간 1시간 칸 24개 기준 최근 24시간, 켠 지 24시간 전이면 켠 뒤, 0 = 아직 없음, 1초 표본, 2026-12-06 fw 0.3.1) — 이 네 키는 fw 0.3.2부터 8비트 힙 기준 (DEC-SYS-03, 전에는 IRAM 포함), `free_heap_min_boot` (부팅 뒤 최저)·`heap_max_block` (가장 큰 빈 블록)·`hist_iram_bytes` (그래프 점 버퍼 중 IRAM 몫) (정수 바이트, fw 0.3.2), `net` {`http_ok`, `http_fail`, `push_ok`, `push_fail`} (fail = 시간 초과 + 소켓 오류·연결 실패, DEC-NET-08, fw 0.3.2), `free_psram` |
| `GET /api/settings` | | 아래 설정 + 읽기 전용 `subscribe`, `wifi_ssid`. 토큰·비밀번호는 내보내지 않음 |
| `POST /api/settings` | 🔒 | `wifi_enabled`·`hub_enabled` (bool, 0.4.0-dev, REQ-NET-18·19), `screen_timeout_s`, `menu_timeout_s` (int 10~300, 10 단위, 기본 30, 메인 복귀 초, REQ-UI-53, 2026-12-06), `brightness_pct`, `always_on`, `altitude_m`, `sen68_temp_offset_c`, `v5_scale`, `v33_scale`, `thresholds` {항목: {`cond`: over·under·in·out, `warn`: [n] 또는 [lo, hi], `danger`: …}} (항목 키 temp·rh·pm1·co2·pm25·co·pm10·voc·nox·hcho), `sleep_enabled`, `sleep_start`·`sleep_end` ("HH:MM"), `sleep_brightness_pct`, `tz_offset_min`, `fan_clean_days`, `main_layout` ("all"·"select"), `main_rows` (항목 키 4개, temp·rh 제외, 중복 허용, REQ-UI-41), `temp_source_mode` ("auto"·"sht45"·"sen68"·"scd41", 대표 온습도 출처, REQ-SEN-03). 보낸 키만 바꾸고, 모르는 키·범위 밖 값이 하나라도 있으면 400으로 아무것도 안 바꿈. GET의 읽기 전용 `subscribe`·`wifi_ssid`도 모르는 키로 400이라, GET 응답을 되돌려 보낼 때는 이 둘을 빼야 함 (의도된 비대칭, `test_settings_get_post_roundtrip`) |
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
  "temp_c": 23.41, "rh": 42.3, "temp_source": "sht45",
  "wifi_rssi": -58,
  "status": { "sen68": "ok", "scd41": "ok", "sht45": "ok", "ze07": "ok" },
  "warmup_s": {}, "learning": [],
  "uptime_s": 12345,
  "hub_registered": true, "time_synced": true
}
```

- `temp_c`·`rh`: 대표 온습도. `temp_source`: 그 값을 준 센서 `"sht45"`·`"sen68"`·`"scd41"`, 셋 다 못 쓰면 null (REQ-SEN-03, 2026-12-05 키 추가)
- 예열 (REQ-SEN-17, DEC-SEN-10, 2026-12-06 키 추가)
  - 예열 중인 값은 null, 그 센서 `status`는 `"warmup"`
  - `warmup_s`: 예열 중인 묶음만 남은 초. 키 `pm`(PM 넷)·`voc`·`nox`·`hcho`·`co2`·`co`. 예: `{"nox": 170, "hcho": 470}`
  - `learning`: 값은 나오지만 학습 중이라 믿기 이른 묶음. 예: `["voc", "nox"]`
- `hub_registered`: 구독 주소 있음
- `time_synced`: 허브 시각 받음
- 두 키는 드라이버가 구독 유실·재시작을 알아채 다시 구독하는 데 씀 (REQ-ST-18, DEC-ST-05)[^status-keys]

### DES-NET-04 이벤트 푸시 — 구현

센서 상태 변화 콜백 → 등록된 주소로 `POST /push`.

만족: REQ-NET-13 · 결정: DEC-NET-03, DEC-NET-08

- 본문: `{"event": "sensor_error"|"sensor_ok", "value": "scd41", "ts": 12345}`
- 제한 시간 (fw 0.3.2): 연결 250 + 송신 250 + 응답 450 ms = 1초 안, HTTPClient 대신 WiFiClient (`buildPushHead`·`parseHttpStatus`)
- 실패 시 5초 뒤 1회 재시도, 이후 다음 폴링이 보정

### DES-NET-05 허브 시각 — 구현 (허브·실물 미확인)

RTC·NTP 없음. `POST /api/subscribe`의 `time`으로 장치 시각을 맞춤.

만족: REQ-NET-16, REQ-SYS-04, REQ-ST-14, REQ-DATA-04 · 결정: DEC-NET-02

- `time`: UTC epoch 초, 2024-01-01 이후만 (아니면 400)
- `settimeofday`는 장치 시각이 없거나 5초 넘게 어긋날 때만
- 인증된 요청만
- 받기 전에는 가동시간으로 기록, 재부팅 경계는 그래프 빈 점
- 코드: `lib/net_logic` (`setClockFromHub` 규칙), `src/net/net.cpp`

### DES-NET-06 OTA — 구현 (본 보드 `env:esp32`는 2026-12-04부터, 기기 확인 필요)

ArduinoOTA, 비밀번호 = API 토큰. 업로드 중 워치독 끔.

만족: REQ-NET-14, REQ-SEC-04 · 결정: DEC-SEC-04

- 토큰이 없으면 OTA를 열지 않음. 토큰 재생성 때 같이 바뀜
- 파티션 (본 보드 NodeMCU-32S `env:esp32`): `firmware/partitions_aq_4mb.csv`
  - app0·app1 각 1.75MB, LittleFS 384KB, nvs·otadata·coredump는 huge_app과 같은 자리
  - `AQ_HAS_OTA=1` (`include/board.h`). 2026-12-04 리팩토링 4단계, DEC-NET-07
  - 그 전(huge_app 앱 3MB 한 칸)에는 OTA 없음
- 코드: `src/net/net.cpp` `startOta()`
  - Wi-Fi 처음 연결 때(`startServices`)와 토큰이 바뀔 때(`tokenChanged`) ArduinoOTA 객체를 새로 만들어 비밀번호 = 토큰으로 엶 (ArduinoOTA는 begin 뒤 setPassword를 무시하므로)
  - mDNS `_arduino._tcp` 광고, 포트 3232
  - 진행은 시리얼 `[ota] n%`(10% 단위)
  - 업로드 동안 loop가 막혀 화면·센서 읽기·HTTP가 멈춤, 끝나면 재부팅
  - 화면 안내 상자 (fw 0.3.4, REQ-UI-55, DEC-UI-48)[^ota-box-old]: `netio::setOtaListener` → `src/main.cpp` `onOtaEvent` → `screen::drawOtaBox` (`src/display/ota_box.cpp`, LCD에 바로). 시작 때 화면이 꺼져 있으면 켬, 실패 뒤 1.5초 원래 화면
  - 인증 실패는 화면에 안 띄우고 로그만 (12a693a). Update.begin 실패·연결·수신·끝 오류는 실패 상자 (오류 번호)
- 업로드: 첫 번째는 USB로 4개 이미지, 이후 `pio run -e esp32_ota -t upload`
  - espota, `--auth=${sysenv.AQ_OTA_TOKEN}`, 토큰은 파일에 안 적음
  - 절차 `docs/firmware-upload.md`

### DES-NET-07 허브 연결 판정 — 구현

마지막 두 폴링 간격을 기억해 창 = max(간격 × 2, 120초) 안에 폴링이 오면 연결됨.

만족: REQ-NET-15, REQ-UI-01 · 결정: DEC-NET-05 · 코드 `lib/ui/ui_logic` `HubLink`

- 0.4.0부터: 판정이 연결 안 됨이면 허브 아이콘 빨간 빗금, 허브 끔이면 판정과 상관없이 회색 (DEC-UI-49)

### DES-NET-08 Wi-Fi·허브 연결 끄기 — 구현 (0.4.0-dev, 실물 미확인)

설정 두 칸으로 Wi-Fi와 허브 연결을 따로 끔.

만족: REQ-NET-18, REQ-NET-19, REQ-UI-56 · 결정: DEC-NET-09, DEC-UI-49·50 · 코드 아래 표 (3e69895·f73f3a6·fc8e69c·eb3ef4e)

| 설정 | 기본 | 끄면 |
|---|---|---|
| `wifi_enabled` (태그 24) | 켬 | 무선 끔 (`WIFI_OFF`), 재연결·[다시 연결] 없음, mDNS·OTA 멈춤 → API·허브 시각·푸시 없음. 재부팅 뒤 유지, 다시 켜기는 화면에서만 |
| `hub_enabled` (태그 25) | 켬 | push 안 함 (대기 중인 것도 버림), 허브 요청 503, 허브 연결 창 닫음 → 앱 오프라인. 다른 LAN 기기는 그대로 |

- 상태바: 끔 = 회색, 켬인데 연결 불능 = 빨간 빗금 (DES-NET-07, UI_DESIGN §3.1)
- 0.3.x 저장값(태그 없음)은 둘 다 켬. `GET·POST /api/settings`에도 있음 (DES-NET-03)
- **Wi-Fi 끔과 설정 모드**: 끔이어도 설정 모드는 열림 (AP만, `WIFI_AP`). 닫히면 (직접·10분, 설정 없어도) 무선 끔. 설정 모드 중 끄면 STA만 끊음. 부팅 때 끔이면 설정이 없어도 AP 안 엶
- **허브 요청 거부** `net::hubRequestBlocked(hub_enabled, hub_host, remote_ip, path)`
  - `/api/subscribe` (POST·DELETE)·`/api/pair`: 보낸 주소와 상관없이 거부
  - 그 밖: 구독 주소(`hub_host`)에서 온 요청만 거부. `hub_host`는 지우지 않음
  - `api::Service`가 경로 확인 뒤·토큰 검사 전에 503 → 오답 잠금(DES-SEC-03)에 안 걸림
- 스냅샷: `hub_online` = `hub_enabled` && 최근 폴링 (새 칸 없음). Wi-Fi 끔이면 `wifi_connected` false·`ip` "--"·`rssi` 0
- Edge 드라이버는 바꾸지 않음 (503을 응답 실패로 보아 앱에서 오프라인)

| 위치 | 내용 |
|---|---|
| `lib/ui/settings_model.h` | `wifi_enabled`·`hub_enabled` (3e69895) |
| `lib/settings/config.cpp` | 태그 24·25 Bool, 골든 바이트 V3 유지 + 새 골든 |
| `lib/net_logic` | `WifiLogic::setEnabled`·`enabled`, 명령 `kCmdStaOff`·`kCmdRadioOff`, `hubRequestBlocked` |
| `lib/api/api.cpp` | 503 `hub_disabled` |
| `lib/ui/ui_logic` | `LinkIcon` Off·Down·Up, `wifiIconState`·`hubIconState` |
| `lib/ui/menu`, `src/display/screen_main.cpp`·`screen_net.cpp` | 상태바 아이콘, Wi-Fi·API 토큰 화면 [켬/끔] (DEC-UI-50) |
| `src/net/net.cpp`, `src/main.cpp` | net loop가 `wifi_enabled`를 따라감, `stopServices`, 허브 끔이면 페어링 창 닫기 |

## 7. 보안 (SEC)

### DES-SEC-01 API 토큰 — 구현

첫 설정 때 하드웨어 난수로 16진 32자 토큰을 만듦.

만족: REQ-SEC-01·02·03·08 · 결정: DEC-SEC-03

- 표시: 메뉴 'API 토큰' 화면, [재생성] 2초
- 비교: 상수 시간
- GET 응답에 토큰·Wi-Fi 비밀번호 없음

### DES-SEC-02 비밀값 암호화 — 구현 (실물 미확인)

`lib/secure_store`가 비밀값을 AES-256-GCM으로 NVS에 저장함.

만족: REQ-SEC-05·06·07 · 결정: DEC-SEC-02

- 대상: Wi-Fi SSID·비밀번호, API 토큰(=OTA 비밀번호)
- 저장 위치: NVS(`aqcfg`/`blob_e`)
- 키 공급원 주입식: 지금은 eFuse 공장 MAC에서 유도, 나중에 eFuse HMAC
- 복호화 실패 → 설정 없음 → 설정 모드

### DES-SEC-03 토큰 오답 제한 — 구현

오답 시각을 60초 창으로 세어 5번 넘으면 60초 동안 🔒 요청에 429.

만족: REQ-SEC-09 · 결정: DEC-SEC-05 · 코드 `lib/api` `AuthLimiter`, 시험 `test_api`

### DES-SEC-05 허브 연결(페어링) 창 — 구현 (실물 미확인)

측정기에서 [허브 연결] 2초 → 2분 창 동안 `POST /api/pair`로 토큰을 한 번 건넴.

만족: REQ-SEC-11·12 · 결정: DEC-SEC-06

| 위치 | 내용 |
|---|---|
| `lib/net_logic` `PairWindow` | 2분 `kOpenMs`, `take()` 한 번만, "허브에 연결됨" 30초 `recentlyPaired`, `formatMinSec` "1:58" |
| `lib/api` `Service::pair` | `Route::Pair`, 창 밖 403 → `AuthLimiter::onFail`, 잠김 429 |
| `lib/ui/menu` `ActionType::OpenPairing` | [허브 연결] `kTokenPair` 2초 |
| `src/net` | `openPairing`·`closePairing`. 허브 연결 끔이면 열린 창을 닫고 열지 않음, `/api/pair` 503 (0.4.0-dev eb3ef4e, DES-NET-08) |
| `src/main.cpp` | 토큰 화면이 아니면 닫음, 재생성 때 닫음 |
| `src/display/screens.cpp` | `drawToken` |

- 시험: `test_net` (test_pair_window_two_minutes_single_use), `test_api` (test_pair_*), `test_menu` (test_token_pairing_needs_long_press)
- 남은 위험: 창이 열린 2분 동안 같은 LAN의 다른 기기가 허브보다 먼저 요청하면 토큰을 가져갈 수 있음
  - → 화면에 "허브에 연결됨"이 떴는데 앱이 연결되지 않았으면 [재생성]
- 토큰은 평문 HTTP로 오감 (REQ-SEC-10 그대로)

### DES-SEC-04 평문 HTTP 위험 고지 — 구현 (문서)

README·`docs/edge/install.md`에 평문 HTTP 위험 문구를 둠.

만족: REQ-SEC-10

- 문구: "토큰·OTA 비밀번호가 LAN 안에서 평문 HTTP로 오감, 신뢰할 수 있는 LAN에서만"

## 8. SmartThings Edge 드라이버 (ST)

### DES-ST-01 드라이버 구성 — 구현 (허브 미확인)

`edge-driver/`에 Lua LAN 드라이버와 시험·도구를 둠. 설치는 `docs/edge/install.md`.

만족: REQ-ST-01~14 · 결정: DEC-ST-01

| 경로 | 내용 |
|---|---|
| `config.yml` | LAN, fingerprints 없음 |
| `profiles/aq-monitor.yml` | 프로필 |
| `capabilities/` | vocIndex·noxIndex·sensorStatus + presentation |
| `src/init.lua` | 드라이버 진입 |
| `src/aq/` | `convert.lua`·`httpwire.lua`(순수 로직), `client.lua`(HTTP 요청), `push_server.lua`, `discovery.lua`, `custom.lua` |
| `tools/fake_device.py` | 가짜 장치 |
| `tools/set_namespace.py` | 네임스페이스 |

- 시험: `edge-driver/.venv/Scripts/python edge-driver/tests/run_tests.py`
  - lupa 2.8 고정 `tests/requirements.txt`, Lua 5.3

### DES-ST-02 검색·기기 구분 — 구현

mDNS `_aqmon._tcp`로 찾고 DNI `aqmon-<id>`로 기기를 구분함.

만족: REQ-ST-01·03·19 · 결정: DEC-NET-04, DEC-ST-06

- DNI = `aqmon-<id>` (TXT `id` → 인스턴스 이름 순)
- 주소가 바뀌면 `/api/info` `device_id`로 확인
- 수동 IP 기기 중복 방지 (예전 판이 만든 `aqmon-manual`)
- 못 찾으면 기기를 만들지 않고 로그만 (DEC-ST-06, 2026-12-08까지는 'IP 입력 필요' 수동 기기)

### DES-ST-03 폴링·오프라인·재검색 — 구현

preference 주기로 `/api/status`를 읽고, 실패가 이어지면 오프라인·재검색.

만족: REQ-ST-04·08·11·12

- 주기: preference (기본 30초, 10~3600)
- null 값은 이벤트 안 보냄
- 3번 연속 실패 → 오프라인
- 2번 실패 → (수동 IP가 비었을 때) mDNS로 IP 재검색
- refresh = 즉시 폴링

### DES-ST-04 push 서버·구독 — 구현

cosock TCP 서버로 `POST /push`를 받아 즉시 폴링하고, 측정기에 주기적으로 구독을 등록함.

만족: REQ-ST-09·10·13·14 · 결정: DEC-NET-02·03

- push 받기 → 보낸 IP로 기기 찾고 즉시 폴링 (`sensor_error`·`sensor_ok` 모두)
  - 요청 읽기 `httpwire.read_request`: 머리는 빈 줄까지, 본문은 Content-Length만큼 (기기가 응답을 450 ms만 기다림, REQ-NET-17). Content-Length 없음·잘못된 값·8192바이트 초과·시간 초과 → 400[^push-read-old]
- 구독 `POST /api/subscribe`: init·토큰 변경·허브 IP/포트 변경·1시간마다
  - 본문에 `time: os.time()` (허브 시계 2024 전이면 뺌)
- 기기 삭제 때 `DELETE /api/subscribe`

### DES-ST-06 허브 연결(페어링)·토큰 선택·다시 구독 — 구현 (허브 확인: 예전 펌웨어 404)

토큰을 preference 또는 페어링으로 얻고, 구독 유실을 감지하면 다시 구독함.

만족: REQ-ST-15~18 · 결정: DEC-SEC-06, DEC-ST-05 · 코드 `init.lua`

- `token()` = preference(앞뒤 공백 제거) → 없으면 필드 `aq_paired_token`(persist)
- `try_pair`: 폴링 성공 뒤 `subscribe` 다음에 실행, 토큰이 없을 때만, 15초 간격

| `/api/pair` 응답 | 처리 |
|---|---|
| 200 | 32자 hex 확인·저장·즉시 구독 |
| 403 | 조용히 |
| 404·405 | 1시간·안내 한 번 |
| 429 | 1분 |

- 구독 401이 받은 토큰이면 필드 지움
- `resubscribe_reason`: `uptime_s` 감소 / `hub_registered=false` / `time_synced=false` → 강제 구독 (1분 간격, 재시작은 바로)
- 새로고침 = 강제 구독 + 페어링 대기 초기화
- 시험: Edge `test_driver_flow` (허브 연결 5건, 다시 구독 2건), 통합 `/api/pair` (fake_device `pair`)

### DES-ST-05 capability 매핑 — 구현

측정값을 표준·커스텀 capability로 보냄. 상세·단위는 `docs/edge/capabilities.md` (공식 정의로 확인).

만족: REQ-ST-05·06·07 · 결정: DEC-ST-02·03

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

`lib/history`가 3단(10분·1시간·24시간)으로 평균·최소·최대를 기록함. 30일 단은 fw 0.3.2에서 삭제 (DEC-DATA-06).

만족: REQ-DATA-01~05·07·12, REQ-UI-16·17 · 결정: DEC-DATA-02 (옛 DEC-DATA-01)·05·06·07, DEC-SYS-03, DEC-UI-06

| 단 | 간격 × 점 | 저장 |
|---|---|---|
| 10분 | 10초 × 60점 (DEC-UI-31) | RAM |
| 1시간 | 1분 × 60점 | RAM + LittleFS `/h1.bin` (10개씩 10분마다, DEC-DATA-02) |
| 24시간 | 10분 × 144점 | LittleFS `/h24.bin` |

- 보관 (DEC-DATA-05, fw 0.3.1): 10분 10초 점 360 (60분, RAM만), 1시간 1분 점 360 (6시간, `/h1.bin`, 정리 때 360줄 남김), 24시간 144 (24시간 = 한 화면, fw 0.3.3, DEC-DATA-07). 합 864점 × 60B = 51,840 B[^keep-old]
- 플래시 기록 최대 180,576 B ≈ 176KB / LittleFS 384KB (정리 직전 2 × 보관 + 정리 임시 47,520 B, 블록 반올림 전, 실측 필요)
- 옛 3일 `/h24.bin` (최대 864줄): 부팅 때 정리로 최근 144줄, 읽을 때도 최근 144점만 (fw 0.3.3)
- 옛 `/h30.bin`·`/h30.tmp`는 부팅 때 지움 (fw 0.3.2)
- 각 점: 평균·최소·최대
- 꺼진 시간은 빈 구간, 시각을 모르면 부팅 경계만
- 쓰기는 하루 약 150번 수준 (UI_DESIGN §6)

**점 버퍼 메모리** (fw 0.3.2, DEC-SYS-03)

- 단마다 점 버퍼를 따로 할당 (`setTierAllocator`). `main.cpp` `tierAllocIramFirst`: `heap_caps_malloc(MALLOC_CAP_32BIT)` = IRAM 먼저, 없으면 8비트 힙
- uint16 두 개를 uint32 하나에 묶어 32비트 읽기·쓰기만 (IRAM은 8·16비트 접근 예외)
- 할당 실패하면 그 단만 빈 채로 동작
- 부팅 로그 `[hist] 기록 OK: 점 버퍼 IRAM … B + DRAM … B`, `/api/info` `hist_iram_bytes`. 0.3.2 실물 43,200 B (10분·1시간 단)
- 시험: `test_history` 할당기 3번 (0.3.3 기준 51,840 B), 할당 실패 안전, 32비트 묶음 저장, 옛 3일 파일 → 24시간 (`test_restore_old_three_day_file_keeps_last_24h`·`test_compact_old_three_day_file_to_24h`)

**4시간 점 모으기** — 폐기 (fw 0.3.2, DEC-DATA-06): 30일 단과 함께 삭제. 0.3.0~0.3.1 방식은 DEC-DATA-04 (한국 시각 4시간 고정 칸, 10분 점 6개 이상)[^four-old]

**RAM 저장** (2026-12-04 리팩토링 D4)

- 단(tier)마다 원형 버퍼 하나(head/size 하나)에 점 × 항목 10 × (평균·최소·최대)를 **uint16 양자화**로 담음
- 값 = (q − zero) / div, 0xFFFF = 빈 점(NaN), 범위 밖은 끝값으로 자름
- 오차는 해상도의 절반 이하

| 항목 | 해상도 | 범위 |
|---|---|---|
| 온도 | 0.01°C | −50~605 (SHT45 −45~130 덮음) |
| 습도 | 0.01% | |
| CO | 0.01ppm | |
| VOC·NOx 지수 | 0.01 | |
| PM1·2.5·10·HCHO | 0.1 | 0~6553 |
| CO2 | 1ppm | 0~65534 (SCD41 0~40000) |

- `sizeof(hist::Recorder)` 54,856 B → 27,912 B (ESP32)
- 호환: 화면에 주는 `Recorder::at()`의 float `Point`, 플래시 `Record`(132 B, float) 형식은 그대로라 저장된 기록과 호환
- 시험: `test_history` (허용 오차·NaN·경계·음수 온도·CO2 40000)

**파일 정리** (리팩토링 D3)

- 기록이 2·N개를 넘으면 마지막 N개만 `/h24.tmp` 같은 임시 파일에 512 B 스택 버퍼로 나눠 복사한 뒤 원래 이름으로 바꿈[^compact-old]
- 실패: 시리얼 로그 `[hist] … 정리 실패`
- 원래 파일을 지운 뒤 이름 바꾸기가 끊기면 다음 정리 때 임시 파일을 되살림
- 로직 `lib/history/history_compact` (가짜 파일로 native 시험), LittleFS 어댑터는 `src/storage`

### DES-DATA-02 설정 저장 — 구현

`lib/settings`: TLV + CRC 직렬화, 쓰기 지연(바뀐 뒤 일정 시간 모아서 한 번).

만족: REQ-DATA-05·06, REQ-SEN-04

- 비밀값은 DES-SEC-02
- 포함: 터치 보정·전압 보정·구독 주소·취침·시간대·세정 주기·메인 복귀 시간 (태그 23 `menu_timeout_s`, 2026-12-06 fw 0.3.0. 태그가 없는 옛 저장값·범위 밖은 30초, 형식 버전 1 그대로)·연결 끄기 (태그 24 `wifi_enabled`·25 `hub_enabled`, 0.4.0-dev, 태그 없으면 켬)
- 마지막 세정 기록은 NVS `aqfan`에 따로 (DES-SEN-05)

---

## 각주

[^s3-note]: 2026-12-04부터. 아래에서 ESP32-S3로 적힌 곳은 옛 기준을 기록으로 남긴 것. 보드 변경 영향(미결)은 DES-HW-07 끝에 모음.
[^pin-files]: `pins_nodemcu32s.h`는 본 보드 NodeMCU-32S (2026-12-04 DEC-HW-14). `firmware/include/pins_esp32s3.h`의 ESP32-S3 표는 옛 기준.
[^sen-link]: CLAUDE.md의 Sensirion 링크는 2026-12-03 404.
[^pwr01-old]: 옛 값 → 새 값 (2026-12-05, DEC-PWR-05·07): TFT+백라이트를 보드 LDO(MCU 3.3V 레일)에서 받음 → 5V 레인 TFT 모듈 VCC (J1 점퍼 열림 확인). 레인 5V 단 470µF ×2 + 100nF → 1000µF (100nF 생략). AMS 출력 470µF, SEN68 +470µF, SCD41 +470µF, 3.3V 단 +100nF → 레인 3.3V 단 1000µF. ZE07-CO Vin +100nF → 생략. TFT VCC 전원 칸 3 → 레인 칸 4.
[^ams-mount-old]: 옛 안: 핀헤더를 떼고 패드에 전선 직접 납땜 (DEC-HW-11), 부품면이 위로 눕혀 붙임. 꽂는 곳은 전원 레인 암 핀헤더 3단 → 레인 5단 칸 6 (2026-12-05).
[^cap-out-old]: 옛 안: OUT 패드 옆 470µF.
[^cap-old]: 옛 안: 470µF Ø8 5개 (5V 입력 2, AMS 출력 1, SEN68 쪽 1, SCD41 쪽 1), 각 단 100nF.
[^tft-rail]: 옛 값 MCU 3.3V → 5V 레인 (2026-12-05, DEC-PWR-07).
[^mcu-sum]: TFT가 5V로 옮겨 빠짐 (2026-12-05, DEC-PWR-07). 옛 값: MCU 레일 평균 40~145mA → 40~100mA, 피크 390mA → 약 340mA, 보드 LDO 요구 390mA → 340mA.
[^5v-sum]: TFT 30~80mA는 보드 LDO에서 5V 레인으로 옮겨 갈 뿐 5V 합은 그대로 (TFT 레귤레이터도 선형 가정). 다만 레인 5V 칸·띠 전류가 최대 80mA 늘어남.
[^case-old]: 옛 값: 안 51 × 86 × 50.3, 바깥 55 × 90 × 52.3, 다리 없음 → 2026-12-05 레인 5단으로 판1 앞 공간 9.2 → 13.7 (깊이 +4.5).
[^gap-old]: 옛 값 0.25 → 0.1.
[^groove-old]: 옛 안: 선 홈 3 × 26.
[^p1-old]: 옛 안: 전원 6핀·신호 4핀 두 덩어리 3단, 470µF ×4, 판 1 앞면 20.7.
[^p2-old]: 옛 안: SEN68을 판 2에, 개스킷.
[^qt-old]: 옛 값 100mm → 200mm (사용자 정정).
[^tft-nut-old]: 옛 안: 너트 → M3 황동 열압입 인서트.
[^case-fab]: 2026-12-05 제작성 반영 전: 안 51 × 86 × 57.5, 바깥 55 × 97 × 59.5. 깊이 +1.1 = 앞벽 ↔ 터치 틈 0.5 + 덧판 뒤 인서트 끝이 판 1 1000µF 3.3V를 0.2 밀어냄 + 뒤 연장 3 → 3.4.
[^case-3t]: 2026-12-09 3T·Ø2.7 전 (포맥스 2T, 엔드밀 Ø2 가정, DEC-HW-17) 값: 안 51 × 86 × 58.6, 바깥 55 × 97 × 60.6 (몸통 90), 톱니 깊이 2, 판 3 뒤 연장 3.4, 통기구 9개 × 2줄 폭 2·살 3 (뒤 칸 2 × 15 Z 34.05~49.05, 앞 칸 2 × 8.1 Z 14.4~22.5), 노치 Z 8.90~11.10·25.80~30.00·53.10~55.30, 슬롯 2.2·4.2, 판 1 앞면 Z 25.9, ZE07 핀 1.8, SCD41 받침 2T × 6, USB-C Z 21.7·밖 17.5, 받침판 Z 9.0~11.0, 핀헤더 창 X 7.52~43.48 높이 2.4·살 1.56, 덧판 2T (인서트가 포맥스 4를 묾, 뒤로 0.6), 덧판 뒤 ↔ 1000µF 1.6, 터치 면 앞면에서 2.5, 배치 사용률 61%·간격 2·남는 칸 70.5 × 113.5, 도그본 168곳 R 1, 귀 0.56·뚜껑 1 뜸, 살 ≥ 3.
[^ext-old]: 옛 값 3 (판 3 노치 뒤 살 2.9).
[^vent-old]: 옛 값: 판 2 ~ 판 3 사이만 11개 × 2, 2 × 15, 사이 살 2.
[^notch-old]: 2026-12-12 가공 보정 전 (자를 선 = 한 장 3.2·두 장 6.2): 8.90~12.10, 27.30~33.50, 56.60~59.80. 옛 값: 8.40~10.60, 25.10~29.30, 52.40~54.60 (앞벽 ↔ 터치 틈 0.5 전).
[^hinge1-old]: 옛 값: 폭 2.5 → 따냄 2 안에서 감겨 판 면에 0.5만 붙음.
[^p1z-old]: 옛 값 25.2 (한계 레인 5단).
[^usbz-old]: 옛 값 Z 21.0.
[^pinwin-old]: 옛 안: 헤더 플라스틱 폭 사각 창 2.94 → 인서트 구멍 ↔ 창 살 0.97.
[^ins-old]: 옛 값: M3 × 5.7 열압입, 받침판 2만 물고 뒤 0.3 (Z 10.8).
[^touch-old]: 옛 안: 액정이 앞벽 안쪽에 닿음, 창 = 보이는 영역 + 0.1/쪽 (앞벽 창 가장자리가 터치 필름을 누를 수 있음).
[^sheet-old]: 2026-12-12 전: 덧판 4장, 사용률 64%, 가장 큰 남는 칸 109.5 × 28.0, SCD41 받침은 남는 조각으로 손으로 자름. 옛 값: 간격 2 따로, 사용률 60%, 가장 큰 남는 칸 72.5 × 115.5, 도그본 없음, SVG만.
[^dxf-name]: 2026-12-05 바뀜: ① 한글 `\U+` 이스케이프 (그림에서 □) → ② 영문 약칭 (252a73b) → ③ 사용자 요청으로 한글, 코드 페이지 방식 (build-manual §4.2).
[^fjm-old]: 옛 값 1.0.
[^hw07-history]: 그 전에는 DEC-HW-12 임시 시험 보드. 2026-12-04까지는 ESP32-S3-N8R8을 구하기 전 임시 시험용이었고 기준 설계는 S3였음. 이제 핀 배정 단일 기준(DES-HW-03)이 이 보드.
[^board-size]: Ai-Thinker 데이터시트 25.4 × 48.26 mm는 Micro USB 원판 기준, USB-C 변형은 다를 수 있음.
[^hw07-tft]: 옛 안: 보드 LDO 3.3V가 MCU와 TFT에 같이 감 (DEC-PWR-07로 TFT는 5V 레인으로).
[^ota-old]: 2026-12-04 전 미결 항목 "OTA 없음".
[^hist-ram]: 2026-12-04 리팩토링 D4에서 RAM 저장을 uint16 양자화로 바꿔 54,856 B에서 줄임.
[^fw-comments]: 미결 당시 내용: `pins_nodemcu32s.h`·`platformio.ini`·`src/net/net.cpp` 주석이 아직 "임시 시험 보드 (DEC-HW-12)", `pins.h` 기본 표가 S3. 문서만 바꿨고 코드는 건드리지 않음 (다음 펌웨어 작업 때 DEC-HW-14로 정리) → 2026-12-04 리팩토링 A(주석)·C1(`board.h` 보드 매크로 필수, S3 표는 `pins_esp32s3.h`)에서 정리됨.
[^status-keys]: 2026-12-03 추가. 예전 펌웨어엔 없음.
[^compact-old]: 예전: 최대 23.8KB malloc.

[^ams-size]: 옛 값 ≈17×11mm (실측 전 추정) → 12.5 × 8.3 × 4 (사용자 실측, 2026-12-05).
[^pwr-bo-old]: 옛 블록 (2026-12-05까지): "나중에 USB-C 전원 브레이크아웃을 쓰면: 브레이크아웃(CC1/CC2 5.1kΩ) → 5V 레인 → 보드 5V 핀 (입력, 다이오드 없음). ESP32 USB 포트와 브레이크아웃을 동시에 꽂지 않음 (업로드 전 브레이크아웃 전원 뽑기)".
[^four-old]: 2026-12-06 0.2.x까지 (DEC-DATA-03): RAM에서 10분 점 24개가 이어져야 4시간 점, 재부팅 땐 24시간 기록에서 이어 모음.
[^ota-box-old]: 0.3.3까지: 화면 표시 없음 (OTA 동안 화면이 멈춰 보임).
[^keep-old]: 0.3.0까지 (DEC-UI-40): 10분 180점 (30분)·1시간 240점 (4시간), 합 1,032점, 플래시 최대 약 251KB. 0.3.1: 30일 180점 포함 합 1,332점, 플래시 최대 313,632 B ≈ 306KB. 0.3.2: 24시간 432점 (3일), 합 1,152점 69,120 B, 플래시 최대 266,112 B.
[^push-read-old]: 2026-12-06 ecb1058 전에는 `receive(512)`로 읽어, 512바이트보다 짧은 push는 시간 제한 3초가 지나야 처리됨 → 기기는 늘 실패로 셈.
[^fj-v2]: 2026-12-12 전: 끼움 0.1/쪽.
[^vent-v2]: 2026-12-12 전: 앞 칸 2.7 × 7 (Z 16.2~23.2).
