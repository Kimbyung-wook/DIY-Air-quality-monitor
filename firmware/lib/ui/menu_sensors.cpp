// 메뉴 상태 머신: 센서 쪽 화면 누름 (센서 값·I2C·출처·무시·센서 기능·경고 기준·보정·측정 설정·CO2 보정·고도)
#include "menu.h"

namespace ui {

// 전압 두 줄만 눌림 → 전압 그래프
Action Menu::tapSensors(int x, int y) {
  if (y < layout::kListTop) return Action();
  for (int i = 0; i < layout::kVoltRows; ++i) {
    if (!layout::voltRow(i, content_h_).contains(x, y - layout::kListTop + scroll_)) continue;
    const int keep = scroll_;
    volt_channel_ = i;
    go(Page::VoltageGraph);
    sensors_scroll_ = keep;
    break;
  }
  return Action();
}

Action Menu::tapI2c(int x, int y) {
  Action a;
  if (layout::kRescan.contains(x, y)) a.type = ActionType::RunI2cScan;
  // 속도 [25][50][100] kHz (사용자 2026-12-26): 바로 적용·저장. 같은 값이면 아무것도 안 함
  for (int i = 0; i < kI2cKhzCount; ++i) {
    if (!layout::i2cSpeedButton(i).contains(x, y) || settings_.i2c_khz == kI2cKhzChoices[i]) continue;
    settings_.i2c_khz = kI2cKhzChoices[i];
    a.type = ActionType::SettingsChanged;
  }
  return a;
}

// REQ-SEN-03: 줄을 누르면 바로 저장
Action Menu::tapTempSource(int x, int y) {
  Action a;
  for (int m = 0; m < kTempModeCount; ++m) {
    if (!layout::tempModeRow(m).contains(x, y)) continue;
    if (settings_.temp_source_mode != m) {
      settings_.temp_source_mode = static_cast<uint8_t>(m);
      a.type = ActionType::SettingsChanged;
    }
    break;
  }
  return a;
}

// 줄을 누르면 사용 ↔ 무시, 바로 적용·저장
Action Menu::tapIgnore(int x, int y) {
  Action a;
  for (int i = 0; i < kIgnoreRows; ++i) {
    if (!layout::ignoreRow(i).contains(x, y)) continue;
    settings_.ignore_mask ^= kIgnoreRowBit[i];
    a.type = ActionType::SettingsChanged;
    break;
  }
  return a;
}

// 응답 없는 센서의 줄은 흐리게, 누름 무시
Action Menu::tapSensorFn(int x, int y) {
  for (int i = 0; i < kFnRowCount; ++i) {
    const FnRow r = static_cast<FnRow>(i);
    if (!layout::fnRow(i).contains(x, y)) continue;
    if (fnRowEnabled(fn_, r)) go(fnPage(r));
    break;
  }
  return Action();
}

// SCD41 측정 간격 (0 = 기본 30초, 1 = 5초)·자동 보정 (0 = 켬, 1 = 끔): 줄을 누르면 바로 저장
Action Menu::tapFnChoice(int x, int y) {
  Action a;
  for (int i = 0; i < 2; ++i) {
    if (!layout::fnChoiceRow(i).contains(x, y)) continue;
    bool& field = page_ == Page::FnInterval ? settings_.scd41_fast : settings_.scd41_asc;
    const bool want = page_ == Page::FnInterval ? i == 1 : i == 0;
    if (field != want) {
      field = want;
      a.type = ActionType::SettingsChanged;
    }
    break;
  }
  return a;
}

bool Menu::setFunctions(const sensors::FunctionsView& v) {
  bool changed = v.sen68_present != fn_.sen68_present || v.sht45_present != fn_.sht45_present ||
                 v.scd41_present != fn_.scd41_present || v.status.action != fn_.status.action ||
                 v.status.state != fn_.status.state || v.fan != fn_.fan;
  for (int i = 0; i < sensors::kActionCount; ++i) changed = changed || v.available[i] != fn_.available[i];
  fn_ = v;
  // 진행 중에는 메인으로 돌아가지 않고, 끝난 뒤 결과를 볼 시간을 둠
  if (isFnPage(page_) && v.status.state == sensors::ActionState::Running) last_input_ms_ = now_ms_;
  return changed && (page_ == Page::SensorFn || isFnPage(page_));
}

Action Menu::tapThresholds(int x, int y) {
  for (int r = 0; r < kThresholdRows; ++r) {
    if (!layout::thresholdRow(r).contains(x, y)) continue;
    thr_item_ = thresholdRowItem(r);
    thr_edit_ = settings_.thr[thr_item_];
    thr_box_ = 0;
    thr_err_ = ThresholdError::None;
    go(Page::ThrEdit);
    break;
  }
  return Action();
}

Action Menu::onThrEditTap(int x, int y) {
  Action a;
  for (int i = 0; i < 4; ++i) {
    if (!layout::condButton(i).contains(x, y)) continue;
    const Cond c = static_cast<Cond>(i);
    if (c != thr_edit_.cond) {
      thr_edit_ = changeCond(thr_item_, thr_edit_, c);
      thr_box_ = 0;
      thr_err_ = ThresholdError::None;
    }
    return a;
  }
  const bool range = isRangeCond(thr_edit_.cond);
  for (int b = 0; b < 4; ++b) {
    if (!range && (b % 2 == 1)) continue;
    if (layout::thresholdBox(b, range).contains(x, y)) {
      thr_box_ = b;
      return a;
    }
  }
  if (layout::kThrDefault.contains(x, y)) {
    thr_edit_ = defaultThreshold(thr_item_);
    thr_box_ = 0;
    thr_err_ = ThresholdError::None;
  } else if (layout::kThrSave.contains(x, y)) {
    thr_err_ = validateThreshold(thr_item_, thr_edit_);
    if (thr_err_ == ThresholdError::None) {
      settings_.thr[thr_item_] = thr_edit_;
      a.type = ActionType::SettingsChanged;
      go(Page::Thresholds);
    }
  } else {
    return onAdjust(x, y, 1);
  }
  return a;
}

Action Menu::tapOffsets(int x, int y) {
  if (y < layout::kMenuTop) return Action();
  for (int i = 0; i < kOffsetItems; ++i) {
    if (!layout::offsetRow(i).contains(x, y + scroll_)) continue;
    offsets_scroll_ = scroll_;
    off_item_ = i;
    off_edit_ = offsets_.v[i];
    go(Page::OffsetEdit);
    break;
  }
  return Action();
}

// 저장 방식은 경고 기준 편집과 같음
Action Menu::tapOffsetEdit(int x, int y) {
  Action a;
  if (layout::kThrDefault.contains(x, y)) {
    off_edit_ = 0.0f;
  } else if (layout::kThrSave.contains(x, y)) {
    offsets_.v[off_item_] = off_edit_;
    a.type = ActionType::OffsetsChanged;
    go(Page::Offsets);
    scroll_ = offsets_scroll_;
  } else {
    return onAdjust(x, y, 1);
  }
  return a;
}

// 줄을 누르면 다음 값, 바로 저장. 고정 줄은 누름 없음, 전압 기준은 −/+만
Action Menu::tapTuning(int x, int y) {
  Action a;
  if (y < layout::kMenuTop) return a;
  for (int i = 0; i < kTuneRows; ++i) {
    if (!layout::tuneRow(i).contains(x, y + scroll_)) continue;
    const TuneRow r = static_cast<TuneRow>(i);
    if (tuneFixed(r)) break;
    if (tuneStepper(r)) return onAdjust(x, y, 1);
    if (r == TuneRow::Scd41Interval) settings_.scd41_fast = !settings_.scd41_fast;
    else if (r == TuneRow::Scd41Recover) tuning_.scd41_recover = !tuning_.scd41_recover;
    else tuning_.*tuneField(r) = nextChoice(r, tuning_.*tuneField(r));
    a.type = ActionType::TuningChanged;
    break;
  }
  return a;
}

Action Menu::tapCo2Set(int x, int y) {
  if (layout::kFooterLeft.contains(x, y)) go(Page::Menu);
  else if (layout::kFooterRight.contains(x, y)) go(Page::Co2Confirm);
  else return onAdjust(x, y, 1);
  return Action();
}

Action Menu::tapCo2Confirm(int x, int y) {
  if (layout::kConfirmCancel.contains(x, y)) go(Page::Menu);
  // [실행]은 탭으로 실행 안 함 (2초 누름만)
  return Action();
}

Action Menu::tapAltitude(int x, int y) {
  Action a;
  if (layout::kFooterLeft.contains(x, y)) {
    go(Page::Menu);  // 취소: 저장 안 함
  } else if (layout::kFooterRight.contains(x, y)) {
    settings_.altitude_m = altitude_edit_;
    a.type = ActionType::SettingsChanged;
    go(Page::Menu);
  } else {
    return onAdjust(x, y, 1);
  }
  return a;
}

}  // namespace ui
