# 문서 2단계 결과 (2026-12-03, 문서 세션) — 구현 항목 + 코드 주석 ID 변경

새 기준 문서: `docs/spec/` (README, requirements, design, decisions, traceability, id-map). 옛 `docs/requirements.md`는 기록용. `CLAUDE.md`는 지침 + 핵심 사실로 줄였고, 부품·구매·진행 이력은 `docs/project-log.md`. 커밋 안 함.

## A. 구현 항목 (승인된 요구사항, 코드 없음 또는 일부)

| # | 요구사항 | 할 일 | 설계 | 담당 제안 |
|---|---|---|---|---|
| 1 | REQ-UI-37 | 기기 정보 화면 [공장 초기화] 2초: 설정·경고 기준·토큰·Wi-Fi·구독·그래프 기록(LittleFS)·세정 기록 삭제, 터치·전압 보정 유지 → 재부팅 → 설정 모드 | DES-UI-07, DEC-UI-24 | 펌웨어 통합 |
| 2 | REQ-UI-38·39, REQ-SYS-10 | 취침 모드: 메뉴 › 화면에 켜기·시작/끝(10분 단위, 자정 넘김)·취침 밝기(5~100, 기본 10). 취침 중엔 상시 켜기 무시. 시간대 `tz_offset_min` 기본 +540. 허브 시각 전에는 적용 안 함. 백라이트 고정이면 취침 밝기 숨김 | DES-UI-06, DEC-UI-25 | 펌웨어 통합 |
| 3 | REQ-HW-91 폐기 | `lib/ui/ui_logic`의 lux 밝기 곡선·`sleep_lux`·동작 감지 취침 로직과 그 시험(test_ui:76 등) 삭제 | DES-UI-06 | 펌웨어 통합 |
| 4 | REQ-SEN-13·15, REQ-SEN-02 예외 | SEN68 자동 팬 세정: 주기(기본 7일, 1~30) → stop → start_fan_cleaning → 약 10초 → start, 그동안 '예열'. 마지막 세정 epoch(모르면 0) + 세정 뒤 누적 가동시간 NVS. 허브 시각 전 세정은 같은 부팅이면 거꾸로 계산, 재부팅되면 일시 '모름'. 먼저 SEN6x 데이터시트로 명령·권장 주기·VOC/NOx 상태 유지 확인 (CLAUDE.md 링크 404) | DES-SEN-05, DEC-SEN-07 | 장비 드라이버 (+ 통합: 저장·화면) |
| 5 | REQ-UI-26, REQ-NET-09 | 기기 정보 화면·`/api/info`에 `fan_clean` {last_epoch, since_s} | DES-NET-03 | 통합 |
| 6 | REQ-NET-10, REQ-DATA-06 | `/api/settings`·`lib/settings`에 `sleep_enabled`, `sleep_start`, `sleep_end`, `sleep_brightness_pct`, `tz_offset_min`, `fan_clean_days` | DES-NET-03, DES-DATA-02 | 통합 |
| 7 | REQ-NET-15 | 허브 연결 판정 창 = max(최근 폴링 간격 × 2, 120초). 지금 `ui::hubOnline` 2분 고정 | DES-NET-07, DEC-NET-05 | 통합 |
| 8 | REQ-SEC-09 | 토큰 오답 60초에 5번 넘으면 60초 동안 🔒 요청 거부 (429 제안), native 시험 | DES-SEC-03, DEC-SEC-05 | 통합 |
| 9 | REQ-SEN-16 | 드라이버 `stats()`(성공·NACK·CRC·타임아웃·재초기화)를 `/api/info`로 | DES-SEN-01 | 통합 |
| 10 | REQ-SEC-10 | README(넣음)·`docs/edge/install.md`에 평문 HTTP 위험 문구 | DES-SEC-04 | Edge (install.md) |
| 11 | REQ-SEC-03 확인 | Wi-Fi 설정 모드·변경 때 토큰이 유지되는지 확인 (코드 확인 필요) | DES-SEC-01 | 통합 |
| 12 | REQ-UI-36 확인 | 메인 값 갱신 주기 1초인지 확인 | DEC-UI-27 | 통합 |

