# SmartThings Device SDK 2.4.2 직접 연결 용량 실측 (2026-12-28, 브랜치 exp/st-sdk24)

결론
- **블루투스 뺀 판 (④ `esp32_st24_nobt`): 들어감.** 앱 bin **+261 KB** (1,586,048 B = 앱 칸 86.4%, 남음 243 KB). 정적 DRAM +1.6 KB, IRAM +1.7 KB
- **BLE 온보딩 판 (② `esp32_st24`): 안 들어감.** +1,021 KB (로그 끈 ③도 +1,000 KB), 앱 칸을 529 KB 넘음. 가장 큰 몫은 Bluedroid BLE (libbt + BT 컨트롤러 약 707 KB)
- 실행 중 RAM (추정): ④는 BT 예약 56KB가 힙으로 돌아오고 (btInUse() = Arduino 기본 false, 맵에서 확인) SDK 몫 약 45~60 KB → 지금 여유 59~71 KB에서 빠듯 (실측 필요: `st status`). ②는 약 70 KB 이상 부족
- 기기 업로드·삼성 서버 접속·실행 시험 안 함
- 측정 커밋: 이 브랜치 HEAD (기준 ①은 기존 `env:esp32_ota`와 bin이 같음 1,318,752 = 72654d0 때와 같음)

## ④ 블루투스 뺀 판 (사용자 2026-12-28 "블루투스 뺀 2.4로 실험 브랜치에 만들어줘")
- 등록: PC 도구 (SDK `tools/manual_onboarding`) → 결과 값을 시리얼로 넣음 → `st start`에서 `st_device_init()`으로 바로 MQTT 접속 (BLE·SoftAP·HTTP 등록 없음)
- 소스: `extlib/stdk24_nobt` (소스는 `extlib/stdk24/src` 그대로, BLE easysetup·광고·BLE BSP 뺌). 링크에 필요한 easysetup 함수 2개만 스텁 (`stub/iot_easysetup_nobt.c`: 정리 함수는 할 일 없음, 오프라인 진단은 "지원 안 함" 오류 로그)
- 로그: 오류만 (INFO·WARN·RAM 로그 파일·오프라인 진단 끔). 전송 제한 검사(분당 50) 켬. TLS: SDK 그대로 인증서 검증 필수(`VERIFY_REQUIRED`) + 호스트 이름 확인
- 등록 값: NVS "aqst"/"cred_e"에 AES-256-GCM (기존 secure_store, 설정과 다른 AAD). 코드·저장소·빌드 플래그에 없음. 개인키는 `st show`에도 "있음"만
- 보내기 (`lib/st_cloud`, native 시험 test_st_cloud 8개): CO2·CO·PM1·PM2.5·PM10·HCHO·온도·습도. 반올림 단위(온도 0.1, 나머지 1)로 바뀐 값만, 항목마다 최소 60초, 60초 창에 최대 40개. 없음·무시·예열·오류 센서 값은 안 보냄. VOC·NOx 커스텀은 이번에 뺌
- 자동 시작 안 함: 시리얼 `st start`로만

### 사용자가 넣을 값 (시리얼 115200, 한 줄씩)
| 명령 | 값 (manual_onboarding 결과) |
|---|---|
| `st set device_id <UUID>` | deviceId |
| `st set server_url ssl://<호스트>:8883` | MQTT 서버 주소 |
| `st set sn <일련번호>` | serialNumber |
| `st set pubkey <base64 44자>` | ED25519 공개키 |
| `st set prikey <base64 44자>` | ED25519 개인키 (표시 안 함) |
| `st set mnid <4자>` | mnId |
| `st set dip_id <UUID>` | deviceIntegrationProfileKey id |
| `st set dip_major <숫자>` · `st set dip_minor <숫자>` | 프로필 판 번호 |
- 그 밖: `st show` (칸마다 있음·없음, 개인키 값은 안 보임) · `st start` · `st stop` · `st status` · `st clear confirm` (aqst + SDK "stdk" 이름공간 지움, 공장 초기화 때도 지움)
- `st stop`은 보내기만 멈춤: SDK에 연결만 끊는 함수가 없고 `st_conn_cleanup`은 서버의 기기 카드까지 지움 → 연결을 끝내려면 재부팅
- `st status`: 상태, 힙 남음·최대 블록·부팅 뒤 최소, 스택 여유 (loopTask·iot-task·MQTTSocketListen), 보낸 수·실패 수·전송 제한 알림 수·마지막 오류

