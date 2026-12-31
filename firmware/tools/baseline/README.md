# 리팩토링 기준값 (0단계, 기준 커밋 2891528 = 펌웨어 0.5.1)

리팩토링(`docs/refactoring-plan.md`)의 전후를 명령으로 비교하는 기준. 동작을 바꾸지 않는 리팩토링이면 아래가 그대로여야 함.

## 비교 명령 (firmware/에서)

| 무엇 | 명령 | 기준 |
|---|---|---|
| PC 시험 | `pio test -e native` | 629개 통과 (시험 모음 26개) |
| API 응답 | `pio test -e native -f test_api` | GET 7가지 응답 전체가 `test/test_api/golden/*.txt`와 같음 (`test_golden_get_responses`) |
| 화면 검사 | `pio test -e render` | 14개 통과 |
| 화면 그림 | `pio test -e render` 뒤 `python tools/render_compare.py` | 229장 픽셀이 `render.json`과 같음 |
| 코드 크기·의존 | `python tools/code_check.py` | `code_check.json`보다 나빠지지 않음 (`--list`로 목록) |
| 제품 빌드 | `pio run -e esp32_ota` (0단계 때 이름 `esp32_st24_nobt_ota`) | 아래 표, 플래시 +0.5%p 이내 |

- 기준을 바꾸는 경우: 화면·응답을 일부러 바꿨을 때만 `render_compare.py --update`, `AQ_GOLDEN_WRITE=1 pio test -e native -f test_api`, 줄 수가 줄었을 때 `code_check.py --update`
- API 응답 예시는 native 빌드 기준 (직결 설정 항목 없음). 제품 빌드의 응답은 기기에서 확인

## 제품 빌드 (`esp32_st24_nobt_ota`, 2891528)

| 항목 | 값 |
|---|---|
| 플래시 (앱) | 1,607,841 B / 1,835,008 B = 87.6% |
| firmware.bin | 1,614,416 B |
| RAM (정적) | 76,700 B / 327,680 B = 23.4% |
| `.flash.text` | 1,126,195 |
| `.flash.rodata` | 365,048 |
| `.iram0.text` | 83,735 (+ `.iram0.vectors` 1,027) |
| `.dram0.data` | 31,836 |
| `.dram0.bss` | 44,864 |

## 코드 크기 (`code_check.json`, src·lib, bring-up·생성 파일 제외)

- 500줄 넘는 파일 7개 (최대 `main.cpp` 1,154줄)
- 60줄 넘는 함수 26개, 100줄 넘는 함수 9개 (최대 `Menu::onTap` 414줄)
- 거꾸로 된 include 2개 (`lib/st_port/st_port.cpp`의 FreeRTOS, `#if defined(ARDUINO)` 안)
