# 추적표 (REQ ↔ DES ↔ DEC ↔ 코드·시험 ↔ VER)

> **어느 안**: 두 안 공통 (수작업 안 v2 / PCB 보드 안). 구현·확인 상태는 v2 기기 기준, PCB판은 [10절](#10-pcb판-전용-pcb). [두 안 비교](README.md#두-안-한눈에)

요구사항마다 설계·결정·코드·시험·검증 방법과 지금 상태를 잇는 표. 무엇이 구현됐고 실물에서 확인됐는지 볼 때 봄.

- 요구사항 [requirements.md](requirements.md) · 설계 [design.md](design.md) · 결정 [decisions.md](decisions.md) · 옛 ID [id-map.md](id-map.md)
- 실물 확인 근거는 [../VERIFY_LOG.md](../VERIFY_LOG.md)

## 한눈에 보기

상태별 개수 (2026-12-08 표에서 셈, 2026-12-12 REQ-HW-08~19 더함·REQ-UI-48 부분 → 미확인 (확인 기록 대조), 2026-12-15 REQ-PWR-08·REQ-HW-21·22·REQ-PCB-01~13 더함, 2026-12-16 REQ-PCB-14 더함, 2026-12-25 표에서 다시 셈·REQ-ST-20·21 더함·REQ-SYS-07 부분·REQ-ST-20 확인·REQ-UI-62·63 더함, REQ-UI-64~66 더함·REQ-ST-21 부분, REQ-SEN-18~21·REQ-UI-67·68 더함, REQ-UI-68 실물 확인·REQ-SEN-18·21 부분 2026-12-25, REQ-UI-64 실물 확인·REQ-UI-66 부분 2026-12-25, 전체 214 = 유효 190 + 폐기 24, 2026-12-26 REQ-HW-12 폐기 → REQ-HW-23 더함 → 전체 215 = 유효 190 + 폐기 25, 2026-12-26 REQ-DATA-13·UI-69·70 더함 (구현 · 시험 통과 · 실물 미확인) → 전체 218 = 유효 193 + 폐기 25, 같은 날 세 개 실물 부분 확인, 2026-12-26 REQ-HW-24 더함 (설계) → 전체 219 = 유효 194 + 폐기 25, 2026-12-26 REQ-SEN-22·UI-71·72 더함 (구현 · 시험 통과 · 실물 미확인) → 전체 222 = 유효 197 + 폐기 25, 2026-12-26 REQ-NET-20 더함 (구현 · 시험 통과 · 실물 미확인) → 전체 223 = 유효 198 + 폐기 25, 2026-12-26 REQ-NET-21 더함 (구현 · 시험 통과 · 실물 미확인) → 전체 224 = 유효 199 + 폐기 25, 2026-12-28 REQ-NET-22 더함 (구현 · 시험 통과 · 실물 미확인) → 전체 225 = 유효 200 + 폐기 25, 2026-12-28 REQ-NET-22 실물 부분 확인, 2026-12-29 REQ-NET-23 더함 (구현 · 시험 통과 · 실물 부분 확인) → 전체 226 = 유효 201 + 폐기 25, 2026-12-31 REQ-NET-24·25 더함 (구현 · 시험 통과 · 실물 부분 확인)·REQ-UI-73 더함 (구현 · 시험 통과 · 실물 미확인)·REQ-NET-05 미확인 → 부분 → 전체 229 = 유효 204 + 폐기 25, 영역 절의 "유효" 줄을 표에서 다시 셈, 같은 날 REQ-UI-73 미확인 → 부분).

| 상태 | 개수 | 상태 칸 첫머리별 |
|---|---|---|
| 실물 확인 | 22 | 구현 · 실물 확인 12, 구현 · 시험 통과 · 실물 확인 10 |
| 실물 부분 확인 | 34 | 구현 · 실물 부분 확인 15, 구현 · 시험 통과 · 실물 부분 확인 19 |
| 실물 미확인 | 107 | 구현 · 실물 미확인 93, 구현 · 시험 통과 · 실물 미확인 14 |
| 설계 | 36 | 설계 초안 5: 4, 설계 17, 설계 · 시험 조각 확인 1, PCB판 (시험 배선, 주문 전) 14 |
| 미검증 | 2 | 실측·장시간 시험 필요 |
| 검증 | 3 | 검토·문서 |
| 확인 대기 | 5 | 후보 REQ-UI-57~61 (2026-12-14), 사용자 승인 전. 전체·유효 수에 안 셈 |
| 제외 | 1 | 승인 전에 뺀 후보 REQ-HW-20 (부저, 2026-12-17). 전체·유효·폐기 수에 안 셈 |
| 폐기 | 25 | 대체 ID는 상태 칸에. 폐기 전 실물 확인 기록이 있으면 "폐기 (실물 부분 확인 NodeMCU-32S, 폐기 전)" (VERIFY_LOG 대조용) |

영역별 (확인 = 실물 확인, 부분 = 실물 부분 확인).

| 영역 | 확인 | 부분 | 미확인 | 설계 | 미검증 | 검증 | 폐기 |
|---|---|---|---|---|---|---|---|
| [1. 시스템 (SYS)](#1-시스템-sys) | 0 | 1 | 6 | 1 | 0 | 2 | 0 |
| [2. 센서 측정 (SEN)](#2-센서-측정-sen) | 0 | 7 | 15 | 0 | 0 | 0 | 1 |
| [3. 전원 (PWR)](#3-전원-pwr) | 0 | 0 | 4 | 2 | 2 | 0 | 1 |
| [4. 하드웨어·케이스 (HW)](#4-하드웨어케이스-hw) | 0 | 2 | 1 | 19 | 0 | 0 | 3 |
| [5. 화면·터치 (UI)](#5-화면터치-ui) | 9 | 10 | 43 | 0 | 0 | 0 | 14 |
| [6. 네트워크·API (NET)](#6-네트워크api-net) | 2 | 8 | 15 | 0 | 0 | 0 | 0 |
| [7. 보안 (SEC)](#7-보안-sec) | 2 | 2 | 7 | 0 | 0 | 1 | 0 |
| [8. SmartThings Edge 드라이버 (ST)](#8-smartthings-edge-드라이버-st) | 9 | 2 | 9 | 0 | 0 | 0 | 2 |
| [9. 데이터 (DATA)](#9-데이터-data) | 0 | 2 | 7 | 0 | 0 | 0 | 4 |
| [10. PCB판 전용 (PCB)](#10-pcb판-전용-pcb) | 0 | 0 | 0 | 14 | 0 | 0 | 0 |

- 실물 확인 대상: NodeMCU-32S, SmartThings Hub v3[^targets]
- 본 보드 변경으로 생긴 미결은 [아래 표](#본-보드-변경으로-생긴-미결-2026-12-04-dec-hw-14)

## 읽는 법

표 칸은 REQ · DES · DEC · 코드 · 시험 · VER (방법) · 상태 순.

- **VER** 번호는 요구사항 번호와 같음 (`REQ-UI-05` → `VER-UI-05`)
- 방법: T native 테스트 · B 빌드 · H 실물 · M 계측 · R 검토 · A 분석
- 결정 열: 요구사항 '출처' 열에 적힌 DEC를 모은 것
- 코드 경로: `firmware/` 기준 (Edge는 `edge-driver/`)
- 시험 `test_xxx`: `firmware/test/test_xxx` (`pio test -e native`)
- 'Edge test_…': `edge-driver/tests/lua/test_…lua` (`python edge-driver/tests/run_tests.py`)
- 상태 칸의 긴 근거는 각주로 뺌. 실물 확인 행은 상태 칸에 대상 이름을 남김

| 상태 | 뜻 |
|---|---|
| 구현 · 실물 미확인 | 코드와 native 시험 통과, 실물·허브 미확인[^tests] |
| 일부 구현 · 미구현 | 승인된 요구사항, 코드 없음 |
| 설계 | 하드웨어 미조립 |
| 설계 (시험 배선 완료 …) | 다음 PCB판 요구사항. 회로도·시험 배선까지, PCB 주문 전 (2026-12-21, ~~개념 설계만 있고 회로도 전~~) |
| 미검증 | 실측·장시간 시험 필요 |
| 확인 대기 | 후보 요구사항, 사용자 승인 전 (설계·코드 없음) |
| 제외 | 승인 전에 사용자가 뺀 후보. 폐기 (승인 뒤 뺀 것)와 다름 |
| 검증 | 확인 끝 |

### 실물 bring-up 도구

| 빌드 환경 | 무엇을 봄 | 문서 |
|---|---|---|
| `env:esp32_i2cscan` | I2C 주소 0x44·0x62·0x6B | [project-log](../project-log.md) |
| `env:esp32_tfttest` | 화면 판별·터치 (두 화면 자동 판별, 2027-01-01 DEC-SYS-06) | [project-log](../project-log.md) |
| ~~`env:esp32_st7789_tfttest`~~ | 2027-01-01 삭제 → `env:esp32_tfttest` (DEC-SYS-06). 옛: 화면·터치·터치 보정 (이번 화면 ST7789 고정, DEC-HW-26, 03d9039) | [firmware-upload.md](../firmware-upload.md) |
| `env:esp32_sensortest` | 화면 없이 센서 배선 (I2C·풀업·값, 손납땜 중 확인용, 3980797) | [bringup-sensor-test.md](../bringup-sensor-test.md) |

## 본 보드 변경으로 생긴 미결 (2026-12-04, DEC-HW-14)

상태 개수는 바꾸지 않고 해당 행에 ⚠로 표시함. 자세한 것은 [design.md](design.md) DES-HW-07 "본 보드 변경 영향".

| 미결 | 영향받는 REQ | 내용 |
|---|---|---|
| OTA 없음 → 해결·실물 확인 (2026-12-04) | REQ-NET-14, REQ-SEC-04 | `env:esp32` 파티션 변경, `AQ_HAS_OTA=1` (DEC-NET-07)[^ota]<br>NodeMCU-32S에서 OTA 두 번 성공, 틀린 토큰 거부<br>미확인: 빈 토큰, 재생성 뒤 옛 토큰, 업로드 중단 |
| PSRAM 없음 | REQ-UI-33, REQ-SYS-07 | 화면 8비트 색(256색) 스프라이트<br>그래프 기록 내부 RAM → 24시간 시험에서 `free_heap` 확인 |
| 핀·ADC | REQ-PWR-04~06, REQ-HW-02 | 전압 ADC GPIO 34·35: 클래식 ESP32 ADC 정확도 실측<br>`AQ_HAS_VSENSE=0`<br>남는 핀 13·14·17·36·39뿐 |
| USB-C·5V 경로 | REQ-PWR-01·02 | 보드 USB-C → 5V/VIN 핀 경로의 다이오드·전압 강하, 보드 LDO 부품 실측 필요<br>보드 크기도 실측 필요 (USB-C 변형) |

## 1. 시스템 (SYS)

유효 10: 부분 1 · 미확인 6 · 설계 1 · 검증 2.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-SYS-01 | DES-SYS-01, DES-SEN-01 | — | lib/sensors, lib/api | test_sensors, test_api | VER-SYS-01 (H) | 구현 · 실물 미확인 |
| REQ-SYS-02 | DES-SYS-01 | DEC-SEN-01 | (BOM) | R: 센서 구성 | VER-SYS-02 (R) | 설계 (하드웨어 미조립) |
| REQ-SYS-03 | DES-SYS-02 | DEC-SYS-06 | firmware/platformio.ini (env 7개) | B: env:esp32 (본 보드 NodeMCU-32S, DEC-HW-14), ~~env:esp32s3 (옛 S3)~~ 2027-01-01 삭제 | VER-SYS-03 (R) | 검증 (R) |
| REQ-SYS-04 | DES-SYS-01, DES-NET-05, DES-NET-14 | DEC-NET-02, DEC-NET-15, DEC-NET-17 | src/net (NTP 삭제), lib/util (`epochValid`: 2024-01-01 이후만 유효). 직결 빌드 예외: lib/st_ntp·src/app/st_ntp_ctl·src/st (0.5.0, 직결일 때만, REQ 보충 2026-12-31) | test_net, test_util (test_epoch_valid_boundary), Edge test_driver_subscribe | VER-SYS-04 (H) | 구현 · 실물 미확인 |
| REQ-SYS-05 | DES-UI-02 | — | lib/ui/menu, lib/api | test_menu (2초 누름), test_api (401) | VER-SYS-05 (R·T·H) | 구현 · 실물 미확인 |
| REQ-SYS-06 | — | — | README.md | R | VER-SYS-06 (R) | 검증 (문서) |
| REQ-SYS-07 | DES-SYS-03 | — | 전체 | H: 24시간 시험 | VER-SYS-07 (H) | 구현 · 실물 부분 확인 (NodeMCU-32S, aqmon-2d70 SEN68·ZE07만 23시간 52분 오류 0 2026-12-25, SEN68·SHT45·ZE07 20시간 14분 오류 0 2026-12-26, SCD41 빠짐, **네 센서 손 케이스 조립 상태 65.7시간 연속·센서 통신 오류 0 2026-12-26~29** — 기준 대조: 가동시간 끊김 없음 충족, 메모리 여유 감소 없음은 최소값 68.3KB만 있고 추세 미확인 → 부분 유지)[^sys-07]; 리팩토링 판 0.5.1-533a 두 기기 8시간 (손 케이스 허브·빵판 직결) 재부팅·통신 오류·I2C 복구·끊김 0 (2027-01-01, [측정](../measurements/2027-01-01-refactor-8h-report.md)), 손 케이스 여유 메모리 약 5KB 오르내림 원인 미확인, 24시간 미확인 |
| REQ-SYS-08 | DES-SYS-03 | — | src/main.cpp (task_wdt) | H | VER-SYS-08 (H) | 구현 · 실물 미확인 |
| REQ-SYS-09 | DES-SYS-03 | — | src/main.cpp, lib/api | test_api | VER-SYS-09 (T·H) | 구현 · 실물 미확인 |
| REQ-SYS-10 | DES-UI-06 | DEC-NET-02 | lib/settings (`tz_offset_min`), lib/ui/ui_logic (`localMinuteOfDay`, `formatLocalClockTz`), lib/api, src/display/screen_info.cpp (기기 정보 현지 시각) | test_ui (test_local_minute_of_day_and_tz, test_format_local_clock_with_tz), test_settings, test_api (test_settings_sleep_tz_fan_clean) | VER-SYS-10 (T) | 구현 · 실물 미확인[^sys-10] |

## 2. 센서 측정 (SEN)

유효 22: 부분 7 · 미확인 15. 폐기 1.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-SEN-01 | DES-SEN-01 | DEC-SEN-03 | lib/sensors, lib/sensirion_data (`sen68FromWords`·`scd4xFromWords`, data-ready `sen6xReady`·`scd4xReady`) | test_sensors, test_sensirion_data (test_words_match_bytes, test_ready_word_masks) | VER-SEN-01 (H) | 구현 · 실물 부분 확인 (NodeMCU-32S)[^sen-01-dev] |
| REQ-SEN-02 | DES-SEN-05 | DEC-SEN-04 | lib/sensors/sen68_driver | test_sensors (test_sen68_normal: 세정 밖 stop 없음, test_sen68_fan_cleaning_sequence) | VER-SEN-02 (R·T) | 구현 · 실물 미확인[^sen-02] |
| REQ-SEN-03 | DES-SEN-01, DES-NET-03 | DEC-SEN-09 | lib/bridge (`temp_select.h` `pickTemperature`, `fillSnapshot`), lib/ui/snapshot.h (`TempSource`, `tempSourceKey`·`tempSourceLabel`), lib/api (`temp_source`), src/display/screen_main.cpp (`drawTile` 출처 표시), src/app/snapshot_ctl (`fillDemo`: 대표 값 없을 때만, `collect`: 설정 `temp_source_mode` 전달), 수동 고정: lib/ui/settings_model.h (`TempSourceMode`), lib/settings (태그 22 `temp_source_mode`), lib/api (`/api/settings` `temp_source_mode`), lib/ui/menu (`Page::TempSource`), src/display/screens.cpp (`drawTempSource`: 데이터시트 정확도) | test_bridge (+ readings_bridge.h static_assert: 상태·센서 순서·개수·raw 크기, test_temp_prefers_sht45_when_ok_or_warming, test_temp_falls_back_to_sen68_when_sht45_missing_or_error, test_temp_falls_back_to_scd41_then_none, test_temp_returns_to_sht45_immediately, test_temp_fixed_mode_uses_only_that_sensor, test_snapshot_gets_representative_and_per_sensor_climate), test_api (test_status_json_matches_schema, test_status_temp_source_values, test_settings_temp_source_mode), test_settings (test_v1_golden_bytes_load_with_auto_temp_source, test_temp_source_mode_sanitize), test_menu (test_temp_source_page), 시뮬레이터 main_fallback.png·temp_source.png | VER-SEN-03 (T, H) | 구현 · 실물 부분 확인 (NodeMCU-32S)[^sen-03] |
| REQ-SEN-04 | DES-SEN-02, DES-DATA-02 | — | lib/sensors/scd41_driver, lib/settings | test_sensors, test_settings | VER-SEN-04 (T·H) | 구현 · 실물 미확인 |
| REQ-SEN-05 | DES-SEN-02 | DEC-SEN-03 | lib/sensors/scd41_driver | test_sensors | VER-SEN-05 (T) | 구현 · 실물 미확인 |
| REQ-SEN-06 | DES-SEN-02 | DEC-SEN-08 | lib/sensors/scd41_driver (`kFrcMinPpm·kFrcMaxPpm`), lib/api, lib/ui/settings_model.h (`kFrcRange`), lib/bridge/info_bridge.h (`toFrcStart`·`frcStatusKey`) | test_sensors (test_scd41_frc, 399·2001 거부), test_api (test_calibrate_co2, 399 거부·400 허용), test_menu, test_bridge (test_frc_status_and_request_mapping) | VER-SEN-06 (T·H) | 구현 · 실물 미확인 |
| REQ-SEN-07 | DES-SEN-05 | — | lib/sensors/sen68_driver, lib/settings | test_sensors, test_settings | VER-SEN-07 (T·H) | 구현 · 실물 미확인 |
| REQ-SEN-08 | DES-SEN-01 | — | lib/sensors | test_sensors | VER-SEN-08 (T) | 구현 · 실물 미확인 |
| REQ-SEN-09 | DES-SEN-01 | — | lib/sensors, lib/api | test_sensors, test_api | VER-SEN-09 (T) | 구현 · 실물 미확인 |
| REQ-SEN-10 | DES-SEN-03 | — | lib/sensors (`DriverBase::enter(state, clear_values)`: SEN68 상태 레지스터 오류는 값 유지, `failInit` 처음 3번 복구 요청), lib/sensors/sensor_hub (`begin` 부팅 복구, 89175d1), lib/i2c_check | test_sensors (test_sen68_missing·test_hub_all_sensors: 초기화 복구), test_i2c_check | VER-SEN-10 (T·H) | 구현 · 실물 부분 확인 (NodeMCU-32S, aqmon-2d70 버스 복구 동작, 2026-12-24. 2026-12-26 SDA·SCL 핀 사이를 벌린 뒤 네 센서 41분 오류 0, 유력한 원인 땜 자리 간헐 접촉·확정 아님) |
| REQ-SEN-11 | DES-SEN-04, DES-HW-03 | DEC-HW-09 | lib/ze07, lib/sensors/ze07_driver | test_ze07, test_sensors | VER-SEN-11 (T) | 구현 · 실물 미확인 |
| REQ-SEN-12 | DES-SEN-01, DES-HW-06 | DEC-SEN-02 | lib/sensors/scd41_driver, src/bringup/i2c_scan.cpp | test_sensors, test_sensirion_data | VER-SEN-12 (H) | 구현 · 실물 부분 확인 (NodeMCU-32S)[^sen-12] |
| REQ-SEN-13 | DES-SEN-05 | DEC-SEN-07 | lib/sensors/sen68_driver, lib/sensors/fan_clean, lib/sensors/sensor_hub | test_sensors (test_fan_clean_schedule, test_sen68_fan_cleaning_sequence·failure_recovers, test_hub_fan_cleaning) | VER-SEN-13 (T·H) | 구현 · 실물 미확인[^sen-13] |
| REQ-SEN-14 | DES-SEN-01, DES-DATA-01 | DEC-SEN-06 | lib/bridge, lib/history | test_bridge, test_history | VER-SEN-14 (T) | 구현 · 실물 미확인 |
| REQ-SEN-15 | DES-SEN-05 | — | lib/sensors/fan_clean, lib/sensors/sensor_hub (`fanClean()`, `takeFanCleanSave()`, `setClock()`), src/storage (NVS "aqfan"), src/main.cpp (`onConfigChanged` 주기), src/app/snapshot_ctl (`saveFanCleanIfDue`), lib/api (`fan_clean`), src/display/screen_info.cpp (기기 정보) | test_sensors (test_fan_clean_schedule, test_fan_clean_record_restored_unknown_epoch, test_hub_fan_cleaning), test_api (test_info_fan_clean_and_link_stats) | VER-SEN-15 (T) | 구현 · 실물 미확인 |
| REQ-SEN-16 | DES-SEN-01 | — | lib/sensors (stats()), lib/api (`/api/info` `link`), lib/bridge/info_bridge.h (`fillInfoFromHub`), src/app/api_backend | test_sensors, test_api (test_info_fan_clean_and_link_stats), test_bridge (test_info_filled_from_hub) | VER-SEN-16 (T) | 구현 · 실물 미확인[^sen-16] |
| REQ-SEN-17 | DES-SEN-01, DES-NET-03 | DEC-SEN-10 | lib/sensors (`readings.h` `warm_until_ms`·`learn_until_ms`, sen68_driver 시작 전 data ready 묻기·`setWarm`·팬 세정 PM 예열, scd41_driver 유효 값 2개째, ze07_driver 3분), lib/bridge/readings_bridge.h (`applyWarmup`: NAN·남은 초·상태), lib/ui (`items.h` `itemWarmLeft`·`itemLearning`, `formatWarmLeft`), lib/api (`warmup_s`·`learning`), src/main.cpp (학습 중 경고 판정 안 함), src/display/screen_main.cpp·screen_sensors.cpp ("예열 m:ss"), 시뮬레이터 main_warmup.png·sensors_warmup.png | test_sensors (test_sen68_fresh_start_sets_value_warmup, test_sen68_already_measuring_no_warmup, test_scd41_warmup_until_second_reading), test_bridge (test_warmup_hides_values_and_marks_sensor), test_api (test_status_warmup_fields, test_status_json_matches_schema), test_ui (test_format_warm_left) | VER-SEN-17 (T, H) | 구현 · 실물 부분 확인 (NodeMCU-32S) |
| REQ-SEN-18 | DES-SEN-06 | DEC-SEN-11 | lib/sensors/sensor_actions.h, lib/sensors/sensor_hub (`startAction`·`actionStatus`·`fanState`), sen68·sht45·scd41 드라이버, src/app/action_ctl (`startSensorAction`) | test_sensors (동작 순서·대기·실패 뒤 재개·동시 실행 막기·동작 사건), test_api (`fan_state`) | VER-SEN-18 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, 팬 지금 청소 2026-12-25, SCD41 자가 진단 2026-12-26)[^sen-18] |
| REQ-SEN-19 | DES-SEN-06 | DEC-SEN-11 | lib/sensors/sht45_driver (가열·5분 보류), lib/bridge/temp_select.h (`pickTemperature`), lib/ui/sensor_functions (`heatDryNote`) | test_sensors (5분 보류), test_bridge (대체·안내 여섯 경우) | VER-SEN-19 (T·H) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-SEN-20 | DES-SEN-06, DES-NET-03 | DEC-SEN-11 | lib/sensors/scd41_driver (간격·ASC), lib/ui/settings_model.h·lib/settings/config.cpp (`scd41_fast`·`scd41_asc`, 태그 26·27) | test_sensors, test_settings (0.4.0 저장값 읽기) | VER-SEN-20 (T·M) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-SEN-21 | DES-SEN-07, DES-NET-03 | DEC-SEN-12 | lib/sensors/sensor_hub (`patrolI2c`), lib/sensors/i2c_log.h, lib/api (`buildI2cLog`, `i2c_scan`), firmware/tools/soak_log.py | test_sensors (`test_hub_i2c_patrol*`, 간격 전환·고리 버퍼), test_api (i2c_log 형식·since·최악 크기) | VER-SEN-21 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, 팬 청소 때 0.5초 → 60초 복귀, 2026-12-25)[^sen-21] |
| REQ-SEN-22 | DES-SEN-07, DES-DATA-02, DES-NET-03 | DEC-SEN-13 | lib/ui/settings_model.h (`i2c_khz`·`kI2cKhzChoices`), lib/settings (태그 28), src/sensors/arduino_sensors (`WireBus::setHz`·`i2cHz`), src/main.cpp·src/app/action_ctl·api_backend, lib/evlog (`I2cSpeed`), lib/api (`i2c_scan.khz`) (ea10cca·8a3040f) | test_settings, test_menu, test_ui, test_evlog, test_api, test_render | VER-SEN-22 (T·H) | 구현 · 시험 통과 · 실물 미확인 (0.4.1-5a7d OTA, 확인 전) |
| REQ-SEN-90 | — | — | — | — | — | 폐기 → REQ-SEN-03 (2026-12-05) |

## 3. 전원 (PWR)

유효 8: 미확인 4 · 설계 2 · 미검증 2. 폐기 1.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-PWR-01 | DES-PWR-01 | DEC-PWR-02 | — | R | VER-PWR-01 (R) | 설계 (하드웨어 미조립) |
| REQ-PWR-02 | DES-PWR-01, DES-PWR-04 | — | — | M: 5V 최저값 | VER-PWR-02 (M) | 미검증 (실측 필요)[^pwr02-v5] |
| REQ-PWR-03 | DES-PWR-02 | DEC-PWR-06, DEC-PWR-10 | — | M | VER-PWR-03 (M) | 미검증 (실측 필요) |
| REQ-PWR-04 | DES-PWR-03 | DEC-PWR-01, DEC-PCB-17 | lib/power_monitor, src/power/voltage | test_power | VER-PWR-04 (T·M) | 구현 · 실물 미확인[^pwr-04] |
| REQ-PWR-05 | DES-PWR-03 | — | lib/power_monitor | test_power | VER-PWR-05 (T) | 구현 · 실물 미확인 |
| REQ-PWR-06 | DES-PWR-03 | DEC-PWR-09 | lib/power_monitor (5V 경고 4.60V, e056b7e) | test_power | VER-PWR-06 (T·H) | 구현 · 실물 미확인 |
| REQ-PWR-07 | DES-PWR-03 | — | lib/power_monitor, lib/settings, lib/api | test_power, test_api | VER-PWR-07 (T) | 구현 · 실물 미확인 |
| REQ-PWR-08 | DES-PWR-01 | DEC-PWR-08, DEC-PWR-06, DEC-PCB-04 | — | H | VER-PWR-08 (H·R) | 설계 (v2 보드 USB-C, 조립 전) |
| REQ-PWR-90 | — | — | — | — | — | 폐기 → REQ-PWR-01 |

## 4. 하드웨어·케이스 (HW)

유효 22: 부분 2 · 미확인 1 · 설계 19. 폐기 3. REQ-HW-08~19는 2026-12-12 사용자 승인

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-HW-01 | DES-HW-02, DES-HW-03 | DEC-HW-02, DEC-HW-26, DEC-SYS-06 | src/display/lgfx_config.h, lib/ui/panel_id (`isId8181`, 0b3419a) | test_ui (판별), B: env:esp32_tfttest (~~env:tfttest·esp32_st7789_tfttest~~ 2027-01-01 삭제) | VER-HW-01 (H) | 구현 · 실물 부분 확인 (NodeMCU-32S, ST7789 화면 aqmon-2d70, 2026-12-23; 자동 판별 빌드 하나 `esp32_st24_nobt_ota` 0.5.1-92eb로 두 화면 판별·표시 2026-12-31) |
| REQ-HW-02 | DES-HW-03, DES-HW-07 | DEC-HW-01, DEC-HW-14 (DEC-HW-12 대체) | include/pins_nodemcu32s.h (본 보드), include/board.h (보드 기능 플래그, 보드 매크로 없으면 #error), ~~include/pins_esp32s3.h (옛 S3 표)~~ (2027-01-01 삭제, 태그 fw-v0.5.1, DEC-SYS-06) | R | VER-HW-02 (R) | 구현 · 실물 미확인 |
| REQ-HW-03 | DES-HW-01, DES-HW-11, DES-FAB-01~02 | DEC-HW-08, DEC-HW-10, DEC-HW-11, DEC-HW-13, DEC-HW-14, DEC-HW-20, DEC-HW-21, DEC-HW-22, DEC-HW-23, DEC-HW-24, DEC-HW-25, DEC-HW-27 | docs/draft/v3/fold-panel-top.svg·docs/draft/v3/case-fold-assembly.svg (폴드 판 초안 5, NodeMCU-32S, 생성 docs/gen_fold_case_draft.py)[^hw-draft]. 이전 초안 docs/old/case-layout/case-layout-v5.svg (옛 S3) | R | VER-HW-03 (R) | 설계 초안 5[^hw-03] |
| REQ-HW-04 | DES-HW-01 | DEC-HW-10, DEC-HW-27 | docs/draft/v3/fold-panel-top.svg·docs/draft/v3/panel3-sen6x-upright.svg (SHT45는 판 3, 앞이 열림 (DEC-HW-27), 발열원과 거리는 실측 뒤 확인). QT 연결·SEN68 커넥터 자리 실물 사진대로 b75cc98, SEN68 선 몸체에 감기 기본·보드 아래 예비 533e188 (2026-12-26) | M | VER-HW-04 (M) | 설계 초안 5 (하드웨어 미조립) |
| REQ-HW-05 | DES-HW-01 | DEC-HW-10, DEC-HW-13 | docs/draft/v3/fold-panel-top.svg·docs/draft/v3/case-fold-assembly.svg (뒷벽 없이 판 3 개구부 (옛 창)) | R | VER-HW-05 (R) | 설계 초안 5[^hw-05] |
| REQ-HW-06 | DES-HW-02 | DEC-HW-26 | src/display/lgfx_config.h | H | VER-HW-06 (H) | 구현 · 실물 부분 확인 (NodeMCU-32S, ST7789 화면 aqmon-2d70 책상 위, 케이스 장착 미확인, 2026-12-23) |
| REQ-HW-07 | DES-HW-01, DES-HW-10 | DEC-HW-14, DEC-HW-25 | docs/draft/v3/fold-panel-top.svg | M | VER-HW-07 (M) | 설계 초안 5[^hw-07] |
| REQ-HW-08 | DES-HW-15, DES-HW-08, DES-HW-09, DES-HW-16 | DEC-HW-24, DEC-PCB-19, DEC-HW-28 | docs/gen_fold_case_draft.py plate_path_check·tft_solder_check (238e0d6 TFT 연선 직접 납땜, DEC-HW-28, ~~tft_jumper_check~~)·bundle_pin_check·ZE07 6번 핀 쪽 기울기 (틈 차이 0.5, a690755), 세운 SEN6x 보드 GH 자리·QT 플러그 ↔ ZE07·SEN68 선 출구·내리기·접기 (4dd5ad2), docs/cad/check_assembly.py (c893f4f: 부품 간섭 0, 경로 2~7 ok, 단계 4 뒤로 0.5), docs/cad/assembly-viewer.html | A | VER-HW-08 (A, H) | 설계 |
| REQ-HW-09 | DES-HW-15 | DEC-HW-15, DEC-HW-24, DEC-HW-28 | docs/build-manual.md §5.7, docs/review/assembly/, docs/cad/assembly-viewer.html | R | VER-HW-09 (R, H) | 설계 |
| REQ-HW-10 | DES-HW-08 | DEC-HW-16 | docs/draft/v3/case-fold-assembly.svg (옆벽) | R | VER-HW-10 (R) | 설계 |
| REQ-HW-11 | DES-HW-01, DES-HW-12 | DEC-HW-22 | docs/draft/v3/case-fold-assembly.svg (앞벽 개구부) | R | VER-HW-11 (R, H) | 설계 |
| REQ-HW-12 | — | — | — | — | — | 폐기 → REQ-HW-23 (2026-12-26) |
| REQ-HW-13 | DES-HW-11, DES-HW-12 | DEC-HW-13 | 생성기 EXT 3.5, docs/review/clearances/12 | R | VER-HW-13 (R, H) | 설계 |
| REQ-HW-14 | DES-HW-13, DES-HW-16, DES-FAB-11 | DEC-HW-21 | fab_check·dxf_readback, docs/cad/case_model.py real_2d (계획) | R | VER-HW-14 (R) | 설계 (계획 포함) |
| REQ-HW-15 | DES-HW-10, DES-HW-17 | DEC-HW-13, DEC-HW-25 | wiring_check (판1 교차 4), docs/review/assembly/12·13 | R | VER-HW-15 (R, H) | 설계 |
| REQ-HW-16 | DES-HW-14, DES-FAB-10 | DEC-HW-21, DEC-HW-25 | sheet_check, docs/draft/v2/case-sheet-layout.dxf (격벽 2장, 여분 1) | R | VER-HW-16 (R) | 설계 |
| REQ-HW-17 | DES-HW-12, DES-HW-13, DES-FAB-01~07 | DEC-HW-21 | docs/measurements/2026-12-09-fit-coupon.md | H | VER-HW-17 (H) | 설계 · 시험 조각 확인 (본 가공 전) |
| REQ-HW-18 | DES-HW-15 | DEC-HW-15 | docs/build-manual.md | H | VER-HW-18 (H) | 설계 |
| REQ-HW-19 | DES-HW-08 | DEC-HW-16 | plate_path_check (SD 슬롯 면 접촉) | R | VER-HW-19 (R, H) | 설계 |
| REQ-HW-20 | — | DEC-PCB-15 | — | — | — | 제외 (후보 부저, 2026-12-17 사용자) |
| REQ-HW-21 | DES-HW-01, DES-HW-11 | DEC-HW-08, DEC-PCB-10, DEC-PCB-09, DEC-PCB-15, DEC-PCB-16, DEC-PCB-17, DEC-PCB-18, DEC-PCB-19 | — | R | VER-HW-21 (R) | 설계 (v2가 기준 크기, 다음 판부터) |
| REQ-HW-22 | DES-HW-09 | DEC-HW-23, DEC-HW-30, DEC-PCB-06, DEC-PCB-14 | docs/build-manual.md, docs/pcb/solder.md | R (직접 납땜하는 선 수: v2 약 25 → PCB판 0) | VER-HW-22 (R) | 설계 (PCB판이 설계에서 충족, 실물 미확인) |
| REQ-HW-23 | DES-HW-09, DES-HW-08, DES-HW-17 | DEC-HW-28, DEC-HW-11, DEC-HW-23 | tft_solder_check (238e0d6 TFT 연선 직접 납땜, DEC-HW-28, ~~tft_jumper_check~~)·bundle_pin_check, docs/wiring-harness.md, docs/cad/wire-lengths.md, docs/review/assembly/04~13 | A, H | VER-HW-23 (A, H) | 설계 (도면 계산, 실물 확인 전) |
| REQ-HW-24 | DES-HW-01 | DEC-HW-29 | gen_fold_case_draft.py `pen_check()`, docs/draft/v3 뚜껑 구멍 Ø3.6 두 개 (오른쪽·왼쪽)·pen-slot.svg·pen-hole-template-1to1.pdf (0dd6a2a·8c0a1f0·e7a01e3) | A, H | VER-HW-24 (A, H): 펜 꽂고 빼기 (양쪽 구멍), 돌기 걸림, 뚜껑 닫힘, 왼쪽 선 다발 테이프와 안 닿음 — 미확인 | 설계 (도면 v3, 실물 확인 전) |
| REQ-HW-90 | — | — | — | — | — | 폐기 → REQ-HW-02 |
| REQ-HW-91 | — | — | — (lux·동작 로직과 시험 삭제 2026-12-03) | — | — | 폐기 → REQ-HW-02, REQ-UI-30 |

## 5. 화면·터치 (UI)

유효 62: 확인 9 · 부분 10 · 미확인 43. 폐기 14.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-UI-01 | DES-UI-01, DES-UI-05, DES-NET-07 | DEC-PWR-01, DEC-UI-28, DEC-UI-30, DEC-UI-49 | src/display/screen_main.cpp, lib/ui/ui_logic (`formatClock`·`wifiBars`), lib/ui/touch_layout.h (`kMenuButton`) | test_ui, test_menu, H | VER-UI-01 (T, H) | 구현 · 시험 통과 · 실물 확인 (NodeMCU-32S)[^ui-01] |
| REQ-UI-02 | DES-UI-01 | DEC-UI-01 | src/display/screen_main.cpp | H (시뮬레이터) | VER-UI-02 (H) | 구현 · 실물 미확인 |
| REQ-UI-03 | — | DEC-UI-41 | — | — | — | 폐기 (실물 부분 확인 NodeMCU-32S, 폐기 전) → REQ-UI-48 (2026-12-05) |
| REQ-UI-04 | DES-UI-01 | DEC-UI-03 | lib/ui/items.h | H | VER-UI-04 (H) | 구현 · 실물 미확인 |
| REQ-UI-05 | DES-UI-04 | DEC-UI-04 | lib/ui/alert | test_ui | VER-UI-05 (T) | 구현 · 실물 미확인 |
| REQ-UI-06 | DES-UI-05 | — | src/display | H | VER-UI-06 (H) | 구현 · 실물 미확인 |
| REQ-UI-07 | DES-UI-04 | DEC-UI-21 | lib/ui/alert | test_ui | VER-UI-07 (T) | 구현 · 실물 미확인 |
| REQ-UI-08 | DES-UI-04 | DEC-UI-07 | lib/ui/alert | test_ui, test_api (test_validate_threshold_rules) | VER-UI-08 (T) | 구현 · 실물 미확인 |
| REQ-UI-09 | DES-UI-04 | DEC-UI-08 | lib/ui/alert | test_ui | VER-UI-09 (T·R) | 구현 · 실물 미확인 |
| REQ-UI-10 | DES-UI-02, DES-UI-04 | — | lib/ui/menu, lib/ui/alert (`formatThresholdValues`·`sameThresholdValues`·`thresholdDecimals`), src/display/screen_settings.cpp | test_menu, test_ui (test_threshold_text_and_same_values) | VER-UI-10 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-11 | DES-UI-01 | DEC-UI-07, DEC-UI-38 | src/display/screen_settings.cpp (`drawThresholds` 4열 표, 편집 화면 조건·근거), lib/ui/touch_layout.h (`thresholdRow`, `kThrCol*`) | test_menu (test_threshold_table_columns_fit), 시뮬레이터 thresholds.png·threshold_edit.png | VER-UI-11 (H) | 구현 · 실물 미확인 |
| REQ-UI-12 | DES-UI-04 | — | lib/ui/alert, src/display/screen_settings.cpp | H | VER-UI-12 (H) | 구현 · 실물 미확인 |
| REQ-UI-13 | DES-UI-04 | — | lib/ui/alert | test_menu, test_api | VER-UI-13 (T) | 구현 · 실물 미확인 |
| REQ-UI-14 | DES-UI-04 | — | lib/ui/menu | test_menu | VER-UI-14 (T) | 구현 · 실물 미확인 |
| REQ-UI-15 | DES-UI-02 | — | lib/ui/menu | test_menu | VER-UI-15 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-16 | DES-DATA-01 | DEC-UI-06, DEC-UI-31, DEC-DATA-06 | lib/history, lib/ui/touch_layout.h | test_history, test_menu | VER-UI-16 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-17 | DES-DATA-01, DES-UI-05 | DEC-UI-06 | lib/history, src/display/screen_graph.cpp | test_history | VER-UI-17 (H) | 구현 · 실물 미확인 |
| REQ-UI-18 | DES-UI-05 | DEC-UI-05 | src/display/screen_graph.cpp | H | VER-UI-18 (H) | 구현 · 실물 미확인 |
| REQ-UI-19 | DES-UI-05 | DEC-UI-05 | src/display/screen_graph.cpp | H | VER-UI-19 (H) | 구현 · 실물 미확인 |
| REQ-UI-20 | DES-UI-05 | DEC-UI-31 | lib/ui/graph_scale (`graphScale`·`graphTimeDivs`·`graphTimeLabel`), src/display/screen_graph.cpp | test_ui (test_graph_scale_*: CO2·온도 2.5 간격·최소 폭·0 자르기·350개 범위 불변식, test_graph_time_axis_labels), H | VER-UI-20 (T) | 구현 · 실물 미확인 |
| REQ-UI-21 | — | DEC-UI-40 | — | — | — | 폐기 → REQ-UI-45, REQ-UI-46 (2026-12-05) |
| REQ-UI-22 | — | — | — | — | — | 폐기 → REQ-UI-52 (2026-12-06) |
| REQ-UI-23 | DES-UI-01 | DEC-UI-41 | lib/sensors/readings.h, lib/ui/snapshot.h (`sht45_*`·`sen68_*`·`scd41_*` 온습도, `sen68_status`), lib/bridge, src/display/screen_sensors.cpp (`buildSections`) | test_bridge (test_snapshot_gets_representative_and_per_sensor_climate), 시뮬레이터 sensors.png | VER-UI-23 (H) | 구현 · 실물 확인 (NodeMCU-32S)[^ui-23] |
| REQ-UI-24 | DES-UI-03 | — | lib/touch, lib/ui/menu | test_touch, test_menu | VER-UI-24 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-25 | DES-SEN-01, DES-UI-01 | — | lib/sensors/sensor_hub·sensor_hub_i2c (scanI2c, describeI2cAddr, `kExpectedI2cAddrs`·`isExpectedI2cAddr`), lib/sensors/bus.h (`classifyLine`, 선 상태 33ce4c5), src/display/screen_sensors.cpp, src/app/action_ctl | test_sensors (test_hub_scan: 예상 셋·짐작 목록·"예상 밖 장치", test_expected_i2c_addresses_match_drivers, test_classify_line) | VER-UI-25 (H) | 구현 · 실물 확인 (NodeMCU-32S) · 선 상태는 기기 확인 전 |
| REQ-UI-26 | DES-UI-01 | DEC-SYS-03, DEC-UI-47 | lib/ui/ui_logic (`formatFanClean`), src/display/screen_info.cpp (팬 세정 줄), src/app/snapshot_ctl, lib/sysstat (`MinMaxWindow`), src/app/snapshot_ctl (`collect` 1초 표본 → 스냅샷 `free_heap_min_24h`·`free_heap_max_24h`), lib/api (`/api/info` 두 키), src/display/screen_info.cpp (24시간 줄), src/app/snapshot_ctl (8비트 힙 값, 0.3.2), src/display/screen_info.cpp (RAM 두 줄 "/" 맞춤, 0.3.3 da8daec) | test_ui (test_format_fan_clean), test_sysstat (6개), test_api `test_info_free_heap_24h`, 시뮬레이터 info.png, H | VER-UI-26 (H) | 구현 · 실물 부분 확인 (NodeMCU-32S) |
| REQ-UI-27 | DES-UI-02 | DEC-UI-10 | lib/ui/menu | test_menu | VER-UI-27 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-28 | DES-UI-02 | — | src/app/input_ctl (화면 켜는 누름 버리기) | test_menu | VER-UI-28 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-29 | DES-UI-06 | — | lib/ui/ui_logic | test_ui | VER-UI-29 (T) | 구현 · 실물 미확인 |
| REQ-UI-30 | DES-UI-06, DES-HW-05 | DEC-HW-05 | lib/ui/ui_logic, lib/ui/menu (AQ_BACKLIGHT_PWM, −/+ 표 `kDisplaySteppers`) | test_ui, test_menu | VER-UI-30 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-31 | DES-UI-02 | — | lib/ui/menu | test_menu | VER-UI-31 (T) | 구현 · 실물 미확인 |
| REQ-UI-32 | DES-UI-02 | DEC-UI-39 | lib/ui/touch_layout.h | R (2026-12-05 값 대조), 메뉴 줄 실물 사용자 확인 | VER-UI-32 (R·H) | 구현 · 실물 미확인 (메뉴 28px 줄만 사용자 확인) |
| REQ-UI-33 | DES-UI-05 | DEC-UI-23, DEC-UI-58 | src/display (스프라이트: 본 보드는 내부 RAM ~~8비트 색~~ 4비트 16색 38.4KB `draw_util.h` (0.5.0 d6af73c), 옛 S3도 같음 ~~PSRAM~~) | H | VER-UI-33 (H) | 구현 · 실물 미확인 ⚠[^ui-33] |
| REQ-UI-34 | DES-UI-05 | DEC-UI-15, DEC-UI-34 | src/display/draw_util.h, src/display/fonts/ (생성: firmware/tools/font_subset.py), lib/ui/font_text, docs/ui/simulator.html | test_font (소스 문자열 글자 ⊂ 글꼴, '?' 치환) | VER-UI-34 (R·T) | 구현 · 실물 미확인 |
| REQ-UI-35 | DES-UI-02 | DEC-UI-26 | lib/ui/menu, src/app/input_ctl (4점 보정) | test_menu | VER-UI-35 (H) | 구현 · 실물 미확인 |
| REQ-UI-36 | DES-UI-05 | DEC-UI-27 | src/main.cpp (`loop`), src/app/screen_ctl (`screenUpdate`) | H | VER-UI-36 (H) | 구현 · 실물 미확인[^ui-36] |
| REQ-UI-37 | DES-UI-07 | DEC-UI-24 | lib/ui/menu (기기 정보 `kFactoryReset` 2초), src/storage (`factoryReset`), src/app/action_ctl, src/display/screen_info.cpp | test_menu (test_factory_reset_needs_hold_on_info) | VER-UI-37 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-38 | DES-UI-06 | DEC-UI-25 | lib/ui/ui_logic (`inSleepWindow`, `ScreenPolicy::update(sleeping)`, `formatHhmm`), lib/ui/settings_model.h (`sleepScheduleOf`), lib/ui/menu (−/+ 표 `kSleepSteppers`: 시각은 돌아감·빠르게 1시간, 취침 모드 화면), lib/settings, lib/api, src/app/screen_ctl | test_ui (test_sleep_window_*, test_always_on_ignored_while_sleeping, test_sleep_schedule_from_settings, test_format_hhmm), test_menu (test_sleep_page_toggle_times_and_back), test_settings, test_api | VER-UI-38 (T) | 구현 · 실물 미확인 |
| REQ-UI-39 | DES-UI-06 | DEC-UI-25 | lib/ui/ui_logic (`effectiveBrightnessPct`), lib/ui/menu, src/app/screen_ctl, src/display/screen_settings.cpp | test_menu (test_sleep_brightness_locked_when_backlight_fixed) | VER-UI-39 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-40 | DES-UI-01, DES-UI-05 | DEC-UI-31, DEC-DATA-06 | src/display/screen_graph.cpp (`drawGraph`) | H, 시뮬레이터 | VER-UI-40 (H) | 구현 · 실물 미확인 |
| REQ-UI-41 | DES-UI-01, DES-UI-02, DES-NET-03 | DEC-UI-32 | lib/ui/settings_model.h (`Settings::main_layout`·`main_rows`, `rowItemValid`), lib/ui/menu (`mainItemAt`, `Page::MainLayout`), lib/ui/touch_layout.h (`selectRowRect`, `layoutRowPrev/Next`), lib/settings (태그 20·21, sanitize), lib/api (`main_layout`·`main_rows`), src/display/screen_main.cpp (`drawSelectRow`), src/display/screen_settings.cpp (`drawMainLayout`) | test_menu (test_main_layout_defaults_and_geometry, test_main_layout_page_navigation_and_cycling, test_select_rows_open_graph_of_chosen_item), test_settings (test_main_layout_sanitize, roundtrip), test_api (test_settings_main_layout), 시뮬레이터 | VER-UI-41 (T, H) | 구현 · 시험 통과 · 실물 확인 (NodeMCU-32S)[^ui-41] |
| REQ-UI-42 | DES-UI-01, DES-UI-02 | DEC-UI-33 | lib/ui/touch_layout.h (`kWifiIconButton`·`kHubIconButton`·`kHubIconX`), lib/ui/menu (`backToMain`), src/display/screen_main.cpp (`drawStatusBar` 눌림), src/display/screen_net.cpp ([< 메인]) | test_menu (test_status_bar_icon_shortcuts), 시뮬레이터 | VER-UI-42 (T, H) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-UI-43 | DES-UI-01 | — | src/net (`Status::mac`), lib/ui/snapshot.h (`mac`), src/display/screen_net.cpp (`drawWifi`) | 시뮬레이터 wifi.png | VER-UI-43 (H) | 구현 · 실물 미확인 |
| REQ-UI-44 | — | DEC-UI-41 | — | — | — | 폐기 → REQ-UI-47 (2026-12-05) |
| REQ-UI-45 | — | DEC-UI-43 | — | — | — | 폐기 → REQ-UI-51 (2026-12-05) |
| REQ-UI-46 | DES-UI-03 | DEC-UI-40 | lib/touch (`SwipeUp`·`SwipeDown`), lib/ui/menu | test_touch `test_swipe_up_and_down`, test_menu `test_graph_swipe_cycles_items_both_ways` | VER-UI-46 (T·H) | 구현 · 실물 확인 (NodeMCU-32S) |
| REQ-UI-47 | DES-UI-01 | DEC-UI-41 | lib/ui/menu (`Page::FontSizes`), lib/ui/touch_layout.h (`kFontRowH`), src/display/screen_fonts.cpp (`drawFontSizes`) | test_menu `test_font_sizes_page_scrolls`, 시뮬레이터 font_sizes.png | VER-UI-47 (T·H) | 구현 · 실물 미확인 |
| REQ-UI-48 | DES-UI-01, DES-UI-05 | DEC-UI-02, DEC-UI-16, DEC-UI-28, DEC-UI-29, DEC-UI-41 | src/display/screen_main.cpp, src/display/draw_util.h | H | VER-UI-48 (H) | 구현 · 실물 미확인[^ui-48-dev] |
| REQ-UI-49 | — | DEC-UI-42 | — | — | — | 폐기 → REQ-UI-50 (2026-12-05) |
| REQ-UI-50 | DES-UI-01 | DEC-UI-41, DEC-UI-42 | src/display/draw_util (굵은 글꼴 함수 삭제, `pillText` 알약 반전, `fontSmall()`은 메뉴 밖만), src/display/screen_*.cpp, lib/ui/alert.cpp (`thresholdSource`), tools/font_subset.py (12·14·16만) | test_ui `test_threshold_source_fits_14px`, 시뮬레이터 docs/ui/*.png | VER-UI-50 (T·R·H) | 구현 · 실물 부분 확인 (NodeMCU-32S) |
| REQ-UI-51 | DES-UI-01, DES-UI-03 | DEC-UI-40, DEC-UI-43, DEC-UI-44, DEC-UI-45 | lib/ui/menu (`onGraphDrag`·관성 `tick`·`graphMaxOffset`·`graphDragBlocked`·`setGraphAvailable` 새 점 보정), lib/touch (Drag `first`·`DragEnd`), lib/ui/graph_scale (`graphTickPoints`·`graphAgoLabel` "-HH:MM"·`graphTickLabelEvery`), lib/history (`pushed`), src/display/screen_graph.cpp, src/app/screen_ctl (`[gfx] graph frame`) | test_menu `test_graph_drag_follows_finger`·`test_graph_drag_blocked_when_record_shorter_than_screen`·`test_graph_drag_axis_lock`·`test_graph_drag_keeps_points_when_new_point_arrives`·관성 시험 (b9941f2)·`test_graph_time_shift`·`test_graph_time_shift_partial_history`, test_touch `test_first_drag_flag_and_drag_end`, test_ui `test_graph_time_axis_labels` (HH:MM·반올림·0 = 지금·4분 글자, 2787fd8), 시뮬레이터 graph_past·graph_drag·graph_oldest.png | VER-UI-51 (T·H) | 구현 · 실물 부분 확인 (NodeMCU-32S)[^ui-51] |
| REQ-UI-52 | DES-UI-02 | DEC-UI-35, DEC-UI-32 | lib/ui/menu (`parentOf(Page)`: 뒤로 갈 화면, `MenuItem` 분류 순서, `parentOf(MainLayout)` = 메뉴, `menuGroupLabel`), lib/ui/touch_layout.h (`kMenuGroupFirst`·`menuHeadY`·`menuRow`), src/display/screens.cpp (`drawMenu` 머리줄·스크롤), lib/ui/menu (`Menu::scroll` 메뉴 스크롤) | test_menu (test_menu_rows_open_pages_and_back_returns, test_menu_groups_order_and_headers, test_menu_scrolls_and_keeps_position), 시뮬레이터 menu.png·menu_scrolled.png | VER-UI-52 (T·H) | 구현 · 실물 확인 (NodeMCU-32S)[^ui-52-rename] |
| REQ-UI-53 | DES-UI-02, DES-NET-03, DES-DATA-02 | DEC-UI-46 | lib/ui/menu (`Menu::tick` 메인 복귀, `setPairingActive`·`setWifiSetupActive` 예외), lib/ui/settings_model.h (`menu_timeout_s`, `kMenuTimeoutRange`), lib/ui/touch_layout.h·src/display/screen_settings.cpp ("복귀 (초)" −/+), lib/settings/config.cpp (태그 23), lib/api (`menu_timeout_s`), src/app/input_ctl (`pollTouch` → 메뉴 `tick`), src/app/screen_ctl (`screenUpdate` → `setPairingActive`) | test_menu (복귀·예외·스텝퍼, b9941f2), test_settings (태그 23 왕복·0.2.x 골든 바이트 → 30·범위 밖), test_api (menu_timeout_s 400), 시뮬레이터 display.png | VER-UI-53 (T·H) | 구현 · 실물 부분 확인 (NodeMCU-32S)[^ui-53] |
| REQ-UI-54 | DES-UI-01, DES-UI-02 | DEC-UI-46, DEC-UI-32 | lib/ui/settings_model.h (`mainPageCount`·`mainRowItem`), lib/ui/menu (메인 쪽 넘기기, 복귀·화면 꺼짐 뒤 1쪽), src/display/screen_main.cpp (쪽 점) | test_menu (쪽 계산·쪽 넘기기, b9941f2), 시뮬레이터 main_select.png (쪽 점)·main_select_page2.png | VER-UI-54 (T·H) | 구현 · 실물 확인 (NodeMCU-32S) |
| REQ-UI-55 | DES-NET-06, DES-UI-01 | DEC-UI-48 | src/display/ota_box.cpp (`drawOtaBox`, e23a92f·0f67f6a), lib/ui/ui_logic.h (`otaDecile`), src/net/net_ota.cpp (`setOtaListener`, 인증 실패는 안 알림, c64e12b·12a693a), src/main.cpp (`onOtaEvent`)·src/app/screen_ctl (`screenOta`, 화면 깨우기·실패 뒤 1.5초 복귀, 62197ab·ef134f2) | test_ui `test_ota_decile`, 시뮬레이터 ota_box.png·ota_box_fail.png | VER-UI-55 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S)[^ui-55] |
| REQ-UI-56 | DES-NET-07, DES-NET-08, DES-UI-01 | DEC-UI-49, DEC-UI-50 | lib/ui/ui_logic (`LinkIcon`·`wifiIconState`·`hubIconState`), lib/ui/menu (Wi-Fi·허브 연결 (~~API 토큰~~) [켬/끔]), src/display/screen_main.cpp (`drawStatusBar` 빗금)·screen_net.cpp (f73f3a6, 줄 나눔·문구 `wifiStatusText`·`wifiStatusShort`·`hubStatusText` 5d3938e) | test_ui (`test_link_icon_states`, 상태 문구 11개 5d3938e), test_menu (`test_wifi_hub_toggles`) | VER-UI-56 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, 0.4.0-dev)[^ui-56] |
| REQ-UI-62 | DES-UI-02 | DEC-UI-51 | lib/ui/ui_logic (`LinkStatus`·`wifiLinkStatus`·`hubLinkStatus`·`linkStatusShort`·`wifiStatusText`·`hubStatusText`·`LinkWait`), lib/ui/menu ("허브 연결"), src/display/screens.cpp (`drawMenu` 오른쪽 상태)·screen_net.cpp (상태 줄·상자·토큰 이름), src/app/screen_ctl·api_backend (`hub_registered`) | test_ui (`test_link_status`, `test_link_wait`), test_menu, 시뮬레이터 menu·menu_links·menu_links_red·token* | VER-UI-62 (T·H) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-UI-63 | DES-UI-04 | DEC-UI-52 | lib/ui/alert (`indexLevelWord`), src/display/screen_main.cpp (타일·선택 줄)·screen_graph.cpp (축 단위 줄), lib/ui/font_charset.h (글꼴 서브셋) | test_ui (`test_index_level_word`), test_font, 시뮬레이터 main_index·main_select_index·graph_voc | VER-UI-63 (T·H) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-UI-64 | DES-UI-02 | DEC-UI-53 | lib/ui/menu (`MenuItem` 재부팅·확인 화면), src/display/screens.cpp, src/app/action_ctl (`reboot()`) | test_menu (`test_reboot_needs_hold`, 메뉴 순서·분류·스크롤), 시뮬레이터 reboot.png·menu_scrolled.png | VER-UI-64 (T·H) | 구현 · 시험 통과 · 실물 확인 (NodeMCU-32S)[^ui-64] |
| REQ-UI-65 | DES-SEN-05, DES-UI-01 | DEC-UI-52 | lib/sensirion_data (`vocStateMean`), lib/bridge (`applyVocMean`), lib/ui/snapshot.h (`voc_raw_mean`·`voc_raw_now`), src/display (센서 값 화면) | test_sensirion_data (`test_voc_state_mean`), test_bridge (`test_apply_voc_mean`), 시뮬레이터 sensors.png | VER-UI-65 (T·H) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-UI-66 | DES-UI-05 | DEC-UI-54 | lib/ui/heartbeat.h (`beatJudge`·`faultText`), src/display/beat_dots, src/display/screen_main.cpp·센서 값·I2C 스캔 화면, src/app/screen_ctl (`beatView`), lib/sensors/driver_base.h (`errorCause`) | test_ui (`test_beat_state`, `test_beat_down_and_wait`, `test_fault_text`, `test_beat_held_fan_clean`, `test_item_sensor`), test_sensors (`test_hub_fault_kinds`, SHT45 CRC·NACK, SEN68 상태 비트), 시뮬레이터 main_beat·main_select_beat·sensors_beat·main_fault·sensors_fault·sensors_fault2·i2c_fault·i2c_warmup·main_scd41_missing·i2c_scd41_missing, render (c41a114, PC에서 실제 화면 코드로 갱신 신호 색·모양 5개) | VER-UI-66 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, 붉은 ! 못 봄, 2026-12-25)[^ui-66] |
| REQ-UI-67 | DES-UI-02 | DEC-UI-55 | lib/ui/sensor_functions, lib/ui/menu, src/display/screen_functions.cpp | test_menu (이동·막힘·2초 누름·설정·복귀 시간), 시뮬레이터 fn_*.png | VER-UI-67 (T·H) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-UI-69 | DES-DATA-03, DES-UI-01 | DEC-DATA-08 | lib/ui (`Page::EventLog`·`EventLogView`, 상태별 버튼, 필터·정렬, 끌기·쪽 넘김), src/display, src/app (`EvlogCtl` 쪽 캐시 96줄) (0d11b23·14c05af·560f274·6b5ae58·26024b9·916b0ce·3cd096a) | test_menu, test_render | VER-UI-69 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, aqmon-2d70 0.4.1-0638: 시작·메뉴 상태, 중지·재시작·종료, 기록 보기 종류·순서·스와이프, 2026-12-26)[^evlog-hw] |
| REQ-UI-70 | DES-NET-05, DES-UI-01 | DEC-NET-10 | lib/ui (`Page::Clock`, `stepClock`), lib/net_logic (`ClockKeeper`, 출처 None/Manual/Hub), src/net (`setClockManual`) (29f1e9e·6b5ae58·916b0ce·3cd096a, 메뉴 줄 "YY.MM.DD/HH:MM:SS" ba9629c) | test_menu, test_net, test_render | VER-UI-70 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, aqmon-2d70 0.4.1-0638: 시각 설정 열기, 2026-12-26)[^evlog-hw] |
| REQ-UI-71 | DES-UI-02, DES-UI-01 | DEC-UI-57, DEC-UI-35 | lib/ui/menu (일반·개발자 줄 목록, 제목 탭), lib/ui/touch_layout.h (`kMenuTitle`), src/display/screens.cpp (`drawMenu`) (ae9a368) | test_menu, test_render | VER-UI-71 (T·H) | 구현 · 시험 통과 · 실물 미확인 (0.4.1-5a7d OTA, 확인 전) |
| REQ-UI-72 | DES-SEN-07, DES-UI-01 | DEC-SEN-13 | lib/ui/i2c_text.h, lib/sensors/sensor_hub (`I2cDeviceInfo` model·serial), src/display/screen_sensors.cpp (ea10cca·8a3040f) | test_ui (`test_i2c_status_text`), test_sensors, test_render (`test_i2c_rows_fit`) | VER-UI-72 (T·H) | 구현 · 시험 통과 · 실물 미확인 (0.4.1-5a7d OTA, 확인 전) |
| REQ-UI-73 | DES-UI-05 | DEC-HW-03 | lib/ui/panel_id.h (회전 값), lib/settings (`screen_flip`), lib/ui/menu, src/display/screen_settings.cpp (54c9839, 0.5.0) | test_render (두 방향·터치 변환), test_settings, test_menu, test_api | VER-UI-73 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S aqmon-f9d0 ILI9341, OTA 뒤 사용자 2026-12-29 "잘 되 굳굳". 손 케이스 aqmon-2d70 ST7789는 리팩토링 판 0.5.1-0e45에서 화면·터치 전체가 "똑같아요" (2027-01-01, 항목별 답은 아님)) |
| REQ-UI-68 | DES-UI-06 | DEC-UI-56 | lib/ui (`BacklightRamp`), src/app/screen_ctl (`screenUpdate`·`screenWakeForBlocking`, 옛 `updateScreen`·`wakeAndShowBlocking`) | test_ui (`test_backlight_ramp`) | VER-UI-68 (T·H) | 구현 · 시험 통과 · 실물 확인 (NodeMCU-32S)[^ui-68] |
| REQ-UI-57 | — | DEC-UI-09, DEC-UI-38 | — | — | VER-UI-57 (—) | 확인 대기 (후보, 2026-12-14) |
| REQ-UI-58 | — | — | — | — | VER-UI-58 (—) | 확인 대기 (후보, 2026-12-14) |
| REQ-UI-59 | — | — | — | — | VER-UI-59 (—) | 확인 대기 (후보, 2026-12-14) |
| REQ-UI-60 | — | — | — | — | VER-UI-60 (—) | 확인 대기 (후보, 2026-12-14) |
| REQ-UI-61 | — | DEC-UI-09, DEC-UI-38 | — | — | VER-UI-61 (—) | 확인 대기 (후보, 2026-12-14) |
| REQ-UI-90 | — | — | — | — | — | 폐기 → REQ-UI-03 |
| REQ-UI-91 | — | — | — | — | — | 폐기 → REQ-UI-01 (2026-12-03) |
| REQ-UI-92 | — | — | — | — | — | 폐기 → REQ-UI-03 (2026-12-03) |
| REQ-UI-93 | — | — | — | — | — | 폐기 → REQ-UI-16 (2026-12-03) |
| REQ-UI-94 | — | — | — | — | — | 폐기 → REQ-UI-22 → REQ-UI-52 (2026-12-05·06) |
| REQ-UI-95 | — | — | — | — | — | 폐기 → REQ-UI-11 (2026-12-05) |
| REQ-UI-96 | — | — | — | — | — | 폐기 → REQ-UI-11 (2026-12-05, 목록 → 표) |
| REQ-UI-97 | — | — | — | — | — | 폐기 → REQ-UI-32 (2026-12-05) |

## 6. 네트워크·API (NET)

유효 25: 확인 2 · 부분 8 · 미확인 15.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-NET-01 | DES-NET-01 | DEC-NET-01 | lib/net_logic (`buildPortalPage`: 목록이 넘치면 줄이고 꼬리 보장), src/net (포털 버퍼 6 KB는 설정 모드 동안만 malloc) | test_net (test_portal_page_many_long_ssids_keeps_tail) | VER-NET-01 (H) | 구현 · 실물 미확인[^net-01] |
| REQ-NET-02 | DES-NET-01 | DEC-SEC-01 | lib/net_logic, src/net/net_wifi.cpp | test_net | VER-NET-02 (T·H) | 구현 · 실물 미확인 |
| REQ-NET-03 | DES-NET-01 | DEC-SEC-01 | lib/net_logic, lib/ui/menu, src/display/screen_net.cpp | test_net, test_menu | VER-NET-03 (H) | 구현 · 실물 미확인 |
| REQ-NET-04 | DES-NET-01 | — | lib/net_logic | test_net | VER-NET-04 (T) | 구현 · 실물 미확인 |
| REQ-NET-05 | DES-NET-01 | DEC-NET-06 | lib/net_logic | test_net | VER-NET-05 (H·T) | 구현 · 실물 부분 확인 (NodeMCU-32S aqmon-f9d0, 기기 메뉴로 Wi-Fi 끔·켬 2026-12-31: 허브 방식 약 12초 끊김 → 25초 안 허브 재연결, 직결 72초 → 약 60초에 서버, 재부팅 없음. 공유기 자체를 껐다 켠 재연결은 미확인, [측정](../measurements/2026-12-30-st-direct-overnight.md)) |
| REQ-NET-06 | DES-NET-02 | DEC-NET-04 | lib/net_logic, src/net | test_net | VER-NET-06 (T·H) | 구현 · 실물 미확인 |
| REQ-NET-07 | DES-NET-02 | — | src/net/net_ota.cpp (mDNS) | H (장비 2대) | VER-NET-07 (H) | 구현 · 실물 미확인 |
| REQ-NET-08 | DES-NET-03 | — | lib/api, src/net (응답 `send_P`) | test_api | VER-NET-08 (T) | 구현 · 실물 미확인 |
| REQ-NET-09 | DES-NET-03 | — | lib/api, lib/bridge/info_bridge.h (`fillInfoFromHub`), src/app/api_backend (`ApiBackend::info`) | test_api (test_info_fan_clean_and_link_stats, test_info_worst_case_fits_buffer), test_bridge (test_info_filled_from_hub) | VER-NET-09 (T) | 구현 · 실물 미확인 |
| REQ-NET-10 | DES-NET-03 | — | lib/api (`buildSettings`·`applySettings`: 표 순서 = 키 순서, 특수 키 손으로), lib/settings (설정 필드 표 `cfg::kFields`·`findField`) | test_api (test_settings_sleep_tz_fan_clean, test_settings_main_layout, test_settings_temp_source_mode, test_settings_get_post_roundtrip, test_settings_worst_case_fits_buffer), test_settings | VER-NET-10 (T) | 구현 · 실물 미확인 |
| REQ-NET-11 | DES-NET-03, DES-SEN-02 | — | lib/api | test_api | VER-NET-11 (T) | 구현 · 실물 미확인 |
| REQ-NET-12 | DES-NET-03 | — | lib/api, src/storage | test_api | VER-NET-12 (T) | 구현 · 실물 미확인 |
| REQ-NET-13 | DES-NET-04 | — | src/net (`sendPush`: 연결 300 ms·응답 800 ms, LAN 기준), src/main.cpp | H | VER-NET-13 (T·H) | 구현 · 실물 미확인[^net-13] |
| REQ-NET-14 | DES-NET-06 | DEC-HW-14 (영향), DEC-NET-07 | src/net/net_ota.cpp (`startOta`, ArduinoOTA), firmware/partitions_aq_4mb.csv, include/board.h (`AQ_HAS_OTA=1`), platformio.ini `env:esp32_ota` (`--host_port=3233`, c404db7) | H | VER-NET-14 (H) | 구현 · 실물 확인 (NodeMCU-32S)[^net-14] |
| REQ-NET-15 | DES-NET-07 | DEC-NET-05 | lib/ui/ui_logic (`HubLink`: max(간격×2, 120초)), src/main.cpp | test_ui (test_hub_link_adaptive_window, test_hub_link_millis_wrap) | VER-NET-15 (T) | 구현 · 실물 확인 (NodeMCU-32S)[^net-15] |
| REQ-NET-16 | DES-NET-05, DES-NET-14 | DEC-NET-02, DEC-NET-10, DEC-NET-11, DEC-NET-17 | lib/net_logic, lib/api, src/net/net_clock.cpp. 직결일 때만 NTP·서버 시각: lib/st_ntp, src/app/st_ntp_ctl, lib/st_port (0.5.0, REQ 보충 2026-12-31) | test_net, test_api, Edge test_driver_subscribe, test_st_ntp, test_st_port | VER-NET-16 (H·T) | 구현 · 실물 미확인 |
| REQ-NET-17 | DES-NET-03, DES-NET-04 | DEC-NET-08, DEC-SYS-03 | lib/net_logic (`BoundedSend`·`SendStats`·`LogThrottle`·`buildPushHead`·`parseHttpStatus`, 5be8eab), src/net/net_web.cpp (`writeBounded`, API 응답 0.8초·푸시 1초), lib/api (`/api/info` `net`), Edge edge-driver/src/aq/httpwire.lua (`read_request`, push 요청을 Content-Length만큼만 읽음, ecb1058) | test_net (`test_bounded_send_done_in_pieces`·`test_bounded_send_waits_then_gives_up_at_budget`·`test_bounded_send_error_and_millis_wrap`·`test_send_stats_and_log_throttle`·`test_push_head_and_status_line`), test_api, Edge tests/lua/test_httpwire.lua (`read_request` 9개)·run_tests.py "짧은 push 요청이 기다림 없이 바로 처리됨" | VER-NET-17 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S)[^net-17] |
| REQ-NET-18 | DES-NET-08, DES-NET-01, DES-DATA-02 | DEC-NET-09, DEC-UI-50 | lib/settings/config.cpp (태그 24), lib/net_logic (`WifiLogic::setEnabled`·`kCmdStaOff`·`kCmdRadioOff`), src/net/net_ota.cpp·net_wifi.cpp (`stopServices`), src/main.cpp, lib/ui/menu (fc8e69c·eb3ef4e·f73f3a6) | test_settings (`test_settings_wifi_hub_enabled`, `test_v3_golden_bytes_load_with_wifi_hub_enabled`), test_net (`test_wifi_disable_enable`·`test_wifi_disabled_at_boot`·`test_wifi_disabled_setup_mode`·`test_wifi_disable_during_setup_mode`) | VER-NET-18 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, 0.4.0-dev)[^ui-56] |
| REQ-NET-19 | DES-NET-08, DES-NET-03, DES-NET-04, DES-SEC-05 | DEC-NET-09 | lib/settings/config.cpp (태그 25), lib/net_logic (`hubRequestBlocked`), lib/api/api.cpp (503 `hub_disabled`, 토큰 검사 전), src/net/net_web.cpp (push 막기·페어링 창 닫기) (fc8e69c·eb3ef4e) | test_net (`test_hub_request_blocked`), test_api (`test_hub_disabled_blocks_hub_requests`), test_settings | VER-NET-19 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, 0.4.0-dev)[^ui-56] |
| REQ-NET-20 | DES-NET-05, DES-NET-03, DES-DATA-03 | DEC-NET-11 | lib/net_logic (`ClockKeeper::fromSaved`·`resume`, `ClockSaver`, `savedEpochUsable`, `buildDateEpoch`, `ClockSource::Estimated`), lib/api (`time_estimated`), lib/evlog (`clock` arg 2), src/net (NVS `aqclock/last`, RTC 메모리 출처), src/display (흐린 색·"~"), lib/history (`epochConfirmed`) (adc216c) | test_net, test_api, test_ui, test_history, test_render (`time_est_*`) | VER-NET-20 (T·H) | 구현 · 시험 통과 · 실물 미확인 (adc216c, 기기 업로드 전) |
| REQ-NET-21 | DES-NET-09, DES-NET-03 | DEC-NET-12 | firmware/web/view.html (원본), tools/web_gen.py·pio_web_gen.py, lib/web_view (생성), lib/net_logic (`pageFor`, `buildViewHead`, 빈 연결 판정), lib/api (`viewer`), src/net/net_web.cpp (`sendView`)·net.cpp (`Server::dropIdle`) (181a360·9fae335·791c546, 합침 3638cfa) | test_web, test_net, test_api, 그림 docs/ui/web_*.png (가짜 서버 tools/web_fake.py) | VER-NET-21 (T·H) | 구현 · 시험 통과 · 실물 미확인 (기기 업로드 전) |
| REQ-NET-22 | DES-NET-10, DES-NET-03 | DEC-NET-13 | lib/ota_guard (`Gate`, `wifiEvidence`, `memoryOk`, `Record`·`onBoot`·`onConfirm`), src/app/ota_guard_ctl (`verifyRollbackLater`, esp_timer, NVS `aqota`), lib/api (`ota`), lib/evlog (`Kind::Ota`), src/display/screen_info·screens (안내 상자) (f145248, 합침 b829bbd) | test_ota_guard, test_api, test_evlog, test_render | VER-NET-22 (T·H): OTA 뒤 60초 확정·3분 복귀·`reverted` 기록 — 확인 (2026-12-28 aqmon-f9d0). 화면 안내 상자·한 번만·공유기 없는 곳에서 확정·ST7789 — 미확인 | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S aqmon-f9d0 0.4.1-f145, [측정](../measurements/2026-12-28-ota-guard-device.md), ~~실물 미확인~~) |
| REQ-NET-23 | DES-NET-11, DES-NET-05, DES-NET-03, DES-NET-14 | DEC-NET-14, DEC-NET-17 | lib/clock_drift (`Learner`, `Learned`, `SegmentView`), src/app/clock_drift_ctl (NVS `aqdrift`, adjtime), src/app/api_backend (`onHubTime`), lib/api (`clock`, 빨리 배우기 `hub_registered`) (ca8977e·ac9b665, 합침 621daa8). 직결이면 NTP 표본도: lib/st_ntp (`driftRef`), src/app/st_ntp_ctl (b813b56) | test_clock_drift, test_api, test_st_ntp | VER-NET-23 (T·H): 배운 값 ↔ NTP 실측 — 확인 (2026-12-29 aqmon-f9d0). 오프라인 여러 날·전원을 껐다 켠 뒤 — 미확인 | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S aqmon-f9d0 0.4.1-ac9b, [측정](../measurements/2026-12-29-clock-drift.md); 손 케이스 aqmon-2d70 직결 NTP로 −12.7 ppm 2026-12-30, [측정](../measurements/2026-12-30-st-direct-overnight.md)) |
| REQ-NET-24 | DES-NET-12, DES-NET-13, DES-NET-14 | DEC-NET-15, DEC-SYS-06 | lib/st_cloud (`Cred`·`Publisher`·`TextPublisher`), lib/st_port, src/st/st_direct, src/app/st_port_glue, extlib/stdk24_nobt·tls_dynbuf, tools/st_register.py, env `esp32`·`esp32_ota` (2027-01-01부터, ~~`esp32_st24_nobt_ota`·`esp32_st24_nobt_st7789_ota`~~) (합침 4a5a745, 0.5.0 9143334) | test_st_cloud, test_st_port, tools/test_st_register.py, tls_dynbuf PC 시험 | VER-NET-24 (T·H): 밤샘 18.3시간 끊김 없음·Wi-Fi 72초 끊김 뒤 재연결 — 확인 (실험판 0.4.2-b813, 두 기기). 공유기 자체를 껐다 켠 재연결·여러 날 — 미확인 | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S aqmon-2d70·aqmon-f9d0, [측정](../measurements/2026-12-30-st-direct-overnight.md)); 리팩토링 판 0.5.1-533a 빵판 직결 8시간 끊김 0, Wi-Fi 조용 뒤 8초에 재연결 (2027-01-01). 스마트싱스 서버 도착·공유기 재시작은 미확인 |
| REQ-NET-25 | DES-NET-13 | DEC-NET-16 | lib/st_mode (`Selector`), src/app/st_mode_ctl·st_mode_glue, lib/settings (`ui.st_mode`·`ui.st_direct_enabled`), lib/ui/st_view.h, src/display/screen_st.cpp (0.5.0) | test_st_mode, test_settings, test_menu, test_render | VER-NET-25 (T·H): 자동에서 허브 유지 — 확인 (두 기기 17분 50초, 직결 시작 0, 2026-12-30). 허브가 없어졌을 때 직결로 넘어갔다 돌아오기 — 미확인 | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S aqmon-2d70·aqmon-f9d0, [측정](../measurements/2026-12-30-st-direct-overnight.md)) |

## 7. 보안 (SEC)

유효 12: 확인 2 · 부분 2 · 미확인 7 · 검증 1.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-SEC-01 | DES-SEC-01, DES-NET-03, DES-NET-09 | DEC-NET-12 | lib/api (본문 2048 B 넘으면 413, JSON 중첩 4단계) | test_api (test_body_too_large_413, test_deep_nesting_400) | VER-SEC-01 (T) | 구현 · 실물 부분 확인 (NodeMCU-32S)[^sec-01] |
| REQ-SEC-02 | DES-SEC-01 | — | src/app/settings_ctl (`ensureToken`·`regenerateToken`: 토큰 생성 한 곳 `newToken`), src/net, lib/ui/menu | test_menu | VER-SEC-02 (T·H) | 구현 · 실물 미확인 |
| REQ-SEC-03 | DES-SEC-01 | DEC-SEC-03 | lib/ui/menu, src/app/action_ctl, src/app/net_host (`setWifiCredentials`·`ensureToken`), src/app/settings_ctl | test_menu | VER-SEC-03 (T) | 구현 · 실물 미확인[^sec-03] |
| REQ-SEC-04 | DES-NET-06 | DEC-SEC-04, DEC-NET-07 | src/net/net_ota.cpp (`startOta` setPassword = 토큰, `tokenChanged`에서 다시 엶) | H | VER-SEC-04 (H) | 구현 · 실물 확인 (NodeMCU-32S)[^sec-04] |
| REQ-SEC-05 | DES-SEC-02 | DEC-SEC-02 | lib/secure_store, src/storage | test_secure_store | VER-SEC-05 (T·H) | 구현 · 실물 미확인 |
| REQ-SEC-06 | DES-SEC-02 | — | lib/secure_store | test_secure_store | VER-SEC-06 (T) | 구현 · 실물 미확인 |
| REQ-SEC-07 | DES-SEC-02 | — | lib/secure_store (키 공급원 주입) | R | VER-SEC-07 (R) | 구현 · 실물 미확인 |
| REQ-SEC-08 | DES-SEC-01 | — | lib/api | test_api | VER-SEC-08 (T) | 구현 · 실물 미확인 |
| REQ-SEC-09 | DES-SEC-03 | DEC-SEC-05 | lib/api (`AuthLimiter`), src/net (`now_ms`) | test_api (test_token_failures_lock_for_a_minute, test_token_failures_spread_out_do_not_lock) | VER-SEC-09 (T) | 구현 · 실물 미확인 |
| REQ-SEC-10 | DES-SEC-04 | — | README.md, docs/edge/install.md (보안 주의) | R | VER-SEC-10 (R) | 검증 (문서) |
| REQ-SEC-11 | DES-NET-03, DES-SEC-05 | DEC-SEC-06 | lib/api (`Route::Pair`, `Service::pair`), lib/net_logic (`PairWindow`), src/net/net.cpp (`openPairing`·`closePairing`) | test_api (test_pair_only_while_window_open_and_once, test_pair_without_token_or_when_locked), Edge 통합 (`/api/pair`) | VER-SEC-11 (T, H) | 구현 · 시험 통과 · 실물 확인 (NodeMCU-32S)[^sec-11] |
| REQ-SEC-12 | DES-SEC-05, DES-UI-02 | DEC-SEC-06 | lib/net_logic (`PairWindow`, `formatMinSec`), lib/ui/menu (`OpenPairing`), lib/ui/touch_layout.h (`kTokenPair`·`kTokenRegen`), src/app/screen_ctl (화면 떠나면 닫음)·action_ctl (재생성 때 닫음), src/display/screen_net.cpp (`drawToken`) | test_net (test_pair_window_two_minutes_single_use), test_menu (test_token_pairing_needs_long_press), 시뮬레이터 token_pairing·token_paired | VER-SEC-12 (T, H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S)[^sec-12] |

## 8. SmartThings Edge 드라이버 (ST)

유효 20: 확인 9 · 부분 2 · 미확인 9. 폐기 2.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-ST-01 | DES-ST-02 | — | edge-driver/src/aq/discovery.lua | Edge test_driver_discovery | VER-ST-01 (T·H) | 구현 · 실물 확인 (NodeMCU-32S·Hub v3)[^st-01] |
| REQ-ST-03 | DES-ST-02 | — | edge-driver/src/aq/discovery.lua, convert.lua | Edge test_driver_discovery (장비 2대), test_convert | VER-ST-03 (T) | 구현 · 실물 미확인 |
| REQ-ST-04 | DES-ST-03 | — | edge-driver/src/aq/poll.lua (`poll.start`·`poll.run`), client.lua | Edge test_driver_poll | VER-ST-04 (T) | 구현 · 실물 확인 (NodeMCU-32S·Hub v3)[^st-04] |
| REQ-ST-05 | DES-ST-05 | DEC-ST-02 | edge-driver/src/aq/convert.lua, profiles | Edge test_convert | VER-ST-05 (T·H) | 구현 · 실물 부분 확인 (NodeMCU-32S·Hub v3)[^st-05] |
| REQ-ST-06 | DES-ST-05 | DEC-ST-03 | edge-driver/capabilities, custom.lua | Edge test_convert | VER-ST-06 (T·H) | 구현 · 실물 미확인 |
| REQ-ST-07 | DES-ST-05 | — | edge-driver/src/aq/convert.lua | Edge test_convert | VER-ST-07 (T·H) | 구현 · 실물 확인 (NodeMCU-32S·Hub v3)[^st-07] |
| REQ-ST-08 | DES-ST-03 | — | edge-driver/src/aq/convert.lua | Edge test_convert | VER-ST-08 (T) | 구현 · 실물 미확인 |
| REQ-ST-09 | DES-ST-04 | — | edge-driver/src/aq/push_server.lua, httpwire.lua (`read_request`, ecb1058) | Edge test_driver_subscribe (push), src/aq/poll.lua (`on_push`) | VER-ST-09 (T·H) | 구현 · 실물 미확인[^st-09] |
| REQ-ST-10 | DES-ST-04 | — | edge-driver/src/aq/subscription.lua, src/init.lua (`infoChanged`) | Edge test_driver_subscribe·test_driver_poll | VER-ST-10 (T) | 구현 · 실물 미확인 |
| REQ-ST-11 | DES-ST-03 | — | edge-driver/src/aq/poll.lua | Edge test_driver_poll | VER-ST-11 (T) | 구현 · 실물 미확인 |
| REQ-ST-12 | DES-ST-03 | — | edge-driver/src/init.lua (`refresh`) → aq/poll.lua | Edge test_driver_poll | VER-ST-12 (T) | 구현 · 실물 미확인 |
| REQ-ST-13 | DES-ST-04 | — | edge-driver/src/init.lua (`removed`), aq/subscription.lua (`unsubscribe`) | Edge test_driver_poll | VER-ST-13 (T) | 구현 · 실물 미확인 |
| REQ-ST-14 | DES-ST-04, DES-NET-05 | DEC-NET-02 | edge-driver/src/aq/convert.lua | Edge test_driver_subscribe ("1시간 지나면 … 새 허브 시각") | VER-ST-14 (T) | 구현 · 실물 확인 (NodeMCU-32S·Hub v3)[^st-14] |
| REQ-ST-15 | DES-ST-06 | DEC-SEC-06 | edge-driver/src/aq/pairing.lua (`pairing.try`, ~~`try_pair`~~) | Edge test_driver_pair (허브 연결: 15초 간격·403 조용히·200 저장, 404 1시간·로그 한 번, 429·preference 있으면 안 함) | VER-ST-15 (T, H 허브: 예전 펌웨어 404 확인) | 구현 · 시험 통과 · 실물 확인 (NodeMCU-32S·Hub v3)[^st-15] |
| REQ-ST-16 | DES-ST-06 | DEC-SEC-06 | edge-driver/src/aq/store.lua (`token`, `aq_paired_token`) | Edge test_driver_pair (저장·즉시 구독, 형식 틀린 토큰 거부, preference 우선) | VER-ST-16 (T) | 구현 · 시험 통과 · 실물 확인 (NodeMCU-32S·Hub v3)[^st-16] |
| REQ-ST-17 | DES-ST-06 | DEC-SEC-06 | edge-driver/src/aq/subscription.lua (`subscribe` 401)·pairing.lua, src/init.lua (`refresh`) | Edge test_driver_pair (받은 토큰 401 → 지우고 다시 페어링) | VER-ST-17 (T) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-ST-18 | DES-ST-06, DES-NET-03 | DEC-ST-05 | edge-driver/src/aq/poll.lua (`resubscribe_reason`), lib/api (`buildStatus` `hub_registered`·`time_synced`) | Edge test_driver_subscribe (hub_registered·time_synced false, uptime 감소), test_api (test_status_json) | VER-ST-18 (T, H) | 구현 · 시험 통과 · 실물 확인 (NodeMCU-32S·Hub v3)[^st-18] |
| REQ-ST-19 | DES-ST-02 | DEC-ST-06 | edge-driver/src/aq/discovery.lua (`handler`) | Edge test_driver_discovery (못 찾으면 아무 기기도 만들지 않음, 예전 수동 기기가 있어도 그대로) | VER-ST-19 (T·H) | 구현 · 시험 통과 · 실물 확인 (Hub v3)[^st-19] |
| REQ-ST-20 | DES-ST-05, DES-ST-03 | DEC-ST-07 | edge-driver/src/aq/refresh.lua, src/aq/emit.lua (`emit.all`, ~~`init.lua` `emit_all`~~) | Edge test_refresh (8개), test_driver_values (5분 갱신 2개) | VER-ST-20 (T·H) | 구현 · 시험 통과 · 실물 확인 (Hub v3)[^st-20] |
| REQ-ST-21 | DES-ST-05 | DEC-ST-08 | edge-driver/src/aq/presence.lua, src/aq/emit.lua (`update_presence`·`emit.all`), src/init.lua (`info_changed`), src/aq/refresh.lua (`mark_pending`), profiles (16개), tools/gen_profiles.py | Edge test_presence (9개), test_refresh (1개), test_driver_values (3개), 연동 (프로필 16개 최신) | VER-ST-21 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (Hub v3, aqmon-2d70 CO2 숨김, 2026-12-25)[^st-21] |
| REQ-ST-02 | DES-ST-02 | DEC-ST-06 | — | — | — | 폐기 (실물 부분 확인 NodeMCU-32S, 폐기 전) → REQ-ST-19 (2026-12-08)[^st-02] |
| REQ-ST-90 | — | DEC-ST-04 | — | — | — | 폐기 (앱 자동화) |

## 9. 데이터 (DATA)

유효 9: 부분 2 · 미확인 7. 폐기 4.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-DATA-01 | DES-DATA-01 | — | lib/history | test_history | VER-DATA-01 (T) | 구현 · 실물 미확인 |
| REQ-DATA-07 | DES-DATA-01 | DEC-UI-31 | lib/history (`k10m`) | test_history (`test_ten_second_points_for_10m_graph`) | VER-DATA-07 (T) | 구현 · 시험 통과 · 실물 미확인 |
| REQ-DATA-08 | — | DEC-UI-40, DEC-DATA-02 | — | — | — | 폐기 (실물 부분 확인 NodeMCU-32S, 폐기 전) → REQ-DATA-09 → REQ-DATA-10 → REQ-DATA-11 → REQ-DATA-12 (2026-12-06) |
| REQ-DATA-09 | — | — | — | — | — | 폐기 (실물 부분 확인 NodeMCU-32S, 폐기 전) → REQ-DATA-10 → REQ-DATA-11 → REQ-DATA-12 (2026-12-06) |
| REQ-DATA-10 | — | DEC-DATA-05 | — | — | — | 폐기 (실물 부분 확인 NodeMCU-32S, 폐기 전) → REQ-DATA-11 → REQ-DATA-12 (2026-12-06) |
| REQ-DATA-11 | — | DEC-DATA-06 | — | — | — | 폐기 (실물 부분 확인 NodeMCU-32S, 폐기 전) → REQ-DATA-12 (2026-12-06) |
| REQ-DATA-12 | DES-DATA-01 | DEC-DATA-07, DEC-DATA-06, DEC-DATA-05, DEC-SYS-03, DEC-DATA-02, DEC-UI-40 | lib/history (`PeriodInfo::capacity` 3단, Tier 360·360·144 (c4acc09), `setTierAllocator`·32비트 묶음 (35ce6b8), 30일 단 삭제 (5b50649), `minuteBatch`·1분 점 `pushTier`), src/storage (`/h1.bin`·`historyAppendMany`, 정리 때 보관분 남김 360줄, `/h30.bin` 부팅 때 지움), src/app/snapshot_ctl (`tierAllocIramFirst`, `sampleHistory`, `recorderBegin` 부팅 로그 IRAM·DRAM) | test_history `test_restore_old_three_day_file_keeps_last_24h`·`test_compact_old_three_day_file_to_24h` (c4acc09)·할당기·할당 실패 안전·32비트 묶음 (35ce6b8)·`test_restore_old_h1_file_then_hold_six_hours`·`test_minute_batch_of_ten_with_epochs`·`test_restore_minute_points_after_reboot`·`test_capacity_is_multiple_of_view`·`test_restore_old_short_file_then_grow`·`test_compact_real_records_still_decode` | VER-DATA-12 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S)[^data-12] |
| REQ-DATA-13 | DES-DATA-03, DES-NET-03 | DEC-DATA-08 | lib/evlog (`Logger`·`query`·`category`·`HeapWatch`), src/storage/evlog_store (LittleFS `/ev0.bin`·`/ev1.bin`, NVS `aqevlog`), src/app (`EvlogCtl`), lib/api (`GET /api/log`) (0d11b23·14c05af·560f274·6b5ae58·26024b9·916b0ce·3cd096a, 기록 시간 053dcca, `from=` 0638db0, 시작 때 센서 상태 ba9629c, 직결 `direct`·`DirectWatch` 92ebda2 + lib/ui/log_view 문구) | test_evlog, test_api, test_ui | VER-DATA-13 (T·H) | 구현 · 시험 통과 · 실물 부분 확인 (NodeMCU-32S, aqmon-2d70 0.4.1-0638: OTA 재시작 두 번을 넘어 같은 회차, `/api/log` 43건 두 쪽, 2026-12-26)[^evlog-hw]; 직결 `direct` "직결 연결" 한 줄 (켠 뒤 62초) aqmon-f9d0 0.5.1-92eb 2026-12-31, 직결 끊김·삭제·시작 실패는 미확인; 직결 끊김·복구 기록 첫 확인: aqmon-f9d0 0.5.1-533a, Wi-Fi 조용으로 일부러 끊어 17:08:02 끊김 → 17:08:10 연결 (2027-01-01, [측정](../measurements/2027-01-01-refactor-8h-report.md)). 앱에서 기기 삭제됨·시작 실패는 미확인 |
| REQ-DATA-02 | DES-DATA-01 | DEC-DATA-06 | lib/history | test_history | VER-DATA-02 (T) | 구현 · 실물 미확인 |
| REQ-DATA-03 | DES-DATA-01 | DEC-DATA-02, DEC-DATA-06 | lib/history (graph_history, history_compact), src/storage (`/h30.bin` 부팅 때 지움, 0.3.2) | test_history (기록 형식·파일 정리·양자화) | VER-DATA-03 (T·H) | 구현 · 실물 미확인 |
| REQ-DATA-04 | DES-DATA-01, DES-NET-05 | — | lib/history | test_history | VER-DATA-04 (T) | 구현 · 실물 미확인 |
| REQ-DATA-05 | DES-DATA-01, DES-DATA-02 | — | lib/settings, lib/history | A: 쓰기 횟수 | VER-DATA-05 (A) | 구현 · 실물 미확인 (분석 미작성) |
| REQ-DATA-06 | DES-DATA-02 | — | lib/settings (설정 필드 표 `cfg::kFields`: 태그·형식·범위 한 곳, serialize·deserialize·sanitize 공용), lib/ui/settings_model.h (`ui::Settings`·범위 상수), lib/util (`crc32`), src/storage | test_util (crc32), test_settings (깨진 CRC·TLV 길이 → 전부 기본값, test_serialize_matches_golden_bytes·test_golden_bytes_deserialize_to_every_field: 저장 형식 골든 바이트, test_v1_golden_bytes_load_with_auto_temp_source: 태그 22 없는 옛 설정) | VER-DATA-06 (T·H) | 구현 · 실물 미확인 |

## 10. PCB판 전용 (PCB)

유효 14: 설계 14. v2에는 적용 안 함. 설계는 [PCB 개념 설계](../pcb/concept.md)와 [회로도](../pcb/kicad/README.md). **시험 배선 완료 b600f21** (안 B3 안테나 둘레 비우기, DEC-PCB-20, 2층, DRC·ERC·미배선·회로도 불일치 0, 안테나 거리 확인 — HW PM 사본 재검사 2026-12-25, ~~08c77f3~~), **배치 e196625** (안 A2 SEN6x 보드 세움, QT1 J7 ALT_BO 실장, 배선 변화 없음, DEC-PCB-20·DEC-HW-27), **실크 326fd06** (J7·J8 이름·J10 경고, 배선 같음, HW PM DRC·ERC 0 재확인), **7b22746** (J10 ALT_BO 비움·LCSC 번호 확인, 구리 그대로, DRC·ERC 0), **33d2f15** (SCD41 모듈 핀 순서 사진 확인 GND (사각)·VDD·SCL·SDA = J11 소켓), **bd52aea** (concept 확인 목록 7번을 안 A2로), **c7f18cc** (SCD41 보유 모듈 핀헤더 J11·QT3 둘 다 실장, J9·J11·R28·R29, 트랙·비아 7b22746과 같음, DRC·ERC·미배선·불일치 0), **5892da7** (안테나 쪽 외곽 따냄 안 함 → 50.6 × 86 직사각형, 안테나 밑 앞·뒤 구리·선·비아·패드 금지, 트랙·비아 같음, DRC·ERC·미배선·불일치 0, ~~따냄 7.1 × 7.9~~), 거버·주문 전.

| REQ | DES | DEC | 코드 | 시험 | VER (방법) | 상태 |
|---|---|---|---|---|---|---|
| REQ-PCB-01 | — | DEC-PCB-10, DEC-PCB-06, DEC-PCB-08, DEC-PCB-12, DEC-PCB-14 | docs/pcb/solder.md | R (직접 납땜하는 선 0), H는 조립 때 | VER-PCB-01 (R·H) | 설계 (설계에서 충족, 실물 미확인; 시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-02 | — | DEC-PCB-01, DEC-PCB-07, DEC-PCB-09, DEC-PCB-14 | [docs/pcb/bom.md](../pcb/bom.md), [docs/cost.md](../cost.md) | — | VER-PCB-02 (R) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-03 | — | DEC-PCB-01, DEC-PCB-03, DEC-PCB-05 | — | — | VER-PCB-03 (R) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-04 | — | DEC-PCB-01 | — | — | VER-PCB-04 (R·H) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-05 | — | DEC-PCB-05, DEC-PCB-20, DEC-HW-27, DEC-PCB-06, DEC-PCB-08, DEC-PCB-09, DEC-PCB-14 | — | — | VER-PCB-05 (R·H) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-06 | — | DEC-PCB-10, DEC-PCB-11 | — | — | VER-PCB-06 (R·H) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-07 | — | DEC-PCB-03, DEC-PCB-11 | — | — | VER-PCB-07 (H) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-08 | — | DEC-PCB-03 | — | — | VER-PCB-08 (R) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-09 | — | DEC-PCB-06, DEC-PCB-08, DEC-PCB-20, DEC-HW-27 | — | — | VER-PCB-09 (R·H) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-10 | — | DEC-PCB-06, DEC-PCB-08, DEC-HW-09 | — | — | VER-PCB-10 (R·H) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-11 | — | DEC-PCB-11 | — | — | VER-PCB-11 (R) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-12 | — | DEC-PCB-12, DEC-PCB-11, DEC-PCB-13, DEC-PCB-19 | — | — | VER-PCB-12 (R·H) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-13 | — | DEC-PCB-16, DEC-PCB-18 | — | — | VER-PCB-13 (R·H) | 설계 (시험 배선 완료 b600f21, 주문 전) |
| REQ-PCB-14 | — | — | [docs/pcb/silk.md](../pcb/silk.md), docs/pcb/kicad/silk_data.py | — | VER-PCB-14 (R·H) | 설계 (표시 목록·회로도 반영; 시험 배선 완료 b600f21, 주문 전) |

## 각주

[^targets]: 2026-12-04부터 NodeMCU-32S가 본 보드 (DEC-HW-14, 그 전에는 임시 시험 보드 DEC-HW-12)라 S3에서 다시 확인할 필요는 없음. 옛 요약 제목: "요약 (2026-12-04, NodeMCU-32S·허브 실물 확인·첫 OTA 반영)", 그때 개수는 지금과 같음.
[^tests]: 펌웨어 native 391개 + render 5개 (0.4.1, releases.md), Edge 109개 (2026-12-25). ~~native 254개 (2026-12-04), Edge 74개 (2026-12-05)~~. 옛 값: 2026-12-03 기준 펌웨어 201개, Edge 62개.
[^ota]: 리팩토링 4단계에서 `env:esp32` 파티션을 `partitions_aq_4mb.csv`(app 1.75MB × 2 + LittleFS 384KB)로 바꾸고 `AQ_HAS_OTA=1` (DEC-NET-07). 첫 업로드만 USB-C + BOOT/EN 버튼으로 4개 이미지, 이후 `env:esp32_ota`. 옛 문구 "기기 확인 필요" → 2026-12-04 실물 확인 (REQ-NET-14·SEC-04 행).
[^sys-10]: 시간대는 API로만 변경
[^sen-02]: stop은 세정 때만
[^sen-13]: 주기 `fan_clean_days`: lib/settings 저장, `/api/settings`, src/main.cpp `setFanCleanDays`
[^sen-16]: ZE07은 프레임 수만: ok·crc
[^sen-03]: 2026-12-05 대체 순서 추가 (SHT45 없음·오류 → SEN68 → SCD41, 옛 문구 REQ-SEN-90). 기기 확인 항목: docs/measurements/2026-12-04-device-checklist.md. 2026-12-05 NodeMCU-32S: SHT45 배선 불안정으로 missing → API `temp_source` sen68 (20.1°C·59.7%), 배선 고친 뒤 sht45로 복귀 (23.5°C·54.8%). 메인 화면 "SEN68" 표시·SCD41 대체·고정 모드는 미확인
[^ui-23]: 2026-12-05 버그 고침: 전에는 SEN68 PM·VOC·NOx·HCHO와 SCD41 CO2만 보였음. SEN68 온도·습도·상태 레지스터, SCD41 온도·습도·변종 추가
[^pwr-04]: 분압기 없음 → --. 본 보드는 GPIO 34·35, `env:esp32` `AQ_HAS_VSENSE=0`, DEC-HW-14. PCB판은 분압 기본 실장 (5V + 레일 A, 2026-12-17, DEC-PCB-17), 펌웨어는 플래그만 켜면 됨 (DES-PWR-03)
[^hw-03]: 현재 기준 폴드 판 초안 5 (design.md DES-HW-01, 2026-12-09 포맥스 3T·엔드밀 Ø2.7, DEC-HW-20): NodeMCU-32S 가로, 안쪽 51 × 86 × 59.6, 바깥 57 × 100 × 62.6 (2026-12-12 화면 유리 앞벽 개구부 안 DEC-HW-22 전 63.2 · 66.2) (높이 = 몸통 92 + 스탠드 (옛 발) 8, 2026-12-12 스탠드 7 → 8 전 99). 2026-12-12 TFT 점퍼·판1+판2 위 컷아웃 (옛 따냄) (DEC-HW-23), 조립 경로 전 구간 검사 (DEC-HW-24), 생성기 반영은 case-fold. 하드웨어 미조립. 2026-12-09 끼움·공차 시험 조각 가공 주문, 2026-12-12 실측 → 가공 보정 규칙 (DEC-HW-21, DEC-HW-19 대체), 도면 v2 (`docs/draft/v2/`, ~~다음은 본 가공 요청~~ → 2026-12-14 v2 본 가공 주문 (d9d49f7). 지금 생성기 출력은 `docs/draft/v3/`). 2T 때 값: 2026-12-05 안 51 × 86 × 57.5 · 바깥 55 × 97 × 59.5 → 제작성 반영 58.6 · 60.6. 옛 값: 설계 초안 4, 실측 전, 바깥 약 54×90×48.1 + 다리 15. 예정: 보드 실측 뒤 가로 배치·안쪽 폭 = 보드 길이 + 1
[^hw-draft]: 옛 값: 폴드 판 초안 4 → 초안 5 (2026-12-05, DES-HW-01).
[^hw-05]: 흡·배기 구멍 면적은 실측 뒤 확인, 하드웨어 미조립
[^hw-07]: NodeMCU-32S 가로 배치, 안테나는 오른쪽 끝 비움 (DES-HW-01 초안 5). PCB판은 안테나 밑 기판을 남기고 구리만 비움 (5892da7, DEC-PCB-20) → 조립 뒤 v2와 RSSI 비교. 조립 뒤 안테나 둘레 확인 필요, 하드웨어 미조립. 옛 문구: 가로 배치 때 안테나 둘레 다시 확인
[^ui-01]: 2026-12-03, NodeMCU-32S, 사용자: 상태바 아이콘·시계·전압, 시계 → 메뉴
[^ui-03]: 2026-12-03, NodeMCU-32S, 사용자: 24pt 값이 이름과 겹침 → 기준선 정렬로 고침(20f6345), 고친 뒤 선택 모드 온습도 타일 "잘 보여". 전체 모드 10칸은 고친 뒤 따로 확인 안 함
[^sen-12]: 2026-12-03, NodeMCU-32S, `esp32_tfttest` I2C 스캔에서 SCD41 시리얼 586DD9073BA9·변종 SCD41 (0x1441) 읽음 (진품 검증 1·2단계, project-log). 본 펌웨어 I2C 화면·`/api/info` 표시는 미확인.
[^ui-33]: 본 보드 PSRAM 없음, DEC-HW-14
[^ui-36]: 코드 확인: `kRedrawMs = 1000`
[^ui-41]: 2026-12-03, NodeMCU-32S, 사용자: 선택 모드 "잘 보여"
[^net-01]: 2026-12-04 리팩토링 D5, 기기 확인 필요
[^net-13]: 2026-12-04 리팩토링 D1: 푸시 타임아웃 1.5 s → 300/800 ms, 기기 확인 필요
[^net-14]: 2026-12-04, NodeMCU-32S, OTA 두 번 성공(app 칸 번갈아), boot_count 18→19→20, 설정·허브 연결 유지. 첫 업로드는 USB로 4개 이미지, docs/firmware-upload.md. 2026-12-06: fw 0.3.1은 기기 메모리 부족으로 OTA 실패 (DEC-SYS-03), 0.3.2에서 OTA 성공 (PC 방화벽 TCP 3233 규칙 + `--host_port=3233`, c404db7)
[^net-15]: 2026-12-03, NodeMCU-32S, `/api/info` hub_online true
[^sec-01]: 2026-12-04 리팩토링 D6: 입력 크기·중첩 제한. 2026-12-05 NodeMCU-32S: `POST /api/settings` 토큰 없이 401 (토큰 없이 6번 401 뒤 429 잠김도 확인), 413 확인. 틀린 토큰 401·맞는 토큰 실행은 미확인 (토큰 안 씀)
[^data-08]: 옛 REQ-DATA-08 때 2026-12-05 NodeMCU-32S: f0b0182 부팅 뒤 `free_heap` 69,180 B (60KB 이상, 전 약 103KB). 1분 점 묶음 1.3KB가 더해짐 (기기 확인 전). 보관 범위·재부팅 뒤 1시간 그래프는 기기에서 본 것 아님
[^sec-03]: 코드 확인: 설정 모드 저장 `handleSave` → `Host::ensureToken()`은 토큰이 있으면 유지, `setWifiCredentials`는 Wi-Fi만 바꿔 바로 저장. 2026-12-04 C9: 포털이 설정을 직접 고치던 경로 없앰
[^sec-04]: 2026-12-04, NodeMCU-32S, 틀린 토큰으로 OTA 업로드 → 인증 오류, 기기 계속 동작. 빈 토큰·재생성 뒤 옛 토큰은 미확인
[^sec-11]: 2026-12-03, NodeMCU-32S, 사용자 페어링 성공
[^sec-12]: 2026-12-03, NodeMCU-32S, [허브 연결] 2초로 열림·토큰 전달 확인. 2분 만료·화면 떠남 닫힘은 미확인
[^st-01]: 2026-12-03, NodeMCU-32S·Hub v3, 앱 주변 기기 검색으로 `aqmon-f9d0` 생성
[^st-02]: 폐기 전 상태: 구현 · 실물 부분 확인. 2026-12-03, NodeMCU-32S, 기기 IP preference 입력으로 폴링 동작. IP 입력 필요 기기 생성 경로는 미확인. preference 폴링은 예전 수동 기기에 그대로 남음
[^st-19]: 2026-12-08, Hub v3, 측정기 꺼진 상태로 앱 주변 기기 검색 → 새 기기 0개, logcat `기기 추가 안 함` (VERIFY_LOG)
[^st-20]: 2026-12-25, Hub v3·aqmon-2d70, 드라이버 8a4651b. 그대로인 CO 0.5·NOx 1이 09:20:16, 09:25:15에 다시 기록됨 (PM 확인, VERIFY_LOG)
[^st-21]: 2026-12-25, Hub v3·aqmon-2d70 (SCD41 뺀 상태), 드라이버 0830b3d 09:25 설치 → 10:35 SmartThings CLI 조회: capability 목록에 carbonDioxideMeasurement 없음, 나머지는 남고 10:35:42까지 갱신 (PM 확인). 미확인: SCD41을 다시 연결했을 때 칸이 돌아오는지, 프로필이 바뀐 뒤 설정값·자동화 유지, 숨겨진 정확한 시각
[^sys-07]: SCD41이 빠진 부분 시험 두 번. ① 12-24~25 SEN68·ZE07, 23시간 52분 [2026-12-25-soak-24h.md](../measurements/2026-12-25-soak-24h.md) ② 12-25~26 SEN68·SHT45·ZE07, 0.4.1-3d5f, 20시간 14분 (SCD41을 끼려고 전원을 꺼 24시간 못 채움) [2026-12-26-power-soak-report.md](../measurements/2026-12-26-power-soak-report.md). 다시 켤 때 워치독 재시작 1회 (부팅 79, 원인 미확인). ~~네 센서 24시간 시험은 남음~~ (~~SHT45 더한 시험 12-25 09:40부터 진행 중~~) ③ 12-26 14:57~12-29 08:37 네 센서 (SCD41 포함) 손 케이스 조립 상태 aqmon-2d70 0.4.1-5a7d, **65.7시간** 연속, 센서 통신 오류·센서 재시작·SDA/SCL 이상 0, 워치독·저전압 재시작 없음, 최소 여유 메모리 68.3KB, Wi-Fi 끊김 3번 (핫스팟 거리 추정) [2026-12-29-handcase-log.md](../measurements/2026-12-29-handcase-log.md). 기준 (가동시간 끊김 없음·메모리 여유 감소 없음) 대조: 가동시간은 충족, 메모리는 추세 기록이 없어 판단 못 함 → 통과로 바꾸려면 `free_heap` 추세 (시작 ↔ 끝) 확인 또는 사용자 판단
[^ui-68]: 2026-12-25, `aqmon-2d70` fw 0.4.1-955b, 이번 화면 ST7789 (`env:esp32_st7789_ota`)만. 사용자 "번쩍임은 없어졌어." 이전 화면 ILI9341 (`env:esp32*`)은 미확인.
[^ui-64]: 2026-12-25 11:57, `aqmon-2d70` fw 0.4.1-955b, 사용자가 메뉴 재부팅 2회 "재부팅 내가 2회 수행했어. 디스플레이 확인하려구" 기록 `reset_reason` software. OTA 중 막음은 기기에서 안 해 봄 (native 시험만).
[^ui-66]: 2026-12-25, `aqmon-2d70` fw 0.4.1-3d5f (ST7789). 새 모양 (abe1bef: 없음 붉은 X, 오류 붉은 !, 예열·초기화 속 빈 파란 원, 새 값 초록 점, 대기 회색 점), 색이 뒤바뀌던 버그 (붉은 X가 초록, 초록 점이 청록) 3d5f682에서 고친 뒤 사용자 "화면 잘 되는 것을 확인했어" 붉은 !는 기기에서 아직 못 봄. ILI9341 미확인.
[^sen-18]: 2026-12-25, `aqmon-2d70` fw 0.4.1-955b, 사용자가 '지금 청소' 3회: 세 번 모두 약 12초 뒤 측정 재개, 그동안 SHT45 NACK 0·선 이상 0 (기기 기록 `docs/measurements/2026-12-25-soak-041-i2c.jsonl`). SEN68 재부팅·SHT45 가열 건조·SCD41 동작 (~~자가 진단~~·공장 초기화·간격·ASC)은 미확인 (SCD41 미연결). 2026-12-26 SCD41 연결 뒤 자가 진단 1회 (09:31) 완료, 실패 없음 (fw 0.4.1-3d5f, PM 분석).
[^evlog-hw]: 2026-12-26, `aqmon-2d70` 0.4.1-0638 OTA. 사용자 "순서 1,2,3,4 잘 됨." (1 시작·메뉴 상태, 2 중지·재시작·종료, 3 기록 보기 종류·순서·스와이프, 4 시각 설정 열기). PM: OTA 재시작 두 번을 넘어 같은 회차로 이어짐, 43건을 `GET /api/log` 두 쪽으로 모두 받음. 미확인: 기록이 수백 건일 때 스와이프, 삭제, 전원을 뺀 뒤 시각 모름, 다른 장소 사용
[^sen-21]: 2026-12-25, `aqmon-2d70`. af5a957에서 미연결 0x62 ping 직후 선을 바로 읽어 '붙잡힘'으로 오판 (점검 34번 중 23번), 0.5초에서 안 돌아옴 → 955b454 (LOW면 최대 2ms 다시 읽음) 뒤 팬 청소 때 0.5초 → 끝난 30초 뒤 60초 복귀 확인. 실제 통신 문제 때의 전환은 미확인.
[^st-04]: 2026-12-03, NodeMCU-32S·Hub v3, logcat 30초 간격 폴링
[^st-05]: 2026-12-03, NodeMCU-32S·Hub v3, devices:status에 CO2·온도·PM2.5 값. 나머지 capability·CO는 미확인, ZE07 미연결
[^st-07]: 2026-12-03, NodeMCU-32S·Hub v3, 센서 상태 "ze07: 없음"
[^st-14]: 2026-12-03, NodeMCU-32S·Hub v3, 구독 등록 뒤 장치 time_synced true. push 서버 reuseaddr 수정 70b57eb 뒤
[^st-15]: 2026-12-03, NodeMCU-32S·Hub v3, 사용자: 토큰 비우고 [허브 연결] 2초 → 페어링 성공
[^st-16]: 2026-12-03, NodeMCU-32S·Hub v3, 사용자 페어링 성공
[^st-18]: 2026-12-03, NodeMCU-32S·Hub v3, 펌웨어 업로드 재부팅 44초 뒤 hub_registered·time_synced true
[^sen-01-dev]: 2026-12-06 NodeMCU-32S fw 0.2.1: SHT45 2초 읽기 nack 0 (측정 대기 15ms, 8e6aef5). 2026-12-05 사용자: SEN68·SHT45 1초 화면 갱신, SCD41 값 바뀜. 주기를 로그로 잰 것은 아님.
[^ui-51]: 2026-12-06 fw 0.2.0 사용자: 끌기 통과 (VERIFY_LOG). fw 0.3.0에서 관성(DEC-UI-45)을 더해 관성 부분은 실물 미확인.
[^ui-53]: 2026-12-06 NodeMCU-32S fw 0.3.0 사용자: 기본 30초 메인 복귀 확인. 예외 화면·편집 값 버림·복귀 시간 변경은 미확인.
[^net-17]: 2026-12-06 NodeMCU-32S: 0.3.1은 약 2분마다 task_wdt 재부팅 (40분에 `watchdog_count` 12 → 32). 0.3.2 5분 관찰 `watchdog_count` 36 그대로·`net.http_fail` 0, 0.3.3·0.3.4에서도 36 그대로. 허브 푸시 (fw 0.3.4, Edge ecb1058): 고치기 전 허브 push 포트 curl 첫 응답 약 3.04초 (4회), 기기 `net` push_ok 0·push_fail 16 (Edge push_server가 `receive(512)`로 읽어 짧은 요청도 3초 시간 제한까지 기다림, 기기는 응답을 450 ms만 기다려 0.3.2 이전 800 ms 때부터 늘 실패로 셌을 것) → 드라이버 재설치 (포트 35417 → 47297, 기기가 약 1분 안에 새 포트 받음) 뒤 curl 첫 응답 0.028~0.158초 (4회), SHT45 뽑았다 꽂음 → push_ok 0 → 2 (오류·복구 이벤트), push_fail 16 그대로. 메모리 부족을 일부러 만든 시험·24시간 관찰은 아직.
[^st-09]: 2026-12-06 Edge ecb1058 뒤 허브가 기기 push(SHT45 오류·복구 2건)에 200으로 응답함 (기기 push_ok 0 → 2). 받은 뒤 바로 다시 읽어 앱 상태가 바뀌는지는 아직 따로 확인 안 함 → 실물 미확인 유지.
[^ui-55]: 2026-12-06 NodeMCU-32S: 0.3.3 → 0.3.4 OTA에는 상자 없음 (받는 쪽이 0.3.3, 정상), 0.3.4가 받는 두 번째 OTA에서 상자 표시 (사용자 통과). 화면 꺼진 상태 OTA·틀린 토큰 때 화면 그대로·실패 상자는 미확인.
[^ui-56]: 2026-12-07 백로그 B11 (0.4.0-dev): 설정 칸 3e69895, 화면 f73f3a6, 드라이버 fc8e69c·eb3ef4e, 합침 d606f03, 실물 피드백 5d3938e. native 328 통과, esp32 플래시 65.7%·RAM 18.1%. 2026-12-07 NodeMCU-32S USB 장입, 주변 Wi-Fi·허브 없음: 화면 켬/끔, 상태바 끔 회색·켬 연결 불능 빨간 빗금 (사용자 통과), Wi-Fi 끔 → 10초마다 연결 시도 멈춤 ("[wifi] 끔 (설정)")·EN 재부팅 뒤 끔 유지 (PM 시리얼), 5d3938e 뒤 겹침 없음·새 문구 (사용자). 미확인 (Wi-Fi·허브 있는 곳): 연결 초록, 다시 켬 → 연결 복귀, 끔 상태 설정 모드, 허브 끔 → 앱 오프라인·RPi 등 다른 LAN 도구 정상.
[^ui-52-rename]: 2026-12-25 통신 둘째 줄 이름 'API 토큰' → '허브 연결' (9f49a7f, REQ-UI-62)은 기기 확인 전. 분류·순서는 그대로.
[^data-12]: 2026-12-06 NodeMCU-32S fw 0.3.3 (OTA 장입, 사용자): `fw` "0.3.3", `free_heap` 81,084 / `heap_total` 272,592 B (8비트 힙), `free_heap_min_boot` 72,288, `heap_max_block` 73,716, `watchdog_count` 36 그대로, `net.http_fail` 0. 힙 하한 40KB는 부팅 직후 충족, 24시간 최소는 미확인. 이 펌웨어 OTA 1회 성공. 보관 끝까지 끌기·1시간 기록 재부팅 유지 미확인. 0.3.2 때 근거는 [^data-11].
[^data-11]: 2026-12-06 NodeMCU-32S fw 0.3.2 (USB 16:47): `free_heap` 65,000 (8비트 힙), `heap_max_block` 59,380, `hist_iram_bytes` 43,200 (10분·1시간 단), 5분 관찰 `watchdog_count` 36 그대로·`net.http_fail` 0, OTA 1회 성공 (사용자 16:50). 24시간 최소 40KB·10분 60분·1시간 6시간 끌기·1시간 기록 재부팅 유지는 미확인. 0.3.1 때 근거는 [^data-10].
[^pwr02-v5]: VER-PWR-02 참고 (2026-12-27, [docs/measurements/2026-12-27-v5-drop.md](../measurements/2026-12-27-v5-drop.md)): 빵판 보드 aqmon-f9d0, **컴퓨터 USB**에서 보드 5V 핀 4.704V (USB 입력 5.057V, 사용자 멀티미터) → 수용 기준 ≥ 4.75V에 못 미침. 5V 2A 어댑터로는 아직 안 잼, 최대 부하 순간 (오실로스코프)도 안 잼. 판정은 그 뒤. 경고 기준만 4.60V로 바꿈 (DEC-PWR-09)
[^data-10]: 2026-12-06 NodeMCU-32S fw 0.3.1: `free_heap` 59,684 / `heap_total` 301,988 B, 24시간 최소 59,684·최대 62,412 (부팅 직후). 힙 하한 40KB (사용자 2026-12-06): 24시간 최소 40KB 이상은 미확인, 0.3.1은 OTA 실패 (8비트 힙 부족, DEC-SYS-03). 10분 60분·1시간 6시간 끌기·1시간 기록 재부팅 유지는 미확인. 옛 REQ-DATA-09 때 근거는 [^data-08].
[^ui-48-dev]: 2026-12-12 doc-sync 대조로 고침: 전에는 "실물 부분 확인 (NodeMCU-32S)"였으나 근거가 옛 REQ-UI-03 때 2026-12-03 확인뿐 ([^ui-03], 배치·글자 크기가 바뀌기 전). REQ-UI-48 배치 (2026-12-05)·굵게 → 보통 14는 기기에서 본 기록이 없음 (VERIFY_LOG).
