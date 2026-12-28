# port_aq/bsp: 우리 펌웨어와 부딪히지 않는 SDK 2.4 port 층 (AQ_ST_PORT=1)

- 브랜치 `exp/st24-port` (72654d0에서 갈라짐). SW PM 개발 2/2, 2026-12-28
- 사용자 원문: "블루투스 뺀 2.4로 실험 브랜치에 만들어줘"
- 등록은 PC 도구로 함. 그래서 기기에는 등록용 AP도 BLE도 없음

## 고르는 방법 (SDK 원본은 한 줄도 안 고침)
- `library.json`에는 한 줄만 더함: `"extraScript": "port_aq/select_port.py"`
- `select_port.py`는 빌드에 `AQ_ST_PORT=1`이 있을 때만 srcFilter를 바꿈
  - 뺌: `src/port/bsp/esp32/iot_bsp_{wifi,system,fs}_esp32.c`, `src/iot_sntp.c`
  - 넣음: 이 폴더의 `*.c`
- `AQ_ST_PORT`가 없는 빌드(`env:esp32_st24`·`esp32_st24_lean`)는 전과 같음
- `iot_bsp_nv_data_esp32.c`는 원본을 그대로 씀
  - 이 파일은 항목 → 이름 표만 있고 하드웨어를 건드리지 않음
  - 이름은 모두 NVS 키 길이(15자) 안이고, native 시험이 확인함

## 파일별
| 파일 | 대신하는 원본 | 하는 일 |
|---|---|---|
| `iot_bsp_wifi_aq.c` | `iot_bsp_wifi_esp32.c` | esp_wifi·esp_netif·이벤트 루프를 부르지 않음. loop가 넘긴 상태만 SDK에 줌 |
| `iot_bsp_system_aq.c` | `iot_bsp_system_esp32.c` | 재부팅은 요청만 하고 loop가 우리 `reboot()`로 처리. 시각 읽기는 우리 시계, 시각 쓰기는 무시 (차이만 기록) |
| `iot_bsp_fs_aq.c` | `iot_bsp_fs_esp32.c` | NVS 이름공간 `aqst`. `nvs_flash_init`·`nvs_flash_erase` 안 씀. 비밀값은 버리거나 AES-GCM으로 감쌈 |
| `iot_sntp_aq.c` | `src/iot_sntp.c` | 망에 아무것도 보내지 않음 (pool.ntp.org·time.google.com 없음) |

- 판정 로직(순수 함수)은 `firmware/lib/st_port` (native 시험 `test_st_port`)
- 우리 쪽 연결 코드
  - `src/app/st_port_glue.cpp`: loop마다 상태를 넘기고, 재부팅 요청을 꺼내고, 감싸기 훅을 등록
  - `src/storage` `sealSt`·`openSt`: 감싸기·풀기
  - 공장 초기화 때 `aqst`도 지움

## 부딪히는 곳별 처리
1. **Wi-Fi**
   - 우리 Arduino WiFi가 주인임
   - SDK의 `set_mode`는 이렇게 답함
     - STATION·OFF·SCAN: 무시하고 성공으로 답함
     - SoftAP·P2P: 거부
   - 스캔 결과는 0개
   - `get_status`가 SDK에 주는 모양
     - 공유기 연결 전, 무선 끔, wifi_quiet → `DISCONNECTED`
       - SDK는 연결 재시도 타이머로 다시 확인함 (`iot_main.c` `_check_network_status` → 재시도)
     - 공유기엔 붙었지만 설정 모드 AP 중이거나 시각이 확정이 아님 → `CONNECTED` + IP `NOT_ASSIGNED`
       - SDK는 `IOT_ERROR_CONN_STA_DHCP_FAIL`로 보고 접속하지 않은 채 다시 시도함
     - 실제 이유는 `aq_st_port_last_reason()`에 있음 (`time_estimated` 등)
2. **시각**
   - 우리 시계(허브 또는 화면 [시각 설정])가 확정일 때만 접속함
   - 모름·추정(저장해 둔 마지막 시각)·빌드 날짜보다 앞이면 접속하지 않음
   - SDK가 서버 시각으로 맞추려 하면(easysetup·capability) 바꾸지 않고 차이만 기록함
   - SNTP는 파일을 통째로 바꿔서 막음
     - SDK 줄을 고치지 않는 가장 작은 방법
     - 부르는 곳은 `iot_main.c` 한 곳뿐 (시계가 `FIRMWARE_BUILD_EPOCH`보다 앞일 때)
3. **NVS**
   - 이름공간은 `aqst`
   - 지우기는 키 하나씩(`nvs_erase_key`)만 함
   - 항목별 처리 (`aq_st_fs_policy_of`)

     | 처리 | 항목 |
     |---|---|
     | 그대로 | 연결 상태, SSID, BSSID, 서버 주소·포트, 이름표, MiscInfo |
     | AES-GCM으로 감쌈 | `DeviceID`, 모르는 이름 |
     | 저장 안 함 | `IotAPPASS` (Wi-Fi 비밀번호. 우리 설정이 주인이고 SDK는 Wi-Fi에 붙지 않음) |
     | 저장 금지 | 개인키·공개키·인증서·시리얼 (매번 `st_conn_init`의 device_info로 넘김) |

   - 감싸기 훅이 없으면 감쌀 항목은 쓰기를 거부함 → 평문으로 떨어지지 않음
   - 크기 (추정): 항목 11개, 문자열 길이 합 약 250B → NVS 항목(32B) 약 30개 ≈ 1KB
     - nvs 칸 20KB는 5쪽 × 126항목이고 1쪽은 옮기기용 → 약 500항목
     - 지금 우리 것은 aqcfg 약 450B 등 약 30항목 → 넉넉함
4. **재부팅**
   - SDK의 `iot_bsp_system_reboot`·`poweroff`는 요청만 함
   - SDK 태스크에서 불렸으면 재부팅까지 그 자리에서 기다림 (원본처럼 돌아오지 않음)
   - loop에서 불렸으면 바로 돌아오고, 다음 loop에서 처리함 (loop WDT를 피하려고)
   - loop는 `reboot()`를 부름: 설정·점검 기록·시각 저장 뒤 재시작

## 남은 것 (이 폴더 밖)
- BLE 끄기는 장비 UI 세션 담당 (`stdk_aq_config.h`의 `EASYSETUP_BLE`·`library.json`의 BLE 줄)
  - `nvs_flash_erase`를 부르는 SDK 코드는 `iot_bsp_ble_esp32.c` 하나뿐 (459행)
  - BLE를 끄면 이 파일도 빠져야 함
  - 확인 방법: 링크 맵 `--cref`에서 `nvs_flash_erase`를 부르는 곳
- Arduino 자체도 부팅 때 NVS 칸이 꽉 찼거나 형식이 바뀌었으면 칸 전체를 지우고 다시 만듦 (`esp32-hal-misc.c:249` `initArduino`, `esp_partition_erase_range`)
  - SDK와 무관한 기존 동작. SDK 항목(약 1KB)이 칸을 채우지 않게 하는 것이 중요
