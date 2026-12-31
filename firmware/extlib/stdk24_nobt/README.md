# stdk24_nobt — SmartThings Device SDK 2.4.2, 블루투스 뺀 판 (실험 전용, 브랜치 exp/st-sdk24)

- 소스는 `../stdk24/src` 그대로 (복사 안 함). 빠진 것: `easysetup/ble/*`, `easysetup/discovery/advertiser/*`, `port/bsp/esp32/iot_bsp_ble_esp32.c` (SoftAP·HTTP easysetup은 원래 안 넣음)
- 설정: `AQ_ST_NOBT=1` → `stdk_aq_config.h`에서 EASYSETUP_BLE·DISCOVERY_ADVERTISER·오프라인 진단·INFO/WARN 로그·RAM 로그 파일 끔 (오류 로그만). 전송 제한 검사(PUBLISH_RATE_LIMIT 50)는 켬
- `stub/iot_easysetup_nobt.c`: SDK 코어가 찾는 easysetup 함수 2개 (정리 함수는 할 일 없음, 오프라인 진단은 "지원 안 함" 오류 로그만)
- 등록: PC 도구 (SDK `tools/manual_onboarding`) → 기기는 `st_device_init()` (src/st/st_direct.cpp). 등록 값 없이 `st_conn_init()`을 부르면 SDK가 PROV_SLEEP로 멈춤 (등록 안 됨)
- TLS: SDK 그대로 `MBEDTLS_SSL_VERIFY_REQUIRED` + 호스트 이름 확인 + 내장 루트 CA (끄지 않음)
- 쓰는 곳: `env:esp32_st24_nobt`만 (`lib_ignore = stdk24`)
