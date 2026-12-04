# 펌웨어 용량 측정 (2026-12-04)

리팩토링 단계마다 `env:esp32`(본 보드 NodeMCU-32S, DEC-HW-14, `huge_app.csv` 앱 칸 3MB 한 칸) 용량을 같은 방법으로 재서 비교한다.

- 측정 도구: `firmware/tools/size_report.py <env> [--md]` (빌드 산출물 `firmware.elf`·`firmware.map`·`firmware.bin`·`partitions.bin`)
- 범주 합계는 링커 map 입력 섹션을 오브젝트·섹션 이름으로 나눠 더한 값 (플래시 = text+rodata+data). bin과의 차이는 이미지 헤더·정렬 여백
- 빌드: PlatformIO espressif32@7.1.3 (Arduino 2.x), LovyanGFX 1.3.0, ArduinoJson 7.4.3

## 기준 (리팩토링 전, 커밋 70de97d)

요약: firmware.bin **2,657,344 B (2,595 KB) = 앱 칸 3MB의 84.5%** (남는 477 KB). 한글 글꼴 efontKR 6종이 **1,445 KB (bin의 55.7%)**, FreeSans 18 KB. RAM 정적 사용 63,272 B (pio 보고, 내부 RAM 327,680 B의 19.3%).

#### (a) firmware.bin 과 파티션 앱 칸 (esp32)
| 항목 | 바이트 | KB | bin 비율 | 남는 KB |
|---|---:|---:|---:|---:|
| firmware.bin | 2657344 | 2595.1 |  |  |
| 앱 칸 app0 @0x10000 | 3145728 | 3072.0 | 84.5% | 476.9 |

#### (b) 영역별 크기 (xtensa size -A, 묶음)
| 영역 | 바이트 | KB |
|---|---:|---:|
| .text | 935271 | 913.4 |
| .rodata | 1695272 | 1655.5 |
| .data | 26648 | 26.0 |
| .bss | 36640 | 35.8 |

#### (d) 범주별 합계 (링커 map 입력 섹션)
| 범주 | 플래시 B | 플래시 KB | bin 대비 | RAM B (data+bss) |
|---|---:|---:|---:|---:|
| efontKR 글꼴 | 1479873 | 1445.2 | 55.7% | 0 |
| FreeSans 글꼴 | 18324 | 17.9 | 0.7% | 0 |
| LovyanGFX (글꼴 제외) | 77584 | 75.8 | 2.9% | 556 |
| Wi-Fi·네트워크 | 532899 | 520.4 | 20.1% | 25588 |
| Bluetooth | 5853 | 5.7 | 0.2% | 4538 |
| 프로젝트 lib | 51592 | 50.4 | 1.9% | 4 |
| 프로젝트 src | 45457 | 44.4 | 1.7% | 13493 |
| 기타 (IDF·Arduino 코어·libc 등) | 439286 | 429.0 | 16.5% | 18805 |
| 합계 | 2650868 | 2588.7 | 99.8% | 62984 |

#### (c) 큰 심볼 상위 30 (nm --size-sort)
| 바이트 | KB | 종류 | 심볼 |
|---:|---:|---|---|
| 324224 | 316.6 | D | lgfx_efont_kr_16 |
| 272713 | 266.3 | D | lgfx_efont_kr_14_b |
| 265704 | 259.5 | D | lgfx_efont_kr_14 |
| 226287 | 221.0 | D | lgfx_efont_kr_12 |
| 225373 | 220.1 | D | lgfx_efont_kr_12_b |
| 165524 | 161.6 | D | lgfx_efont_kr_10 |
| 12258 | 12.0 | T | _vfprintf_r |
| 11979 | 11.7 | T | _svfprintf_r |
| 9345 | 9.1 | T | __ssvfscanf_r |
| 8362 | 8.2 | T | _vfiprintf_r |
| 8143 | 8.0 | d | lgfx::v1::fonts::FreeSansBold24pt7bBitmaps |
| 8130 | 7.9 | T | _svfiprintf_r |
| 8081 | 7.9 | T | __ssvfiscanf_r |
| 6144 | 6.0 | b | netio::(anonymous namespace)::g_page |
| 5771 | 5.6 | T | mdns_parse_packet |
| 5352 | 5.2 | T | screen::drawPage(lgfx::v1::LGFX_Sprite&, screen::PageContext const&) |
| 4548 | 4.4 | t | esp_internal_sha1_parallel_engine_process |
| 4503 | 4.4 | d | lgfx::v1::fonts::FreeSansBold18pt7bBitmaps |
| 4096 | 4.0 | T | tcp_input |
| 3800 | 3.7 | B | g_cnxMgr |
| 3745 | 3.7 | T | nd6_input |
| 3538 | 3.5 | t | mbedtls_sha512_software_process |
| 3426 | 3.3 | T | WebServer::_parseForm(WiFiClient&, String, unsigned int) |
| 3312 | 3.2 | T | _strtod_l |
| 3243 | 3.2 | T | WebServer::_parseRequest(WiFiClient&) |
| 3200 | 3.1 | T | _dtoa_r |
| 3192 | 3.1 | t | tcp_receive |
| 3137 | 3.1 | T | ieee80211_sta_new_state |
| 3132 | 3.1 | b | netio::begin(netio::Host*, api::Backend*, char const*)::service |
| 2658 | 2.6 | T | __ieee754_pow |