### ④ 늘어난 몫 (④−①, 맵 파일, B)
| 묶음 | text | rodata | IRAM | 플래시 합 |
|---|---:|---:|---:|---:|
| mbedTLS (crypto·tls·x509) | 77,307 | 19,765 | 0 | **97,132** |
| SDK 본체 (BLE 뺀 것) | 52,048 | 26,382 | 0 | **78,430** |
| libsodium (ED25519) | 39,817 | 31,586 | 0 | **71,403** |
| 우리 코드 (st_direct·st_cloud·storage) | 5,721 | 3,349 | 0 | 9,418 |
| cJSON | 5,393 | 31 | 0 | 5,424 |
| 그 밖 (freertos·lwip·mdns) | | | 1,692 | 약 3,900 |
| 합 | 182,775 | 81,524 | 1,692 | **266,407** |

### ④ 실행 중 RAM (추정)
| 항목 | 양 (B) | 근거 |
|---|---:|---|
| BT 컨트롤러 예약 | 0 (돌아옴) | btInUse()를 정의하지 않아 Arduino 기본(false, esp32-hal-misc.c) → 부팅 때 힙으로. 맵에서 libbt·libbtdm_app 링크 안 됨 확인 |
| 정적 DRAM 증가 | 1,612 | data+bss |
| SDK 태스크 스택 | 10,240 | iot-task 5KB + MQTTSocketListen 5KB |
| TLS (MQTT 상시) | 약 33,000 + 핸드셰이크 때 10~20KB 더 (미확인) | Arduino mbedTLS IN·OUT 각 16KB, 가변 버퍼 꺼짐. 연속 약 16.7KB 두 덩어리 |
| SDK 상태·JSON·큐 | 수 KB (미확인) | |
| 합 | **약 45~60 KB** | 지금 여유 free 약 71 KB, 최소 59.8 KB, 최대 블록 34.8 KB (2026-12-26 조립 기록) → 남는 힙 약 10~25 KB로 빠듯. OTA·HTTP API와 겹치면 모자랄 수 있음 |

## 크기 (같은 커밋, 같은 플래그)
| 항목 | ① 기준 | ② SDK BLE | ③ ② 로그 끔 | ④ 블루투스 뺌 |
|---|---:|---:|---:|---:|
| firmware.bin (B) | 1,318,752 | 2,364,208 | 2,343,008 | **1,586,048** |
| 늘어난 양 | — | +1,045,456 (+1,021 KB) | +1,024,256 (+1,000 KB) | **+267,296 (+261 KB)** |
| 앱 칸 1,835,008 대비 | 71.9% | 128.8% (−529,200) | 127.7% (−508,000) | **86.4% (남음 248,960)** |
| .flash.text | 921,155 | 1,765,903 | 1,752,459 | 1,105,171 |
| .flash.rodata | 276,664 | 439,976 | 432,216 | 357,808 |
| .dram0.data / .bss | 31,304 / 42,920 | 34,264 / 56,104 | 34,264 / 56,080 | 31,724 / 44,112 |
| DRAM 정적 | 74,224 | 90,368 | 90,344 | 75,836 |
| dram0_0_seg 124,580 중 남음 | 50,356 | 34,212 | 34,236 | 48,744 |
| IRAM (vectors+text) | 83,046 | 117,486 | 117,486 | 84,762 |
| IRAM 131,072 중 남음 | 48,026 | 13,586 | 13,586 | 46,310 |
- ②③은 72654d0 때보다 약 10 KB 큼 (시리얼 명령·보내기 규칙·암호화 저장이 더해짐)

## 방법 (①~③, 72654d0)
- 같은 커밋(main 6685b82 + 이 브랜치), 같은 플래그 (`env:esp32` = esp32_ota와 같은 펌웨어, 업로드 설정 없음) + `-Wl,-Map`
  - ① `esp32_st24_base`: SDK 없음
  - ② `esp32_st24`: SDK 붙임 (`AQ_ST_SDK=1`). `src/st/st_direct.cpp`가 st_conn_init → capability 8개 핸들 → st_conn_start, 60초마다 st_cap_send_attr (자동 시작 안 함, `volatile g_enable` = false라 링크에서 안 빠짐)
  - ③ `esp32_st24_lean`: ② + INFO 로그·RAM 로그 파일·오프라인 진단 끔
- bin 크기 = esptool elf2image (①은 PIO firmware.bin과 같음 1,318,752 확인). ②③은 PIO 크기 검사에서 FAILED라 bin을 따로 만듦
- 맵 파일을 라이브러리별로 나눠 ①과 뺌 (`.flash.text`·`.flash.rodata`·IRAM·DRAM)
- device_info·onboarding_config는 예제 자리표시자 (가짜)

