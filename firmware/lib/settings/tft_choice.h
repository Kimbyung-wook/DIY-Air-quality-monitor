// 화면 칩·색 반전 설정 (tft_panel·tft_invert, 0.4.2 사용자 2026-12-27)의 확인·되돌리기 규칙. 하드웨어 무관 (native 시험)
//
// 바꾸면 재부팅해서 적용. 화면이 안 보이는 값을 골라도 스스로 돌아오게:
//   요청 tftRequest → tft_try 1 (되돌릴 값 tft_prev_*에 지금 값) → 저장·재부팅
//   부팅 tftBoot: 1 → 2 (시도 중, 저장) 후 kTftConfirmMs 안에 [유지] (tftConfirm → 0) 없으면 tftRevert → 저장·재부팅
//                 2 → 이미 한 번 켜 봤는데 확인 없이 다시 켜짐 (전원 끊김·리셋) → 바로 되돌림 (화면 켜기 전)
//   시리얼 "tft auto"·tftResetAuto: 둘 다 자동, 확인 상태 없음
// 값 번호는 config.h kTftAuto·kTftIli9341·kTftSt7789 / kTftInvertOff·kTftInvertOn.
// 빌드 강제값(AQ_TFT_FORCE_*·AQ_TFT_INVERT_FLIP)이 있으면 설정은 저장만 되고 화면에는 안 씀 (lgfx_config.h)
#pragma once

#include <stdint.h>

#include "config.h"

namespace cfg {

constexpr uint32_t kTftConfirmMs = 30000;

enum class TftBoot : uint8_t {
  Normal,    // 확인할 것 없음
  Trying,    // 새 값으로 처음 켬: 확인 창 시작 (c 바뀜 → 저장)
  Reverted,  // 확인 없이 다시 켜짐 → 되돌린 값으로 켬 (c 바뀜 → 저장)
};

// 부팅 때 (화면 켜기 전) 한 번. Normal 외에는 *c가 바뀜 → 바로 저장할 것
TftBoot tftBoot(Config* c);
// 바꿈 요청: 범위 밖이거나 지금 값과 같으면 false (아무것도 안 바꿈). 확인 대기 중이면 되돌릴 값은 처음 값 그대로
bool tftRequest(Config* c, int panel, int invert);
// [유지]: 확인 끝 (지금 값을 그대로 씀)
void tftConfirm(Config* c);
// 되돌림 (확인 시간 초과): 되돌릴 값으로, 확인 상태 없음
void tftRevert(Config* c);
// 둘 다 자동 (시리얼 "tft auto"). 바뀌면 true
bool tftResetAuto(Config* c);
// 확인 창 남은 초 (올림, 0 = 끝남). started_ms = 창 시작 millis
uint32_t tftConfirmLeftS(uint32_t started_ms, uint32_t now_ms);

}  // namespace cfg
