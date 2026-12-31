// 메뉴 상태 머신: 숫자 −/+ (탭·누르고 있기). 화면마다 어느 값을 얼마씩, 어디까지 바꾸는지
#include "menu.h"

#include <math.h>

#include <initializer_list>

#include "menu_util.h"

namespace ui {

namespace {

int stepped(int v, int dir, const NumberRange& r, int mult) { return clampi(v + dir * r.step * mult, r.min, r.max); }

float* boxValue(Threshold& t, int box) { return box < 2 ? &t.warn[box] : &t.danger[box - 2]; }

// 바로 저장되는 설정 화면(화면·취침 모드)의 −/+ 한 줄
struct Stepper {
  const Rect* minus;
  const Rect* plus;
  int Settings::*field;
  const NumberRange* range;
  bool needs_brightness;  // 백라이트 PWM이 없으면 막음 (setBrightnessAdjustable)
  bool wrap;              // 끝에서 반대쪽으로 돌아감 (시각: 23:50 → 00:00)
  int fast;               // 빠른 반복(onTouch mult > 1) 때 몇 칸씩
};

constexpr Stepper kDisplaySteppers[] = {
    {&layout::kBrightMinus, &layout::kBrightPlus, &Settings::brightness_pct, &kBrightnessRange, true, false, 10},
    {&layout::kTimeoutMinus, &layout::kTimeoutPlus, &Settings::screen_timeout_s, &kTimeoutRange, false, false, 10},
    {&layout::kMenuTimeoutMinus, &layout::kMenuTimeoutPlus, &Settings::menu_timeout_s, &kMenuTimeoutRange, false, false, 10},
};

constexpr Stepper kSleepSteppers[] = {
    // 시각은 빠르게 = 1시간씩 (10분 × 6)
    {&layout::kSleepStartMinus, &layout::kSleepStartPlus, &Settings::sleep_start_min, &kSleepTimeRange, false, true, 6},
    {&layout::kSleepEndMinus, &layout::kSleepEndPlus, &Settings::sleep_end_min, &kSleepTimeRange, false, true, 6},
    {&layout::kSleepBrMinus, &layout::kSleepBrPlus, &Settings::sleep_brightness_pct, &kSleepBrightnessRange, true, false, 10},
};

constexpr Stepper kFanSteppers[] = {  // 0 = 끔. 범위가 0~30이라 빠른 반복도 한 칸씩
    {&layout::kFanDaysMinus, &layout::kFanDaysPlus, &Settings::fan_clean_days, &kFanCleanDaysRange, false, false, 1},
};

// 표에서 (x, y)의 −/+를 찾아 값을 바꾼다. 값이 바뀌면 true
bool applySteppers(const Stepper* table, int n, Settings& s, bool brightness_ok, int x, int y, int mult) {
  for (int i = 0; i < n; ++i) {
    const Stepper& st = table[i];
    if (st.needs_brightness && !brightness_ok) continue;
    const int dir = st.minus->contains(x, y) ? -1 : (st.plus->contains(x, y) ? 1 : 0);
    if (dir == 0) continue;
    const NumberRange& r = *st.range;
    int& target = s.*st.field;
    const int m = mult > 1 ? st.fast : 1;
    int v;
    if (st.wrap) {
      const int span = r.max - r.min + r.step;  // 시각: 1440
      v = ((target - r.min + dir * r.step * m) % span + span) % span + r.min;
    } else {
      v = stepped(target, dir, r, m);
    }
    if (v == target) return false;
    target = v;
    return true;
  }
  return false;
}

template <int N>
bool applySteppers(const Stepper (&table)[N], Settings& s, bool brightness_ok, int x, int y, int mult) {
  return applySteppers(table, N, s, brightness_ok, x, y, mult);
}

}  // namespace

Action Menu::onAdjust(int x, int y, int mult) {
  Action a;
  switch (page_) {
    case Page::Display:  // 화면 설정은 바로 저장
      if (applySteppers(kDisplaySteppers, settings_, brightness_adjustable_, x, y, mult)) a.type = ActionType::SettingsChanged;
      break;
    case Page::Sleep:
      if (applySteppers(kSleepSteppers, settings_, brightness_adjustable_, x, y, mult)) a.type = ActionType::SettingsChanged;
      break;
    case Page::FnFanClean:
      if (applySteppers(kFanSteppers, settings_, true, x, y, mult)) a.type = ActionType::SettingsChanged;
      break;
    case Page::Co2Set:
      if (layout::kBigMinus.contains(x, y)) frc_ppm_ = stepped(frc_ppm_, -1, kFrcRange, mult);
      else if (layout::kBigPlus.contains(x, y)) frc_ppm_ = stepped(frc_ppm_, 1, kFrcRange, mult);
      break;
    case Page::Altitude:
      if (layout::kBigMinus.contains(x, y)) altitude_edit_ = stepped(altitude_edit_, -1, kAltitudeRange, mult);
      else if (layout::kBigPlus.contains(x, y)) altitude_edit_ = stepped(altitude_edit_, 1, kAltitudeRange, mult);
      break;
    case Page::Clock:
      for (int i = 0; i < kClockFieldCount; ++i) {
        const int dir = layout::clockMinus(i).contains(x, y) ? -1 : (layout::clockPlus(i).contains(x, y) ? 1 : 0);
        if (dir == 0) continue;
        const ClockField f = static_cast<ClockField>(i);
        clock_edit_ = stepClock(clock_edit_, f, dir * (f == ClockField::Minute ? mult : 1));  // 빠른 반복은 분만 10칸씩
        break;
      }
      break;
    case Page::EventLogView: {  // 한 쪽씩, 빠른 반복은 10쪽씩 (기록이 많을 때)
      const int dir = layout::kLogPageUp.contains(x, y) ? -1 : (layout::kLogPageDown.contains(x, y) ? 1 : 0);
      if (dir == 0) break;
      scroll_ += dir * mult * layout::kLogPageRows * layout::kLogRowH;
      moveLogWindow();
      break;
    }
    case Page::Tuning:
      if (y < layout::kMenuTop) break;
      for (TuneRow r : {TuneRow::V5Low, TuneRow::V33Low, TuneRow::V33High}) {
        const int i = static_cast<int>(r), cy = y + scroll_;
        const int dir = layout::tuneMinus(i).contains(x, cy) ? -1 : (layout::tunePlus(i).contains(x, cy) ? 1 : 0);
        if (dir != 0 && stepVoltLimit(tuning_, r, dir, mult > 1 ? kVoltLimitFast : 1)) a.type = ActionType::TuningChanged;
      }
      break;
    case Page::OffsetEdit:  // 빠른 반복은 10칸씩 (전압 10mV)
      if (layout::kOffsetMinus.contains(x, y)) off_edit_ = stepOffset(off_item_, off_edit_, -1, mult);
      else if (layout::kOffsetPlus.contains(x, y)) off_edit_ = stepOffset(off_item_, off_edit_, 1, mult);
      break;
    case Page::ThrEdit:
      if (layout::kThrMinus.contains(x, y)) adjustThreshold(-1, mult);
      else if (layout::kThrPlus.contains(x, y)) adjustThreshold(1, mult);
      break;
    default:
      break;
  }
  return a;
}

void Menu::adjustThreshold(int dir, int mult) {
  const ThresholdSpec& sp = thresholdSpec(thr_item_);
  float* v = boxValue(thr_edit_, thr_box_);
  float nv = roundf((*v + dir * sp.step * mult) * 10.0f) / 10.0f;
  if (nv < sp.min) nv = sp.min;
  if (nv > sp.max) nv = sp.max;
  *v = nv;
  thr_err_ = ThresholdError::None;
}

}  // namespace ui