## ①~③ 처음 측정 (72654d0, 참고)
| 항목 | ① 기준 | ② SDK | ③ SDK 로그 끔 |
|---|---:|---:|---:|
| firmware.bin (B) | 1,318,752 | 2,354,048 | 2,333,040 |
| 늘어난 양 | — | +1,035,296 (+1,011 KB) | +1,014,288 (+990 KB) |
| 앱 칸 1,835,008 대비 | 71.9% | **128.3% (−519,040)** | **127.1% (−498,032)** |
| .flash.text | 921,155 | 1,759,263 | 1,746,031 |
| .flash.rodata | 276,664 | 436,952 | 429,176 |
| .dram0.data | 31,304 | 34,056 | 34,056 |
| .dram0.bss | 42,920 | 55,848 | 55,824 |
| DRAM 정적 (data+bss) | 74,224 | 89,904 (+15,680) | 89,880 |
| dram0_0_seg 124,580 중 남음 | 50,356 | 34,676 | 34,700 |
| IRAM (vectors+text) | 83,046 | 117,206 (+34,160) | 117,206 |
| IRAM 131,072 중 남음 | 48,026 | 13,866 | 13,866 |

## 맵 파일: 늘어난 몫 (②−①, 72654d0, B)
| 묶음 | text | rodata | IRAM | data | 플래시 합 | bss |
|---|---:|---:|---:|---:|---:|---:|
| libbt.a (Bluedroid 호스트) | 521,604 | 57,459 | 1,341 | 1,167 | **581,571** | 7,129 |
| SDK 본체 (stdk24) | 89,952 | 47,095 | 0 | 120 | **137,167** | 1,657 |
| libbtdm_app.a (BT 컨트롤러) | 88,461 | 5,399 | 30,462 | 951 | **125,273** | 648 |
| libsodium | 39,813 | 31,586 | 0 | 0 | **71,399** | 0 |
| mbedTLS (crypto·tls·x509) | 77,511 | 19,765 | 0 | 60 | **97,336** | 544 |
| cJSON | 5,393 | 31 | 0 | 0 | 5,424 | 8 |
| 그 밖 (freertos·lwip·coexist·우리 st_direct 1.4KB 등) | | | | | 약 11,800 | |
| 합 | 830,787 | 162,571 | 33,894 | 2,733 | **1,029,985** | 10,324 |
- BLE 합 (libbt + libbtdm_app) 706,844 B = 늘어난 양의 69%
- SDK 본체 큰 파일: iot_easysetup_d2d_ble 18KB, iot_api 13KB, iot_capability 12KB, iot_easysetup_st_mqtt 9.6KB, iot_main 9.5KB
- ③ 로그 끄기로 줄어든 건 SDK 본체 20.5 KB뿐 (137,167 → 116,668). BLE·TLS는 Arduino에 미리 빌드돼 있어 옵션으로 못 줄임

## 실행 중 RAM (추정, 코드로 센 것만)
- 지금 기기 (0.4.1, 2026-12-26 조립 기록): free_heap 약 71 KB, 부팅 뒤 최소 59.8 KB, 가장 큰 블록 34.8 KB
| 항목 | 양 | 근거 |
|---|---:|---|
| BT 컨트롤러 DRAM 예약 | 56,156 | Arduino `CONFIG_BTDM_RESERVE_DRAM=0xdb5c`. 지금은 btInUse()=false라 부팅 때 힙에 돌려줌 → SDK는 true여야 함 (`st_direct.cpp`) = 부팅부터 힙에서 빠짐. SDK가 CLASSIC 몫만 돌려줌 (양 미확인) |
| 정적 DRAM 증가 | 15,680 | 위 표 |
| Bluedroid 태스크 스택 | 16,384 | BTC 8192 + BTU 8192 (Arduino sdkconfig) + 컨트롤러 태스크 (미확인) |
| Bluedroid 호스트 힙 | 수십 KB | 미확인 (GATT 서버·버퍼) |
| SDK 태스크 스택 | 10,240~15,360 | 작업 큐 5KB, MQTT 수신 5KB, 로그 파일 5KB(③에선 없음) |
| TLS (MQTT 상시 연결) | 약 33,000 + 핸드셰이크 | Arduino mbedTLS `SSL_MAX_CONTENT_LEN=16384` → IN·OUT 각 16KB+ (가변 버퍼 꺼짐, 미리 빌드라 못 바꿈). 연속 16.7KB 두 덩어리 |
| RAM 로그 파일 | 8,192 | ②만 (`LOG_FILE_RAM_BUF_SIZE`) |
- 합 (온보딩 중, Bluedroid 호스트 힙 빼고): 약 130~145 KB ↔ 지금 여유 59~71 KB → **약 70 KB 이상 부족**
- 온보딩 뒤 BLE를 꺼도(iot_bsp_ble_deinit) 컨트롤러 예약 56KB는 돌려주지 않음 (BLE mem_release 호출 없음) → 상시 TLS 33KB + 56KB만으로 여유를 거의 다 씀

