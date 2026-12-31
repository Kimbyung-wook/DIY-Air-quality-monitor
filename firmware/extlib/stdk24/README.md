# stdk24 — SmartThings Device SDK 2.4.2 일부 (실험 전용, 브랜치 exp/st-sdk24)

- 출처: https://github.com/SmartThingsCommunity/st-device-sdk-c 커밋 4f713f9a7f4ee3ed9381df4fdf1012aba0a9d027 (2026-11-05, 2.4.2), Apache-2.0 (`LICENSE`)
- `src/` = 원본 `src/`에서 ESP32·FreeRTOS·mbedTLS·BLE 온보딩에 쓰는 것만 그대로 복사 (수정 없음). `deps/`·다른 BSP·CMake 파일은 뺌
  - mbedTLS·libsodium·cJSON·tinycbor 본체는 Arduino 2.0.17(IDF 4.4.7)에 미리 빌드된 `libmbed*.a`·`liblibsodium.a`·`libjson.a`·`libcbor.a`를 씀
- `port_aq/` = 우리가 더한 것
  - `iot_bsp_custom.h`·`stdk_aq_config.h`: IDF sdkconfig 대신 `CONFIG_STDK_*` 정의 (값은 ref `apps/esp32/switch_example/sdkconfig.esp32`). `AQ_ST_LEAN=1`이면 INFO 로그·RAM 로그 파일·오프라인 진단 끔
  - `cbor_shim/`: Arduino에 빠진 tinycbor 0.5.4 헤더 (SDK `deps/cbor/tinycbor`, MIT, `cbor_shim/tinycbor/src/LICENSE`)
- 쓰는 곳: `env:esp32_st24`·`esp32_st24_lean`만 (`lib_extra_dirs = extlib`). 다른 env·native 시험은 이 폴더를 보지 않음
- 측정 결과: `docs/measurements/2026-12-28-st-sdk24-capacity.md`
