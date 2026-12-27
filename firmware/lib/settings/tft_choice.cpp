#include "tft_choice.h"

namespace cfg {

namespace {
bool valid(int v) { return v >= kTftChoiceRange.min && v <= kTftChoiceRange.max; }
}  // namespace

TftBoot tftBoot(Config* c) {
  if (c->tft_try == 1) {
    c->tft_try = 2;
    return TftBoot::Trying;
  }
  if (c->tft_try == 2) {
    tftRevert(c);
    return TftBoot::Reverted;
  }
  return TftBoot::Normal;
}

bool tftRequest(Config* c, int panel, int invert) {
  if (!valid(panel) || !valid(invert)) return false;
  if (panel == c->tft_panel && invert == c->tft_invert) return false;
  if (c->tft_try == 0) {  // 확인 대기 중(2)이면 되돌릴 값은 확인된 처음 값 그대로
    c->tft_prev_panel = c->tft_panel;
    c->tft_prev_invert = c->tft_invert;
  }
  c->tft_panel = panel;
  c->tft_invert = invert;
  c->tft_try = 1;
  return true;
}

void tftConfirm(Config* c) { c->tft_try = 0; }

void tftRevert(Config* c) {
  c->tft_panel = valid(c->tft_prev_panel) ? c->tft_prev_panel : kTftAuto;
  c->tft_invert = valid(c->tft_prev_invert) ? c->tft_prev_invert : kTftAuto;
  c->tft_try = 0;
}

bool tftResetAuto(Config* c) {
  const bool changed = c->tft_panel != kTftAuto || c->tft_invert != kTftAuto || c->tft_try != 0;
  c->tft_panel = c->tft_invert = kTftAuto;
  c->tft_prev_panel = c->tft_prev_invert = kTftAuto;
  c->tft_try = 0;
  return changed;
}

uint32_t tftConfirmLeftS(uint32_t started_ms, uint32_t now_ms) {
  const uint32_t gone = now_ms - started_ms;
  if (gone >= kTftConfirmMs) return 0;
  return (kTftConfirmMs - gone + 999) / 1000;
}

}  // namespace cfg