구현하면 `docs/spec/traceability.md`의 코드·시험·상태 열 갱신 (또는 문서 세션에 알림).

## B. 코드 주석 ID 변경 목록

기준: `docs/spec/id-map.md`. 주석의 옛 ID와 옛 CLAUDE.md 절 참조(그 절은 2026-12-03 `docs/spec/design.md`로 옮김)를 새 ID·위치로 바꾼다. 줄 번호는 2026-12-03 grep 기준. 코드 동작은 바꾸지 않음 (sen68_driver.h:17만 예외: 내용이 결정과 달라짐)

| 파일:줄 | 옛 | 새 | 지금 줄 |
|---|---|---|---|
| `firmware/lib/api/api.h:1` | NET-02, CLAUDE.md 절 | REQ-NET-08~12·REQ-SEC-01, docs/spec/design.md DES-NET-03 | // HTTP API (CLAUDE.md '시스템 구조 › ESP32-S3 펌웨어', NET-02). 하드웨어 무관, native 테스트: test/test_… |
| `firmware/lib/api/api.h:47` | NET-04 | DEC-NET-04 | const char* device_id = "";      // NET-04, 공장 MAC 끝 4자리 소문자 hex |
| `firmware/lib/api/api.h:66` | DEC-47 | DEC-NET-02 | // "time"(UTC epoch 초, 선택)은 허브 시각 (DEC-47). 없으면 *epoch = 0. 2024-01-01 전이거나 정수가 아니면 400 |
| `firmware/lib/api/api.h:98` | DEC-47 | DEC-NET-02 | // 허브가 /api/subscribe로 준 시각 (DEC-47). 맞췄으면 true |
| `firmware/lib/history/graph_history.h:1` | UI-10, 11, DATA-01 | REQ-UI-16·17, REQ-DATA-01~03 | // 그래프 기록 1시간 / 24시간 / 30일 (UI-10, 11, DATA-01). 하드웨어 무관, native 테스트: test/test_history |
| `firmware/lib/i2c_check/i2c_check.h:3` | CLAUDE.md 절 | docs/spec/design.md DES-HW-04 | // - 이 프로젝트의 I2C 주소 표 (CLAUDE.md 'I2C 주소 맵') |
| `firmware/lib/net_logic/net_logic.h:2` | NET-01 | REQ-NET-01 | //   - WifiLogic: 설정 모드(AP) 열고 닫기, STA 재연결 간격 (NET-01, UI_DESIGN §3.6) |
| `firmware/lib/net_logic/net_logic.h:3` | CLAUDE.md 절 | docs/spec/design.md DES-NET-04 | //   - PushQueue: 이벤트 푸시 1회 재시도 (CLAUDE.md 이벤트 푸시) |
| `firmware/lib/net_logic/net_logic.h:53` | D-26 | DEC-SEC-01 | // --- 설정 모드 AP 비밀번호 (UI_DESIGN D-26) ------------------------------------------------ |
| `firmware/lib/net_logic/net_logic.h:76` | DEC-47 | DEC-NET-02 | // --- 시각 (DEC-47: 허브가 주는 시각, 인터넷 NTP 안 씀) --------------------------------------- |
| `firmware/lib/net_logic/net_logic.h:86` | CLAUDE.md 절 | docs/spec/design.md DES-NET-03 예시 | uint32_t ts = 0;       // 가동 초 (CLAUDE.md 예시의 ts) |
| `firmware/lib/net_logic/net_logic.h:136` | NET-04 | DEC-NET-04 | // 장비 ID (NET-04): 공장 MAC 끝 2바이트 소문자 hex "1a2b". mDNS 호스트·인스턴스 이름은 "aqmon-1a2b" |
| `firmware/lib/power_monitor/power_monitor.h:1` | PWR-04, CLAUDE.md 절 | REQ-PWR-04, docs/spec/design.md DES-PWR-03 | // 전압 측정 (PWR-04, CLAUDE.md '전압 측정'). 하드웨어 무관, native 테스트: test/test_power |
| `firmware/lib/power_monitor/power_monitor.h:54` | CLAUDE.md 절 | DES-PWR-03 | // 경고 (CLAUDE.md): 5V < 4.75V, 센서 3.3V가 3.20~3.40V 밖. NAN이면 경고 아님 |
| `firmware/lib/secure_store/secure_store.h:1` | NET-03 | DEC-SEC-02 | // NVS 비밀값 암호화 층 (NET-03). 하드웨어 무관: 암호 엔진(AEAD)·키 공급원·난수는 주입한다. |
| `firmware/lib/sensors/readings.h:15` | UI-14 | REQ-UI-23 | // 센서 값 화면의 raw 열 (UI-14): 센서가 보낸 정수 그대로 |
| `firmware/lib/sensors/sen68_driver.h:15` | CLAUDE.md 절 | DEC-SEN-04 | // 측정은 끄지 않는다 (CLAUDE.md: VOC/NOx 알고리즘은 연속 측정 전제). stop_measurement(0x0104)는 보내지 않음. |
| `firmware/lib/sensors/sen68_driver.h:17` | requirements HW-07 + '팬 세정은 하지 않는다' | DEC-SEN-07. 내용도 바뀜: 자동 팬 세정(REQ-SEN-13) 구현 때 주석 고침 | // 동작한다 → 측정을 멈춰야 하므로 팬 세정은 하지 않는다 (2026-12-03 사용자 결정, requirements HW-07). |
| `firmware/lib/sensors/sensor_hub.h:27` | UI-13 | REQ-UI-25 | // UI-13 I2C ID 스캔 결과 |
| `firmware/lib/ui/alert.h:4` | D-25 | DEC-UI-21 | // 히스테리시스 2% (D-25): 등급이 오를 때는 바로, 내려갈 때는 기준을 2% 느슨하게 한 선을 벗어나야. |
| `firmware/lib/ui/alert.h:36` | UI-20 | REQ-UI-10 | // 기준 편집 (UI-20): 항목별 한 칸·허용 범위 (시뮬레이터 ITEMS.step/min/max) |
| `firmware/lib/ui/alert.h:42` | UI-22 | REQ-UI-12 | // 근거 기관 (UI-22): danger=false 경고, true 위험 |
| `firmware/lib/ui/menu.h:87` | D-26 | DEC-SEC-01 | WifiShowSecret,   // 설정 모드 화면 탭: AP 비밀번호·QR을 다시 1분 표시 (D-26) |
| `firmware/lib/ui/snapshot.h:2` | CLAUDE.md 절 | docs/spec/design.md DES-NET-03 예시 | // /api/status JSON과 같은 이름을 쓴다 (CLAUDE.md 응답 예시). |
| `firmware/lib/ui/snapshot.h:48` | D-26 | DEC-SEC-01 | char ap_pass[9] = "";       // 설정 모드 AP 비밀번호 (D-26) |
| `firmware/lib/ui/snapshot.h:61` | UI-14 | REQ-UI-23 | // 센서가 보낸 정수 그대로 (센서 값 화면 raw 열, UI-14). sensors::Raw와 같은 배치 |
| `firmware/lib/ui/touch_layout.h:29` | UI-10 | REQ-UI-16 | // 그래프 기간 버튼 1시간 / 24시간 / 30일 (UI-10) |
| `firmware/lib/ui/touch_layout.h:70` | UI-24 | REQ-UI-11 | // 경고 기준 표: 머리줄 21~41, 한 줄 25px (UI-24) |
| `firmware/src/bringup/i2c_probe.h:29` | CLAUDE.md 절 | docs/spec/design.md DES-HW-04 | DeviceReport dev[5];      // CLAUDE.md I2C 주소 맵 순서 (0x10, 0x36, 0x44, 0x62, 0x6B) |
| `firmware/src/bringup/nodemcu_test.cpp:22` | CLAUDE.md 절 | DEC-SEN-04 | //   SEN68: 연속 측정 (끄지 않음, CLAUDE.md 작업 규칙). 1초마다 data ready 확인 후 읽기, 10초마다 상태 레지스터 |
| `firmware/src/display/draw_util.h:37` | D-20 | DEC-UI-16 | inline const lgfx::IFont* fontNum() { return &fonts::FreeSansBold18pt7b; }   // 메인 값 (D-… |
| `firmware/src/display/draw_util.h:40` | D-19 | DEC-UI-15 | // 단위는 efontKR에 있는 글자로 (D-19: µ 대신 u) |
| `firmware/src/display/screens.cpp:84` | UI-27 | REQ-UI-20 | // 눈금: 1·2·2.5·5 × 10^n 간격으로 4~6칸, 축 끝을 눈금에 맞춤 (UI-27) |
| `firmware/src/display/screens.cpp:134` | UI-23 | REQ-UI-19 | // 기준선: 축 왼쪽에 값만 (글자 '경고'·'위험' 없음, UI-23). 위험선이 범위 밖이면 "2000↑" |
| `firmware/src/display/screens.cpp:311` | UI-13 | REQ-UI-25 | // --- I2C ID 스캔 (§3.3, UI-13) ---------------------------------------------------------… |
| `firmware/src/display/screens.cpp:352` | UI-20, 22, 24, 25 | REQ-UI-10·12·11·08 | // --- 경고 기준 (§3.4, UI-20, 22, 24, 25) ------------------------------------------------- |
| `firmware/src/display/screens.cpp:477` | D-26 | DEC-SEC-01 | // D-26: WPA2 + 무작위 숫자 8자리. 비밀번호·QR은 1분만 보이고, 화면을 탭하면 다시 1분 |
| `firmware/src/display/screens.h:12` | UI-13 | REQ-UI-25 | // I2C ID 스캔 화면 (UI-13). 드라이버 sensors::I2cScanResult를 main.cpp가 옮겨 담음 |
| `firmware/src/display/screen_main.cpp:34` | UI-02 | REQ-UI-01 | // 상태바: Wi-Fi RSSI(dBm), 허브 연결, 5V 전압 (UI-02) |
| `firmware/src/main.cpp:4` | UI-17 | REQ-UI-28 | // 입력은 터치만. 화면이 꺼져 있으면 첫 터치는 화면만 켠다 (UI-17). |
| `firmware/src/main.cpp:368` | UI-17 | REQ-UI-28 | // 첫 누름에서 화면이 꺼져 있었으면 켜기만 (UI-17). 누르는 동안 유지 타이머 연장 |
| `firmware/src/net/net.cpp:63` | D-26 | DEC-SEC-01 | // WPA2 + 열 때마다 새 무작위 숫자 8자리 (UI_DESIGN D-26). NVS에 저장하지 않음 |
| `firmware/src/net/net.cpp:177` | DEC-47 | DEC-NET-02 | // 시각은 인터넷 NTP를 쓰지 않고 허브가 /api/subscribe로 준다 (DEC-47, setClockFromHub) |
| `firmware/src/net/net.cpp:179` | NET-04 | DEC-NET-04 | MDNS.setInstanceName(g_host_name);  // 서비스 인스턴스 이름도 aqmon-xxxx (NET-04) |
| `firmware/src/net/net.h:27` | D-26 | DEC-SEC-01 | char ap_pass[9] = "";           // 설정 모드 AP 비밀번호 (D-26, 저장 안 함) |
| `firmware/src/net/net.h:48` | DEC-47 | DEC-NET-02 | uint32_t epochNow();  // 허브가 시각을 주기 전이면 0 (DEC-47) |
| `firmware/src/net/net.h:51` | NET-04 | DEC-NET-04 | const char* deviceId();   // "1a2b" (NET-04) |
| `firmware/src/power/voltage.h:1` | PWR-04 | REQ-PWR-04 | // 전압 ADC 어댑터 (GPIO 4·5, PWR-04). 계산·경고는 lib/power_monitor |
| `firmware/src/storage/storage.cpp:59` | NET-03 | DEC-SEC-02 | // --- 설정 암호화 (NET-03) ------------------------------------------------------------- |
| `firmware/src/storage/storage.h:11` | NET-03 | DEC-SEC-02 | // --- 설정 (NVS "aqcfg"/"blob_e", AES-256-GCM, NET-03) --- |
| `firmware/src/storage/storage.h:29` | DATA-01 | REQ-DATA-03 | // --- 그래프 기록 (LittleFS /h24.bin, /h30.bin, DATA-01) --- |
| `firmware/test/test_api/test_main.cpp:220` | DEC-47 | DEC-NET-02 | // 허브 시각 (DEC-47): subscribe 본문 "time"(epoch 초, 선택) |
| `firmware/test/test_menu/test_main.cpp:407` | D-26 | DEC-SEC-01 | // 그 밖의 곳을 탭하면 AP 비밀번호·QR 다시 1분 표시 (D-26) |
| `firmware/test/test_menu/test_main.cpp:425` | UI-20, 22, 24, 25 | REQ-UI-10·12·11·08 | // --- 경고 기준 표·편집 (UI-20, 22, 24, 25) ----------------------------------------------- |
| `firmware/test/test_net/test_main.cpp:167` | D-26 | DEC-SEC-01 | // --- 설정 모드 AP 비밀번호·QR·표시 타이머 (UI_DESIGN D-26) --- |
| `firmware/test/test_net/test_main.cpp:229` | DEC-47 | DEC-NET-02 | // 허브 시각 맞춤 (DEC-47): 장치 시각이 없거나 5초 넘게 어긋날 때만 |
| `firmware/test/test_secure_store/test_main.cpp:1` | NET-03 | DEC-SEC-02 | // NVS 비밀값 암호화 층 (NET-03, native): pio test -e native -f test_secure_store |
| `firmware/test/test_ui/test_main.cpp:76` | CLAUDE.md 절 | 삭제 대상 (조도 로직 폐기, REQ-HW-91 → 시험째로 삭제) | // CLAUDE.md: 10 lux 미만 5~10%, 100~500 lux 40~70% |
| `firmware/include/pins.h:1` | CLAUDE.md 절 | docs/spec/design.md DES-HW-03 표 (바꾸면 그 표도) | // 핀 배정. 기준은 CLAUDE.md "핀 배정" 표 — 바꾸면 그 표도 같이 수정할 것. |
| `edge-driver/src/aq/convert.lua:127` | DEC-47 | DEC-NET-02 | -- 허브 시각 (DEC-47): 펌웨어는 2024-01-01 이전 time을 400으로 거부 → 그보다 이르면(허브 시계 미설정) 빼고 보냄 |
| `edge-driver/src/aq/convert.lua:150` | NET-04, CLAUDE.md 절 | DEC-NET-04, docs/spec/design.md DES-NET-02 | -- 장비 ID (CLAUDE.md mDNS 줄, requirements NET-04) |
| `edge-driver/src/aq/discovery.lua:2` | NET-04 | DEC-NET-04 | -- 기기 구분은 IP가 아닌 장비 ID (TXT id → 인스턴스 이름 aqmon-xxxx 순, NET-04). DNI = "aqmon-<id>" |
| `edge-driver/src/aq/httpwire.lua:2` | CLAUDE.md 절 | DEC-ST-01 | -- Edge 내장 HTTP 라이브러리 대신 cosock TCP 소켓에 직접 쓰기 위한 것 (CLAUDE.md '주의' 참고). |
| `edge-driver/src/init.lua:2` | CLAUDE.md 절 | docs/spec/design.md §8 (DES-ST-01~05) | -- 기준: CLAUDE.md 'SmartThings Edge 드라이버', docs/edge/ |
| `edge-driver/tests/lua/test_convert.lua:8` | CLAUDE.md 절 | docs/spec/design.md DES-NET-03 예시 | -- CLAUDE.md '/api/status 응답 예시' |
| `edge-driver/tools/fake_device.py:4` | CLAUDE.md 절 | docs/spec/design.md DES-NET-03 | CLAUDE.md '시스템 구조 › ESP32-S3 펌웨어'의 API를 흉내 낸다: |
| `edge-driver/tools/fake_device.py:58` | CLAUDE.md 절 | docs/spec/design.md DES-NET-02 | self.device_id = device_id  # 펌웨어: MAC 끝 4자리 소문자 hex (CLAUDE.md mDNS 줄) |
| `edge-driver/tools/fake_device.py:76` | DEC-47 | DEC-NET-02 | self.time_offset = None  # 허브 시각 - 로컬 시각 (DEC-47, 받기 전 None) |
| `edge-driver/tools/fake_device.py:138` | CLAUDE.md 절 | DES-NET-04 | for _ in range(retries + 1):  # 실패 시 1회 재시도 (CLAUDE.md) |