## 단계별 변화 (env:esp32)

bin은 `firmware.bin` 크기, 앱 칸 % = bin / 3,145,728 B (huge_app app0), 정적 RAM은 pio 보고 (data+bss, 내부 RAM 327,680 B).

| 단계 | 커밋 | bin B | 앱 칸 % | 정적 RAM B | 비고 |
|---|---|---:|---:|---:|---|
| 기준 | 70de97d | 2,657,344 | 84.5% | 63,272 | |
| A 버그 | 8afae10 | 2,657,504 | 84.5% | 63,304 | B 빌드와 같은 펌웨어 코드 (B는 시험·static_assert만) |
| B 안전망 시험 | 3584807 | 2,657,504 | 84.5% | 63,304 | 펌웨어 코드 변화 없음. bin은 빌드 시각 칸만 다름 |
| C1 board.h | 0d49ebd | 2,657,504 | 84.5% | 63,304 | 7개 env 모두 ELF 할당 섹션(.flash.text·.flash.rodata·.iram0.text·.dram0.data 등) 바이트 동일, bin 크기 동일 (bin 차이는 0xB0의 ELF SHA-256뿐) |
| 2단계 글꼴 서브셋 | 0520019 | 1,234,128 | 39.2% | 63,304 | efontKR 6종 1,479,825 B → 서브셋 55,224 B (405자: ASCII 95 + 310, DEC-UI-34). bin −1,423,376 B (−53.6%, 앱 칸 84.5% → 39.2%). 원본 `lgfx_efont_kr_*` 심볼 링크 안 됨 (nm). size_report의 "efontKR 글꼴" 범주 = 서브셋 `aq_efont_kr_sub_*`. env:esp32s3 bin 1,201,968 B |
| D3·D4 기록 정리 | 350757d | 1,235,744 | 39.3% | 63,304 | D4: 그래프 기록 RAM을 uint16 양자화 → `sizeof(hist::Recorder)` 54,856 B → 27,912 B (힙, 부팅 때 malloc이라 정적 RAM에는 안 보임 → `free_heap` 약 26.9KB 늘 것). D3: 기록 파일 정리의 최대 23.8KB malloc 제거 (512 B 스택 버퍼). 새 로그 문구로 글꼴 +1자 (406자, 55,389 B). env:esp32s3 bin 1,203,584 B |
| 4단계 OTA 켜기 | 4a1fbda | 1,247,248 | **68.0%** (새 앱 칸 1,835,008 B) | 65,200 | 파티션 `partitions_aq_4mb.csv` (app0·app1 각 0x1C0000 = 1.75MB, LittleFS 384KB). 이 행부터 앱 칸 % = bin / 1,835,008 B (옛 3MB 칸 기준이면 39.6%). `AQ_HAS_OTA=1`로 ArduinoOTA가 링크되어 bin +11,504 B, 정적 RAM +1,896 B. 남는 칸 574KB. env:esp32_ota 같은 펌웨어. env:esp32s3 bin 1,204,640 B |
| C2 의존성 풀기 | 37a1e89 | 1,247,312 | 68.0% | 65,200 | `ui::Settings`·범위 상수를 `lib/ui/settings_model.h`로 (config.h가 menu.h·터치 배치를 안 끌어옴), `crc32`·`epochValid`를 `lib/util`로. 동작 불변, bin +64 B (.flash.rodata +64, .flash.text +8: crc32가 별도 번역 단위로). env:esp32s3 bin 1,204,704 B |
| C3 죽은 코드 제거 | ecebe3b | 1,247,232 | 68.0% | 65,200 | `ui::History`(lib/ui/history.h)·`menuItemEnabled`·메뉴 "준비 중" 분기·`describeI2cAddr`의 도달 불가 분기·`kTzMinMin`·`kTzMaxMin` 삭제. bin −80 B. 글꼴 서브셋 변화 없음 (`font_subset.py --check` 통과). env:esp32s3 bin 1,204,576 B |
| C4 lib로 이동+시험 | d94dedd | 1,247,344 | 68.0% | 65,200 | 그래프 축 `ui::graphScale`·시간축 글자, 경고 기준 글자, 시각·팬 세정 글자, 취침 일정, `/api/info` 채우기·FRC 결과 변환(`lib/bridge/info_bridge.h`), I2C 예상 주소를 lib로. bin +112 B (함수가 lib 번역 단위로 나뉘어 인라인이 줄고, 팬 세정 화면 버퍼 40 → 48). 글꼴 서브셋 변화 없음. env:esp32s3 bin 1,204,672 B |
| C5 screens.cpp 분할 | c1f6d23 | 1,248,480 | 68.0% | 65,200 | `screens.cpp`(846줄)를 `screen_graph`·`screen_sensors`·`screen_settings`·`screen_net`·`screen_info`·`screens`(메뉴·터치 보정·drawPage)로 나누고, 버튼·제목줄·`stepper`·`drawEntryRow`를 `draw_util.cpp`로. 버튼 스타일 도우미 `selectedStyle`·`holdStyle`, 색 상수 `kTableHead`·`kSelFill`·`kHoldWarn`·`kHoldAccent` (값 그대로). bin +1,136 B (화면 함수가 번역 단위 밖으로 나가 drawPage 안 인라인이 줄어듦). 정적 RAM 같음. env:esp32s3 bin 1,205,792 B (+1,120) |
| C6 설정 필드 표 | 73460aa | 1,248,032 | 68.0% | 65,200 | `cfg::kFields`(태그·저장 형식·Config 위치·JSON 키·범위) 한 표로 serialize·deserialize·sanitize·`buildSettings`·`applySettings` 공용, 소수 범위 `cfg::kTempOffsetRange`·`kVoltScaleRange` 추가, 경고 기준·subscribe·main_layout·main_rows·wifi_ssid·토큰은 손으로. 저장 바이트·GET JSON(키 순서)·POST 오류 문구가 C5와 같음 (임시 비교 시험으로 기본·전 필드 변경·범위 밖 설정과 POST 본문 28개 출력 diff 0). bin −448 B. env:esp32s3 bin 1,205,344 B (−448) |
| C7 메뉴 −/+ 표 | 16fcb66 | 1,247,936 | 68.0% | 65,200 | `menu.cpp` 화면·취침 모드 −/+ if 체인을 `Stepper` 표(`kDisplaySteppers`·`kSleepSteppers`: 버튼·Settings 필드·범위·밝기 잠금·돌아감·빠른 반복 칸 수) + 루프 하나로, 뒤로 가기는 `parentOf(Page)`. test_menu 수정 없이 통과. bin −96 B |
| C8 SEN68·SCD41 드라이버 | b12a460 | 1,247,936 | 68.0% | 65,200 | SEN68 값 대입을 `apply(const Sen68Values&)` 하나로, 상태 레지스터 처리의 `state_` 직접 대입을 `enter(state, clear_values)`로, CRC 이중 검사 제거(`readWords`가 검사한 워드를 `sensirion_data::sen68FromWords`·`scd4xFromWords`로 해석, `readWords`의 raw 인자 삭제), data-ready 마스크 `kSen6xDataReadyMask`·`kScd4xDataReadyMask`(`sen6xReady`·`scd4xReady`). SCD41도 같은 워드 해석. bin 크기 같음 (정렬 안에서 변화). env:esp32s3 bin 1,205,216 B |
| C9 main.cpp 정리 | af8f555 | 1,248,448 | 68.0% | 65,232 | 설정 주인 `app::SettingsCtl`(바꾸기·적용 알림·저장 시점·토큰 생성 한 곳), `app::ApiBackend`, `app::NetHost`를 `src/app/`로. `netio::Host::config()`는 const, 포털 저장은 `setWifiCredentials`·`ensureToken`으로 (net.cpp가 설정을 직접 고치던 경로와 토큰 생성 중복 제거). 센서 허브는 setup이 먼저 만들고 `hub()` 참조로 써서 null 검사 제거. 정적 RAM +32 B (SettingsCtl의 적용 함수 포인터·NetHost 참조 등). bin +512 B (app 번역 단위로 나뉘어 인라인이 줄고 vtable·함수 포인터). env:esp32s3 bin 1,205,760 B |
| D1·D2·D7 네트워크·loop 효율 | 1a8728d | 1,248,688 | 68.0% | 65,504 | D1: 허브 푸시 타임아웃 연결 1.5 s → 300 ms, 응답 1.5 s → 800 ms (`kPushConnectTimeoutMs`·`kPushReplyTimeoutMs`, 허브가 꺼져 있을 때 loop가 막히는 시간 최대 3 s → 약 1.1 s). D2: `netio::loop`의 Status IP·RSSI·SSID를 연결 상태가 바뀔 때·1초마다만, IP는 `IPAddress` 네 바이트를 snprintf (매 loop `toString()` String 할당 없앰). D7: 스냅샷을 1초에 한 번만 만들어(`refreshSnapshot`) 기록·경고 단계·화면·API가 같이 씀 (예전: 1초마다 2번 + 화면 그릴 때마다 1번, 누르는 중이면 50 ms마다), 데모 값·AP 비밀번호는 화면용 사본에만 덧입힘, `/api/info` mac은 Status 값, 백라이트는 값이 바뀔 때만. 정적 RAM +272 B = 스냅샷 보관(`g_snap`). bin +240 B. env:esp32s3 bin 1,206,048 B |
| D5 설정 포털 | c03321f | 1,248,864 | 68.1% | 59,696 | 포털 페이지 버퍼 6 KB(`g_page`)를 정적 배열에서 설정 모드에 들어갈 때 malloc·나갈 때 free로 (실패하면 페이지 요청 때 다시, 그래도 없으면 503) → 정적 RAM −5,808 B (설정 모드 동안만 힙 6 KB). 페이지는 `send_P`로 버퍼 그대로 보냄 (예전 `String(g_page).substring()` 6 KB 복사 2번 없앰). 스캔 SSID는 `wifi_ap_record_t`에서 `char[33]`으로 한 번만 복사 (`WiFi.SSID(i)` String 2번 없앰). `net_logic` Buf: 넘침 감지·줄 단위 되돌림, 목록이 넘치면 넘친 줄부터 빼고 꼬리(직접 입력·저장 버튼·`</form></body></html>`) 보장, `esc`는 임시 버퍼(200 B) 없이 바로 씀. bin +176 B. env:esp32s3 bin 1,206,192 B |
| D6 API 입력 제한 | 7c9bf72 | 1,247,840 | 68.0% | 59,696 | 본문이 2048 B(`Service::kMaxBody`)를 넘으면 토큰 확인 전에 413, `deserializeJson`에 `NestingLimit(4)` (세 파서 공용 `parseBody`), `applySettings`는 Service의 사본에 바로 써서 Config 사본 하나 줄임 (실패하면 Service가 버림 → 400 원자성 그대로), `finish()`는 `measureJson` 없이 `serializeJson` 반환값으로 잘림 판단 (JSON 한 번만 훑음). API 응답은 `send_P`로 버퍼 그대로 (String 복사 없음), 요청 IP는 `IPAddress`에서 snprintf. bin −1,024 B (`measureJson` 인스턴스들 빠짐). 정적 RAM 같음. env:esp32s3 bin 1,205,056 B |
