// 메뉴 상태 머신: 통신(Wi-Fi·허브·직결)·화면·기타(시각·점검 기록·원격 제어·화면 칩) 화면 누름
#include "menu.h"

#include "menu_util.h"

namespace ui {

Action Menu::tapWifi(int x, int y) {
  Action a;
  if (wifi_setup_active_) {
    a.type = layout::kApStop.contains(x, y) ? ActionType::WifiSetupStop : ActionType::WifiShowSecret;
  } else if (layout::kWifiToggle.contains(x, y)) {  // Wi-Fi 켬/끔 (B11): 탭, 바로 저장
    settings_.wifi_enabled = !settings_.wifi_enabled;
    a.type = ActionType::SettingsChanged;
  } else if (settings_.wifi_enabled && layout::kWifiReconnect.contains(x, y)) {  // 끔이면 [다시 연결] 없음
    a.type = ActionType::WifiReconnect;
  }
  return a;
}

Action Menu::tapToken(int x, int y) {
  Action a;
  if (layout::kHubToggle.contains(x, y)) {  // 허브 켬/끔 (B11): 탭, 바로 저장
    settings_.hub_enabled = !settings_.hub_enabled;
    a.type = ActionType::SettingsChanged;
  } else if (stMode() == kStModeAuto && layout::kTokenDirect.contains(x, y)) {
    push(Page::StDirect);
  }
  return a;
}

// 줄을 누르면 바로 저장
Action Menu::tapStMode(int x, int y) {
  Action a;
  for (int m = 0; m < kStModeCount; ++m) {
    if (!layout::stModeRow(m).contains(x, y) || settings_.st_mode == m) continue;
    settings_.st_mode = static_cast<uint8_t>(m);
    a.type = ActionType::SettingsChanged;
    break;
  }
  return a;
}

Action Menu::tapStDirect(int x, int y) {
  Action a;
  if (layout::kStToggle.contains(x, y)) {  // 직결 켬/끔: 탭, 바로 저장
    settings_.st_direct_enabled = !settings_.st_direct_enabled;
    if (!settings_.st_direct_enabled)
      st_lingering_ |= st_.direct == StDirect::Connected || st_.direct == StDirect::Connecting || st_.direct == StDirect::Paused;
    a.type = ActionType::SettingsChanged;
  } else if (stNeedsClock() && layout::kStClock.contains(x, y)) {
    startClockEdit();
    push(Page::Clock);
  }
  return a;
}

bool Menu::setStDirect(bool available, const st_mode::Status& v) {
  // 다시 시도까지 남은 초는 직결 상태 화면에서만 보임
  const bool changed = available != st_available_ || v.mode != st_.mode || v.path != st_.path || v.direct != st_.direct ||
                       v.time_error != st_.time_error ||
                       (page_ == Page::StDirect && v.retry_in_s != st_.retry_in_s);
  st_available_ = available;
  st_ = v;
  return changed;
}

Action Menu::tapDisplay(int x, int y) {
  Action a;
  if (layout::kAlwaysOnToggle.contains(x, y)) {
    settings_.always_on = !settings_.always_on;
    a.type = ActionType::SettingsChanged;
    return a;
  }
  if (layout::kFlipToggle.contains(x, y)) {  // main이 바로 돌리고, 손을 뗄 때까지 누름을 버림
    settings_.screen_flip = !settings_.screen_flip;
    a.type = ActionType::SettingsChanged;
    return a;
  }
  if (layout::kSleepEntry.contains(x, y)) {
    go(Page::Sleep);
    return a;
  }
  return onAdjust(x, y, 1);
}

Action Menu::tapSleep(int x, int y) {
  Action a;
  if (layout::kSleepToggle.contains(x, y)) {
    settings_.sleep_enabled = !settings_.sleep_enabled;
    a.type = ActionType::SettingsChanged;
    return a;
  }
  return onAdjust(x, y, 1);
}

// REQ-UI-41, DEC-UI-32: 바로 저장
Action Menu::tapMainLayout(int x, int y) {
  Action a;
  uint8_t mode = settings_.main_layout;
  if (layout::kLayoutAllBtn.contains(x, y)) mode = kLayoutAll;
  else if (layout::kLayoutSelBtn.contains(x, y)) mode = kLayoutSelect;
  if (mode != settings_.main_layout) {
    settings_.main_layout = mode;
    a.type = ActionType::SettingsChanged;
    return a;
  }
  if (settings_.main_layout != kLayoutSelect) return a;  // 전체 구성이면 줄 선택은 흐리게, 누름 무시
  for (int k = 0; k < kMainRows; ++k) {
    const int dir = layout::layoutRowPrev(k).contains(x, y) ? -1 : (layout::layoutRowNext(k).contains(x, y) ? 1 : 0);
    if (dir == 0) continue;
    settings_.main_rows[k] = static_cast<uint8_t>(cycleRowItem(settings_.main_rows[k], dir));
    a.type = ActionType::SettingsChanged;
    return a;
  }
  return a;
}

Action Menu::tapTouchCal(int x, int y) {
  Action a;
  if (layout::kTouchCalStart.contains(x, y)) a.type = ActionType::RunTouchCal;
  return a;
}

Action Menu::tapPanelChip(int x, int y) {
  for (int i = 0; i < kPanelChoices; ++i) {
    if (!panel_locked_ && layout::panelButton(i).contains(x, y)) panel_edit_.panel = static_cast<uint8_t>(i);
    if (!invert_locked_ && layout::invertButton(i).contains(x, y)) panel_edit_.invert = static_cast<uint8_t>(i);
  }
  return Action();
}

Action Menu::tapPanelConfirm(int x, int y) {
  Action a;
  if (layout::kPanelKeep.contains(x, y)) {
    a.type = ActionType::KeepPanel;
    panel_left_ = 0;
    go(Page::Main);
  }
  return a;
}

bool Menu::setPanelConfirm(int seconds_left) {
  if (seconds_left < 0) seconds_left = 0;
  const bool changed = seconds_left != panel_left_;
  panel_left_ = seconds_left;
  if (seconds_left > 0 && page_ != Page::PanelConfirm) {
    go(Page::PanelConfirm);
    return true;
  }
  if (seconds_left == 0 && page_ == Page::PanelConfirm) {
    go(Page::Main);
    return true;
  }
  return changed;
}

Action Menu::tapClock(int x, int y) {
  Action a;
  if (layout::kFooterLeft.contains(x, y)) {
    leave(Page::Menu);  // 취소: 시계 그대로
  } else if (layout::kFooterRight.contains(x, y)) {
    a.type = ActionType::SetClock;
    a.epoch = utcEpoch(clock_edit_, tz_offset_min_);
    leave(Page::Menu);
  } else {
    return onAdjust(x, y, 1);
  }
  return a;
}

void Menu::startClockEdit() {
  const uint32_t from = epoch_ != 0 ? epoch_ : log_last_epoch_;
  clock_edit_ = from != 0 ? clampClock(localDateTime(from, tz_offset_min_)) : LocalDateTime();
}

// [삭제]는 탭으로 실행 안 함 (2초 누름만)
Action Menu::tapEventLog(int x, int y) {
  Action a;
  if (logCanView() && layout::kLogOpen.contains(x, y)) {
    go(Page::EventLogView);
    log_req_.filter = LogFilter::All;
    log_req_.newest_first = true;
    reloadLog();
  } else if (log_state_ == LogState::Off) {
    if (logCanStart() && layout::kLogStart.contains(x, y)) a.type = ActionType::LogStart;
  } else if (layout::kLogPause.contains(x, y)) {
    a.type = log_state_ == LogState::Running ? ActionType::LogPause : ActionType::LogResume;
  } else if (layout::kLogStop.contains(x, y)) {
    a.type = ActionType::LogStop;
  }
  return a;
}

Action Menu::tapLogView(int x, int y) {
  for (int i = 0; i < kLogFilterCount; ++i)
    if (layout::kLogFilterBtn[i].contains(x, y)) {
      log_req_.filter = static_cast<LogFilter>(i);
      reloadLog();  // 같은 것을 다시 눌러도 새로 읽음
      return Action();
    }
  if (layout::kLogNewest.contains(x, y) || layout::kLogOldest.contains(x, y)) {
    log_req_.newest_first = layout::kLogNewest.contains(x, y);
    reloadLog();
    return Action();
  }
  return onAdjust(x, y, 1);
}

void Menu::reloadLog() {
  ++log_req_.generation;
  log_req_.offset = 0;
  log_total_ = 0;  // 새로 읽을 때까지 모름
  scroll_ = 0;
}

void Menu::moveLogWindow() {
  const int view = layout::kHeight - layout::kLogTop;
  const int content = static_cast<int>(log_total_) * layout::kLogRowH;
  scroll_ = clampi(scroll_, 0, content > view ? content - view : 0);
  // 보이는 줄 [first, last)와 바로 앞줄 하나(회차 경계 판정)가 읽은 쪽 안에 있으면 그대로
  const int total = static_cast<int>(log_total_);
  const int first = clampi(scroll_ / layout::kLogRowH - 1, 0, total);
  const int last = clampi((scroll_ + view + layout::kLogRowH - 1) / layout::kLogRowH, 0, total);
  const int off = static_cast<int>(log_req_.offset);
  if (first >= off && last <= off + kLogRowsMax) return;
  log_req_.offset = static_cast<uint32_t>(clampi((first + last - kLogRowsMax) / 2, 0, total > kLogRowsMax ? total - kLogRowsMax : 0));
}

bool Menu::setLogRows(const LogRows& r) {
  if (page_ != Page::EventLogView || r.generation != log_req_.generation || r.total == log_total_) return false;
  log_total_ = r.total;
  moveLogWindow();
  return true;
}

// 이미 정한 것과 같은 쪽이면 동작 없음
Action Menu::tapRemote(int x, int y) {
  Action a;
  if (layout::kRemoteDeny.contains(x, y) || layout::kRemoteAllow.contains(x, y)) {
    const bool on = layout::kRemoteAllow.contains(x, y);
    if (remote_chosen_ && on == remote_allowed_) return a;
    remote_allowed_ = on;
    remote_chosen_ = true;
    a.type = ActionType::RemoteChanged;
  } else if (remote_.n > 0 && layout::kRemoteStop.contains(x, y)) {
    a.type = ActionType::RemoteStop;
  }
  return a;
}

}  // namespace ui