## SDK가 우리 Wi-Fi·API·OTA와 부딪히는 곳 (코드 읽음, 실행 안 함)
- ④에도 그대로 남는 것: 1~3 (Wi-Fi 주인 둘, 드라이버 세션이 exp/st24-port의 port 층에서 맡음), 5 (SNTP `pool.ntp.org` — 코어 `iot_sntp.c`라 port 층 밖), 7, 8, 9. 6(BLE 시작 때 NVS 지움)은 ④엔 없음
1. `iot_bsp_wifi_init`: `esp_netif_create_default_wifi_sta/ap()`·`esp_wifi_init()`를 다시 부름 → Arduino WiFi가 이미 만든 STA netif와 겹침 (IDF 4.4에서 같은 키면 NULL → `assert(g_sta_netif)` 멈춤 가능, 미확인)
2. `esp_wifi_set_storage(WIFI_STORAGE_RAM)`·`set_mode(NULL/STA/APSTA)`·`esp_wifi_stop/start/connect`를 직접 → 우리 STA 재연결·AP 설정 모드(`AQMON-XXXX`)와 Wi-Fi 주인이 둘
3. 기본 이벤트 루프에 WIFI_EVENT·IP_EVENT 처리기를 따로 등록 → 끊김 때 SDK와 우리 코드가 둘 다 재연결
4. Wi-Fi 자격 증명은 앱이 BLE로 주고 SDK 자기 NV("stdk")에 저장 → 우리 설정 포털·NVS와 이중
5. SNTP `pool.ntp.org`·`time.google.com` 접속 후 `settimeofday` → DEC-NET-02(인터넷 NTP 안 씀) 위반, 우리 ClockKeeper(허브 시각·추정 시각)를 건너뛰고 시계를 바꿈
6. BLE 시작 때 `nvs_flash_init()`이 NO_FREE_PAGES·NEW_VERSION이면 `nvs_flash_erase()` → 우리 설정·토큰·마지막 시각까지 지움
7. `esp_restart()` 직접 (기기 삭제 등) → 우리 재시작 전 저장(saveClockNow·설정 저장)을 건너뜀
8. `FS_HW_ENCRYPTION` 옵션을 켜도 Arduino에 `CONFIG_NVS_ENCRYPTION`이 없어 SDK 키(ED25519 개인키)가 평문 NVS에 저장
9. Wi-Fi + BLE 공존 (온보딩 중) + 상시 TLS → ArduinoOTA·HTTP API·mDNS 쪽 힙이 모자랄 가능성 (OTA는 업데이트 중 버퍼를 더 씀)

## 들어가게 하려면 (선택지, 추정)
- OTA 포기 (huge_app 3MB): 플래시 들어감 (약 790 KB 남음). RAM은 그대로 부족
- IDF로 옮겨 NimBLE 사용 + BLE 기능만 빌드: Bluedroid보다 플래시·RAM이 작다고 알려짐 (양 미확인). SDK ESP32 BSP가 Bluedroid API라 BLE 포트를 새로 써야 함
- Arduino 라이브러리를 다시 빌드 (esp32-arduino-lib-builder, BLE 전용·가변 TLS 버퍼): 양 미확인
- 8/16MB + PSRAM 보드: 둘 다 해결, 보드·케이스 다시

## 빌드한 것·시험
- 빌드 폴더 `PLATFORMIO_BUILD_DIR` 따로 (스크래치), `pio run -e esp32_st24_base` / `esp32_st24` / `esp32_st24_lean` (②③은 크기 검사에서 FAILED = 이 결과)
- 막힌 곳과 고친 것: Arduino에 tinycbor 헤더 원본이 없어 SDK의 헤더를 붙임 (`extlib/stdk24/port_aq/cbor_shim`). 그 밖엔 SDK 소스 수정 없이 컴파일·링크됨 (esp_mac.h·esp_random.h shim 필요 없었음)
- 뺀 기능 없음 (BLE 온보딩·MQTT·TLS·ED25519·attr cache·publish 제한 모두 켬, ③만 로그·진단 끔)
- ④ 추가 (이 커밋): native 전체 529개 통과 (test_st_cloud 8개 새로), 기존 `env:esp32_ota` 빌드 bin 1,318,752 = 기준과 같음
- 글꼴: `src/st`의 시리얼 전용 한글 문구는 화면 글꼴 서브셋에서 뺌 (`tools/font_subset.py`·test_font, 기존 env 크기 그대로)
