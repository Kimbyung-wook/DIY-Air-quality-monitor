# 개발 분담 (2026-12-03)

세 세션 (펌웨어 통합·장비 드라이버·Edge 드라이버)이 **같은 폴더**에서 동시에 일할 때의 파일 담당·인터페이스 약속.
파일 담당을 지켜 서로 덮어쓰지 않게 함.

> **2026-12-03 분담 기록.** §1 담당과 §5 표는 그때 상태. §2 `SensorHub` API는 지금도 참고하되 기준은 헤더 주석

## 한눈에 보기

| 절 | 내용 |
|---|---|
| [1. 담당 파일](#1-담당-파일) | 세션별 담당 폴더·파일, 함께 쓰는 문서 규칙 |
| [2. 장비 드라이버 → 펌웨어 통합](#2-장비-드라이버--펌웨어-통합) | `SensorHub` API (`sensors::Readings`, FRC, I2C 스캔, 팬 세정, 상태 리스너) |
| [3. 펌웨어 통합 → Edge 드라이버](#3-펌웨어-통합--edge-드라이버) | HTTP API 기준은 design.md DES-NET-03·04 |
| [4. 빌드·테스트](#4-빌드테스트-windows-세-세션-공통) | `pio` 명령, 세션마다 작업 폴더 따로 (옛 `P:` 절차는 각주) |
| [5. 케이스·전장을 뺄 때 펌웨어에서 챙길 것](#5-케이스전장을-뺄-때-펌웨어에서-챙길-것) | 하드웨어 없이 먼저 준비한 항목 |

- 케이스·전장 (배선, 레인 기판, 실측)은 이번 분담에서 뺌 → §5

## 1. 담당 파일

세션마다 자기 담당 파일만 고치고, 공용 문서는 자기 줄만 Edit.

| 세션 | 담당 (만들고 고치는 곳) |
|---|---|
| **펌웨어 통합** | `firmware/src/main.cpp` (조립만)·`firmware/src/app/` (화면·입력·메뉴 동작·스냅샷·시각 저장 등, 2027-01-01 DEC-SYS-06), `firmware/src/display/`, `firmware/src/net/`, `firmware/src/power/`, `firmware/src/storage/`, `firmware/lib/ui/`, `firmware/lib/touch/`, 새 `lib/settings/`·`lib/api/`·`lib/net_logic/`·`lib/power_monitor/` 등, 그 테스트, `platformio.ini`의 `[env]`·`[env:esp32]`[^env-esp32]·`[env:esp32_ota]`·`[env:native]`·`[env:render]` (~~`[env:esp32s3]`(옛 S3)~~ 2027-01-01 삭제), `UI_DESIGN.md`, `docs/ui/`, `README.md` |
| **장비 드라이버** | `firmware/lib/sensors/` (단 `readings.h`는 §2 약속), `firmware/lib/sensirion_data/`, `firmware/lib/ze07/`, `firmware/lib/i2c_check/`, `firmware/src/sensors/`, `firmware/src/bringup/`, 그 테스트, `platformio.ini`의 `[env:esp32_i2cscan]`·`[env:esp32_tfttest]`·`[env:esp32_sensortest]` (~~`[env:i2cscan]`·`[env:tfttest]`·`[env:nodemcu]`~~ 2027-01-01 삭제) |
| **SmartThings Edge 드라이버** | `edge-driver/` 전체 (`src/init.lua`는 조립만, 일은 `src/aq/`, 2027-01-01), `docs/edge/` |

- 함께 쓰는 문서: `CLAUDE.md`, `docs/spec/`[^spec], `platformio.ini`, 이 문서
  - **Edit 도구로 자기 줄만** 고침 (파일 전체를 Write로 덮어쓰지 않음)
  - 고치기 직전에 다시 읽음
- 남의 담당 파일을 고쳐야 하면: 고치지 말고 그 세션에 메시지로 요청

## 2. 장비 드라이버 → 펌웨어 통합

드라이버 세션이 `SensorHub`를 만들고, 통합 세션은 그것을 `main.cpp`에 연결함 (2027-01-01부터 객체 묶음 `src/app/parts`).

약속

- 데이터: `firmware/lib/sensors/readings.h`의 `sensors::Readings` (변환 값, 상태, raw 값, SCD41 변종, 시리얼)
- 드라이버가 제공할 것 (`lib/sensors/`, 이름은 드라이버 세션이 정하고 여기에 적음)
  - I2C·UART를 추상화한 인터페이스 (native 테스트에서 가짜 버스로 대체)
  - `SensorHub`: `begin()`, `poll(now_ms)` (막지 않음, 10ms마다 불러도 됨), `readings()`
  - 명령: `setAltitude(m)`, `setSen68TempOffset(c)`, `forceRecalibration(ppm)` (SCD41 FRC, 결과 보정량), `scanI2c()` (REQ-UI-25 I2C ID 스캔 결과)
  - Arduino 어댑터 `src/sensors/` (Wire, HardwareSerial)
- 통합 세션은 드라이버가 끝나기 전에는 가짜 `Readings`로 화면·API를 개발하고, 끝나면 `main.cpp`에 연결

실제 API (드라이버 세션, 2026-12-03). 상세 기준은 헤더 주석.

| 항목 | 내용 |
|---|---|
| 보드에서 시작 | `#include "sensors/arduino_sensors.h"` → `sensors::SensorHub& hub = sensors::setupSensors(cfg);` (한 번만)[^setup] |
| `loop()` | `hub.poll(millis())` (막지 않음, 10ms마다 OK), `hub.readings()` → `sensors::Readings` |
| `sensors::HubConfig` (`lib/sensors/sensor_hub.h`) | `scd41_low_power`(기본 true = 30초), `ze07_preheat_ms`(기본 180000), `altitude_m`, `sen68_temp_offset_c`, `recovery_min_interval_ms`. NVS 값은 통합 쪽이 읽어 여기 넣음 |
| 설정 | `hub.setAltitude(uint16_t m)` (SCD41 측정 멈춤→고도→재시작, 최대 5초 뒤 적용), `hub.setSen68TempOffset(float c)` (측정 중 적용) |
| FRC | `sensors::FrcRequest hub.forceRecalibration(uint16_t ppm, millis())`[^frc] |
| I2C 스캔 | `sensors::I2cScanResult hub.scanI2c()` (REQ-UI-25)[^scan] |
| 상태 변화 (이벤트 푸시용) | `hub.setStateListener(fn, ctx)`, `fn(sensors::Id, State from, State to, void* ctx)`가 `poll()` 안에서 불림 |
| 진단 | `hub.sen68()/scd41()/sht45()` → `.stats()` (ok·nack·crc·timeout·restarts), `.reinit(now)`, `hub.ze07().frames()/badFrames()/bytes()`, `hub.recoveries()`, `hub.sen68().fanSpeedWarning()` |
| native 테스트 | `lib/sensors/fake_bus.h` (`FakeI2c`, `FakeStream`)로 가짜 센서 응답 |

상태 규칙

| 상태 | 조건 |
|---|---|
| Missing | 부팅 후 응답 없음 (5초마다 재시도) |
| Warmup | SEN68 NOx·HCHO 나오기 전 (최대 120초) / SCD41 첫 값 전 / ZE07 예열 중 |
| Error | 3번 연속 실패·타임아웃 (값 NAN, 버스 9펄스 복구, 5초 뒤 재초기화) 또는 SEN68 상태 레지스터 오류 비트 (값은 유지) |

SEN68 자동 팬 세정 (REQ-SEN-13·15, 2026-12-03)

- 설정: `HubConfig.fan_clean_days`(0~30, 기본 7, 0 = 자동 청소 끔)·`HubConfig.fan_clean`을 NVS에서 넣음[^fanrec]
- 동작: 주기가 되면 `poll()` 안에서 저절로 세정
  - 약 12초 SEN68 Warmup → 상태 리스너에 Ok→Warmup→Ok가 감
- API
  - `hub.setFanCleanDays(d)`
  - 허브 시각을 받을 때마다 `hub.setClock(epoch_s, millis())` (시각 전 세정이면 여기서 일시를 거꾸로 채움)
  - 저장: `FanCleanRecord rec; if (hub.takeFanCleanSave(&rec))` → NVS (세정 직후·거꾸로 계산 때·가동 1시간마다)
  - 표시: `hub.fanClean()` → `FanCleanInfo` {`last_epoch`, `since_s`, `ever`, `days`, `running`, `done`, `failed`} → 기기 정보·`/api/info` `fan_clean`
  - 시험용 `hub.requestFanCleaning()`

## 3. 펌웨어 통합 → Edge 드라이버

HTTP API·이벤트 푸시 형식은 `docs/spec/design.md` DES-NET-03·04가 기준.

- `/api/status` 응답 예시 포함 (2026-12-03 `CLAUDE.md`에서 옮김)
- 바꾸면 `docs/spec/design.md`를 고치고 다른 세션에 알림
- Edge 세션은 실물 없이 `edge-driver/tools/`의 가짜 장치 서버 (Python)로 시험

## 4. 빌드·테스트 (Windows, 세 세션 공통)

`firmware/`에서 `pio`를 바로 실행 (설치는 [firmware-upload.md](firmware-upload.md))[^p-drive].

- 같은 폴더에서 동시에 빌드하면 깨짐 → 세션마다 작업 폴더 (git worktree)나 `PLATFORMIO_BUILD_DIR`을 따로

```powershell
pio test -e native
```

- 펌웨어 두 세션: 끝내기 전에 `pio test -e native` 전체와 자기 담당 env 빌드를 확인
- 화면 코드 (`src/display`)를 바꾸면 `pio test -e render` (c41a114): 실제 `src/display` 코드를 PC에서 그려 갱신 신호 색·모양 5개 검사, 그림 `firmware/.pio/render/`. 패널 설정 (반전·색 순서·방향)과 글자 겹침은 자동으로 못 잡음
- Edge: SmartThings CLI 있음 (`C:\Program Files\SmartThings\smartthings.exe`)
- Lua 런타임은 없음 → 설치 여부는 사용자에게 물음

## 5. 케이스·전장을 뺄 때 펌웨어에서 챙길 것

하드웨어 작업 없이도 펌웨어가 먼저 준비해 둘 항목과 담당 세션.

| 항목 | 왜 | 담당 |
|---|---|---|
| 전압 ADC (GPIO 34·35, 옛 S3는 4·5) | 분압 저항이 없어도 코드·보정값·경고는 먼저. 저항 없으면 NAN | 통합 ✅ 2026-12-03 (`-DAQ_HAS_VSENSE=1`로 켬) |
| 백라이트 구동 방식 플래그 | 실측 (10mA 기준)에 따라 PWM / 3.3V 고정. 고정이면 밝기 메뉴 숨김 | 통합 ✅ 2026-12-03 (`AQ_BACKLIGHT_PWM`) |
| 터치 보정을 메인 펌웨어 메뉴에 | 지금은 `env:tfttest`에서만 보정 가능 | 통합 ✅ 2026-12-03 (메뉴 › 터치 보정, BOOT 2초) |
| 시간 기준 (NTP 또는 허브) | RTC 없음. 1시간·24시간 그래프 (~~30일~~, DEC-DATA-06), 재부팅 뒤 기록 이어 붙이기에 필요 | 통합 ✅ 2026-12-03 허브 시각 (`/api/subscribe`의 `time`) + 가동시간 대체. NTP 안 씀 (DEC-NET-02) |
| 워치독, 브라운아웃 리셋 이유 기록 | 5V 강하로 재부팅되면 원인 확인 (`/api/info`) | 통합 ✅ 2026-12-03 |
| SEN68 온도 오프셋·SCD41 고도 적용 | 값은 케이스 조립 뒤 실측. 코드·API·NVS는 먼저 | 드라이버 + 통합 (통합 쪽 ✅ 2026-12-03) |
| SCD41 ASC 기간 (30초 저전력 모드) | 데이터시트 확인 후 설정 | 드라이버 ✅ 2026-12-03[^asc] |
| ZE07 예열, SEN68 시작 직후 NOx 없음 | 상태 Warmup으로 표시 | 드라이버 ✅ |
| 센서 오류 → 이벤트 푸시 | 상태 변화 감지는 드라이버, 전송은 통합 | 드라이버 + 통합 (통합 쪽 ✅ 2026-12-03) |
| Edge 커스텀 capability 등록·채널·허브 설치 | SmartThings 계정 작업이라 사용자가 직접 | Edge (안내) |

## 각주

[^env-esp32]: 본 보드 NodeMCU-32S (2026-12-04, DEC-HW-14).
[^p-drive]: 2026-12-03에는 긴 경로 문제로 PlatformIO를 `P:` 드라이브 (subst, 세션 임시 폴더)에 두고 썼음. 지금은 안 씀.
[^spec]: 요구사항·설계·결정·추적표. 옛 `docs/requirements.md`는 기록용.
[^setup]: Wire 100kHz GPIO 21·22 (본 보드 NodeMCU-32S, 옛 S3는 1·2), Serial1 9600 RX16 수신 전용, `hub.begin()`까지 함.
[^frc]: 결과 `Accepted / NotRunning / TooSoon(측정 3분 미만) / Busy / BadValue(400~2000 밖, DEC-SEN-08)`. 진행 결과는 `hub.frcResult()` (`status` None·Running·Done·Failed, `correction_ppm`). 약 1초 걸리고 끝나면 SCD41은 Warmup → Ok.
[^scan]: `found[]`/`n_found` (0x08~0x77 응답 주소), `expected[3]` (0x44·0x62·0x6B: `found`, `state`, `id` 문자열 예 "SCD41 시리얼 …"), `recoveries`. 동작 중 센서는 ping하지 않음, 새 명령 없음. 예상 밖 주소 설명은 `sensors::describeI2cAddr(addr)`.
[^fanrec]: `sensors::FanCleanRecord` {`last_epoch` 0=모름, `since_s` 세정 뒤 누적 가동 초, `ever` 세정 기록 있음}.
[^asc]: §3.8: 저전력 주기 모드도 기본 기간 그대로 (`docs/datasheets/README.md`).
