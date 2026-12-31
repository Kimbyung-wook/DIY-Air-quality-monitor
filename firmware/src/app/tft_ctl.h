// 화면 칩·색 반전 설정 (0.4.2 사용자 2026-12-27): 바꾸면 재부팅해서 적용, 첫 부팅 30초 안에 [유지]가 없으면 되돌리고 재부팅.
// 규칙·상태는 lib/settings/tft_choice.h (native 시험). 여기는 저장·재부팅·시간 재기. 화면(확인 창 그리기·[유지] 버튼)은 fw-ui.
//   메뉴 [재부팅해서 적용]  → app::tftRequestChange(panel, invert)   (값 번호 cfg::kTftAuto·kTftIli9341·kTftSt7789 /
//                                                                     cfg::kTftAuto·kTftInvertOff·kTftInvertOn)
//   확인 창 표시 여부·남은 초 → app::tftConfirmWaiting()·app::tftConfirmLeftS(millis())
//   [유지]                  → app::tftConfirm()
//   시리얼 "tft auto"       → 둘 다 자동으로 저장하고 재부팅 (main pollSerial)
// 빌드 강제값이 있으면 (build_flags에 AQ_TFT_FORCE_ST7789·AQ_TFT_FORCE_ILI9341 / AQ_TFT_INVERT_FLIP=1, 제품 env에는 없음) 그 항목 설정은
// 저장만 되고 화면에 안 씀 → 메뉴는 tftPanelLocked()·tftInvertLocked()로 '빌드 고정' 표시
#pragma once

#include <stdint.h>

namespace app {

class SettingsCtl;

// setup 끝에서 한 번 (설정을 읽은 뒤). reboot = 설정 저장 뒤 다시 시작하는 함수 (main reboot)
void tftBegin(SettingsCtl* settings, void (*reboot)(), uint32_t now_ms);
// 저장 + 재부팅. 범위 밖이거나 지금 값과 같으면 아무것도 안 함 (false)
bool tftRequestChange(int panel, int invert);
// 새 값으로 처음 켠 뒤 확인을 기다리는 중
bool tftConfirmWaiting();
// 확인 창 남은 초 (올림, 0 = 기다리지 않음)
uint32_t tftConfirmLeftS(uint32_t now_ms);
// [유지]
void tftConfirm();
// loop마다: 확인 시간이 지나면 되돌리고 재부팅
void tftPoll(uint32_t now_ms);
// 시리얼 "tft auto": 둘 다 자동으로 저장하고 재부팅
void tftResetAuto();
bool tftPanelLocked();
bool tftInvertLocked();

}  // namespace app
