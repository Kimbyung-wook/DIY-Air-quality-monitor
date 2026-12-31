#include "menu.h"

#include <math.h>

#include <initializer_list>

namespace ui {

namespace {

using touch::EventType;

constexpr int kMenuCount = static_cast<int>(MenuItem::kCount);

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

int stepped(int v, int dir, const NumberRange& r, int mult) { return clampi(v + dir * r.step * mult, r.min, r.max); }

float* boxValue(Threshold& t, int box) { return box < 2 ? &t.warn[box] : &t.danger[box - 2]; }

// 메뉴 항목 → 화면 (순서는 상관없음). 열 때 할 일이 더 있는 항목은 Menu::openItem
struct ItemPage {
  MenuItem item;
  Page page;
};
constexpr ItemPage kItemPages[] = {
    {MenuItem::Wifi, Page::Wifi},
    {MenuItem::Token, Page::Token},
    {MenuItem::Display, Page::Display},
    {MenuItem::MainLayout, Page::MainLayout},
    {MenuItem::TouchCal, Page::TouchCal},
    {MenuItem::Thresholds, Page::Thresholds},
    {MenuItem::Offsets, Page::Offsets},
    {MenuItem::Co2Calibration, Page::Co2Set},
    {MenuItem::Altitude, Page::Altitude},
    {MenuItem::Clock, Page::Clock},
    {MenuItem::StMode, Page::StMode},
    {MenuItem::ApiToken, Page::ApiToken},
    {MenuItem::Sensors, Page::Sensors},
    {MenuItem::SensorFn, Page::SensorFn},
    {MenuItem::IgnoreValues, Page::IgnoreValues},
    {MenuItem::Tuning, Page::Tuning},
    {MenuItem::TempSource, Page::TempSource},
    {MenuItem::I2cScan, Page::I2cScan},
    {MenuItem::Remote, Page::Remote},
    {MenuItem::EventLog, Page::EventLog},
    {MenuItem::Info, Page::Info},
    {MenuItem::FontSizes, Page::FontSizes},
    {MenuItem::PanelChip, Page::PanelChip},
    {MenuItem::Reboot, Page::Reboot},
};
static_assert(sizeof kItemPages / sizeof kItemPages[0] == kMenuCount, "메뉴 항목마다 화면 하나");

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

Page parentOf(Page p) {
  if (isFnPage(p)) return Page::SensorFn;
  switch (p) {
    case Page::Main:
    case Page::Graph:
    case Page::Menu: return Page::Main;
    case Page::ThrEdit: return Page::Thresholds;
    case Page::OffsetEdit: return Page::Offsets;
    case Page::Sleep: return Page::Display;
    case Page::EventLogView: return Page::EventLog;
    case Page::VoltageGraph: return Page::Sensors;
    default: return Page::Menu;  // 메뉴의 하위 화면
  }
}

const char* menuLabel(MenuItem item) {
  switch (item) {
    case MenuItem::Wifi: return "Wi-Fi 연결";
    case MenuItem::Token: return "허브 연결";
    case MenuItem::Display: return "화면 (밝기·유지 시간)";
    case MenuItem::MainLayout: return "메인 화면 구성";
    case MenuItem::TouchCal: return "터치 보정";
    case MenuItem::Sensors: return "센서 값 확인";
    case MenuItem::Thresholds: return "경고 기준";
    case MenuItem::Offsets: return "보정";
    case MenuItem::Co2Calibration: return "CO2 보정";
    case MenuItem::Altitude: return "설치 고도";
    case MenuItem::TempSource: return "온습도 출처";
    case MenuItem::I2cScan: return "I2C 상태/설정";  // 옛 "I2C ID 스캔" (사용자 2026-12-26)
    case MenuItem::SensorFn: return "센서 기능";
    case MenuItem::IgnoreValues: return "센서 값 무시";
    case MenuItem::Tuning: return "측정 설정";
    case MenuItem::PanelChip: return "화면 칩";
    case MenuItem::Remote: return "원격 제어";
    case MenuItem::StMode: return "연결 방식";
    case MenuItem::ApiToken: return "API 토큰";
    case MenuItem::Clock: return "시각 설정";
    case MenuItem::EventLog: return "점검 기록";
    case MenuItem::Info: return "기기 정보 (전압·버전)";
    case MenuItem::FontSizes: return "글자 크기 보기";
    case MenuItem::Reboot: return "재부팅";
    default: return "?";
  }
}

const char* menuGroupLabel(int group) {
  static const char* const kNames[layout::kMenuGroupCount] = {"통신", "화면", "센서", "기타", "통신", "센서", "기타"};
  return (group >= 0 && group < layout::kMenuGroupCount) ? kNames[group] : "?";
}

int mainItemAt(const Settings& s, int x, int y, int page) {
  if (s.main_layout != kLayoutSelect) {
    for (int i = 0; i < kItemCount; ++i)
      if (layout::tileRect(i).contains(x, y)) return i;
    return -1;
  }
  // 선택 구성 (REQ-UI-41): 1행 온도·습도 타일 + 고른 항목 4줄
  if (layout::tileRect(kTemp).contains(x, y)) return kTemp;
  if (layout::tileRect(kRh).contains(x, y)) return kRh;
  for (int k = 0; k < kMainRows; ++k)
    if (layout::selectRowRect(k).contains(x, y)) return mainRowItem(s, page, k);  // 2쪽부터 나머지 항목 (B2)
  return -1;
}

void Menu::go(Page p) {
  page_ = p;
  scroll_ = 0;
  graph_offset_ = 0;
  drag_axis_ = kDragNone;
  back_to_main_ = false;
  glide_v_ = 0.0f;
  ret_n_ = 0;
}

void Menu::push(Page p) {
  const Return from{page_, back_to_main_};
  const int n = ret_n_;
  go(p);
  if (n >= kReturns) return;  // 안 생김 (가장 깊은 길 = 허브 연결 → 직결 상태 → 시각 설정)
  ret_[n] = from;
  ret_n_ = n + 1;
}

void Menu::leave(Page otherwise) {
  if (ret_n_ == 0) {
    go(otherwise);
    return;
  }
  const int n = ret_n_ - 1;
  go(ret_[n].page);
  back_to_main_ = ret_[n].to_main;
  ret_n_ = n;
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

const char* Menu::itemLabel(MenuItem item) const {
  if (item == MenuItem::Token && stMode() == kStModeDirect) return "스마트싱스 직결";
  if (item == MenuItem::Token && stMode() == kStModeAuto) return "스마트싱스 연결";
  return menuLabel(item);
}

const char* Menu::backLabel() const {
  if (ret_n_ > 0) return ret_[ret_n_ - 1].page == Page::StDirect ? "직결" : "연결";
  return back_to_main_ ? "메인" : "메뉴";
}

void Menu::clampScroll() {
  const int view = layout::kHeight - (page_ == Page::Offsets || page_ == Page::Tuning ? layout::kMenuTop : layout::kListTop);
  const int content = page_ == Page::FontSizes ? layout::kFontContentH
                      : page_ == Page::Offsets ? layout::kOffsetContentH
                      : page_ == Page::Tuning  ? layout::kTuneContentH
                                               : content_h_;  // 그 밖(센서 값)은 main이 알려 준 높이
  const int max = content > view ? content - view : 0;
  scroll_ = clampi(scroll_, 0, max);
  const int mview = layout::kHeight - layout::kMenuTop;
  const int mcontent = layout::menuContentH(menu_dev_, st_available_);
  menu_scroll_ = clampi(menu_scroll_, 0, mcontent > mview ? mcontent - mview : 0);
}

bool Menu::isHoldButton(int x, int y) const {
  if (isFnPage(page_)) return layout::kFnRun.contains(x, y) && fnCanRun(fn_, fnRowAction(fnRowOf(page_)));
  switch (page_) {
    case Page::Co2Confirm: return layout::kConfirmRun.contains(x, y);
    case Page::Token:  // 허브 끔이면 [허브 연결]은 막음 (B11)
      return layout::kTokenRegen.contains(x, y) || (settings_.hub_enabled && layout::kTokenPair.contains(x, y));
    case Page::ApiToken: return layout::kApiTokenRegen.contains(x, y);
    case Page::Info: return layout::kFactoryReset.contains(x, y);
    case Page::Reboot: return layout::kRebootRun.contains(x, y);
    case Page::Tuning: return y >= layout::kMenuTop && layout::kTuneReset.contains(x, y + scroll_);
    case Page::PanelChip: return panelCanApply() && layout::kPanelApply.contains(x, y);
    case Page::EventLog: return logCanErase() && layout::kLogErase.contains(x, y);
    case Page::Wifi: return !wifi_setup_active_ && layout::kWifiSetupMode.contains(x, y);
    default: return false;
  }
}

Action Menu::onTouch(const touch::Event& ev) {
  // 그래프 끌기는 Drag 사이에서만 이어짐. 다른 이벤트(뗌·탭 …)가 오면 끝 (방향은 아래 스와이프 판정에 씀)
  const int drag_axis = drag_axis_;
  if (ev.type != EventType::Drag) drag_axis_ = kDragNone;
  last_input_ms_ = now_ms_;  // 메인 복귀 시간은 마지막 입력부터 (B1)
  // 끌던 그래프를 떼면 (스와이프든 DragEnd든) 빠르기에 따라 관성 (B3)
  if (onGraphPage() && drag_axis == kDragTime &&
      (ev.type == EventType::SwipeLeft || ev.type == EventType::SwipeRight || ev.type == EventType::DragEnd)) {
    startGlide();
    return Action();
  }
  switch (ev.type) {
    case EventType::Tap: return onTap(ev.x, ev.y);
    case EventType::Repeat: return onAdjust(ev.x, ev.y, ev.repeat_count > kRepeatFastAfter ? 10 : 1);
    case EventType::LongPress: return onLongPress(ev.x, ev.y);
    case EventType::SwipeLeft:
    case EventType::SwipeRight:
      // 그래프는 끄는 동안 이미 손가락을 따라 움직였음 (DEC-UI-43). 끌기 없이 바로 튕긴 스와이프만 반 화면씩
      if (onGraphPage() && drag_axis == kDragNone) {  // 오른쪽으로 밀면 과거, 왼쪽은 최근 쪽
        const int step = viewPoints() / 2;
        graph_offset_ = clampi(graph_offset_ + (ev.type == EventType::SwipeRight ? step : -step), 0, graphMaxOffset());
      } else if (page_ == Page::Main) {  // 메인 쪽 넘기기 (B2): 왼쪽으로 밀면 다음 쪽, 끝에서 멈춤 (돌지 않음)
        const int n = mainPageCount(settings_), p = mainPage();
        main_page_ = clampi(p + (ev.type == EventType::SwipeLeft ? 1 : -1), 0, n - 1);
      }
      return Action();
    case EventType::SwipeUp:
    case EventType::SwipeDown:
      if (page_ == Page::Graph && drag_axis != kDragTime) {  // 위로 밀면 다음 항목 (메인 순서), 아래는 이전. 시간 위치는 그대로
        const int dir = ev.type == EventType::SwipeUp ? 1 : -1;
        graph_item_ = (graph_item_ + dir + kItemCount) % kItemCount;
      } else if (page_ == Page::VoltageGraph && drag_axis != kDragTime) {
        volt_channel_ = 1 - volt_channel_;  // 5V ↔ 3.3V
      }
      return Action();
    case EventType::Drag:
      if (onGraphPage()) {
        onGraphDrag(ev);
      } else if (page_ == Page::Sensors || page_ == Page::FontSizes || page_ == Page::Offsets || page_ == Page::Tuning) {
        scroll_ -= ev.dy;  // 손가락을 따라감: 위로 끌면 내용이 위로 (아래 내용이 보임)
        clampScroll();
      } else if (page_ == Page::EventLogView) {
        scroll_ -= ev.dy;
        moveLogWindow();
      } else if (page_ == Page::Menu) {
        menu_scroll_ -= ev.dy;
        clampScroll();
      }
      return Action();
    default:
      return Action();
  }
}

// 화면별 누름. 여기 없는 화면(재부팅·기기 정보 …)은 뒤로와 2초 누름만
Action Menu::onTap(int x, int y) {
  if (layout::kBack.contains(x, y) && tapBack()) return Action();
  switch (page_) {
    case Page::Main: return tapMain(x, y);
    case Page::Graph: return tapGraph(x, y);
    case Page::VoltageGraph: return tapVoltageGraph(x, y);
    case Page::Menu: return tapMenu(x, y);
    case Page::Sensors: return tapSensors(x, y);
    case Page::I2cScan: return tapI2c(x, y);
    case Page::Thresholds: return tapThresholds(x, y);
    case Page::ThrEdit: return onThrEditTap(x, y);
    case Page::Tuning: return tapTuning(x, y);
    case Page::Remote: return tapRemote(x, y);
    case Page::PanelChip: return tapPanelChip(x, y);
    case Page::PanelConfirm: return tapPanelConfirm(x, y);
    case Page::Offsets: return tapOffsets(x, y);
    case Page::OffsetEdit: return tapOffsetEdit(x, y);
    case Page::Display: return tapDisplay(x, y);
    case Page::TempSource: return tapTempSource(x, y);
    case Page::IgnoreValues: return tapIgnore(x, y);
    case Page::SensorFn: return tapSensorFn(x, y);
    case Page::FnFanClean: return onAdjust(x, y, 1);
    case Page::FnInterval:
    case Page::FnAsc: return tapFnChoice(x, y);
    case Page::MainLayout: return tapMainLayout(x, y);
    case Page::Sleep: return tapSleep(x, y);
    case Page::Co2Set: return tapCo2Set(x, y);
    case Page::Co2Confirm: return tapCo2Confirm(x, y);
    case Page::Altitude: return tapAltitude(x, y);
    case Page::Clock: return tapClock(x, y);
    case Page::EventLog: return tapEventLog(x, y);
    case Page::EventLogView: return tapLogView(x, y);
    case Page::Wifi: return tapWifi(x, y);
    case Page::Token: return tapToken(x, y);
    case Page::StMode: return tapStMode(x, y);
    case Page::StDirect: return tapStDirect(x, y);
    case Page::TouchCal: return tapTouchCal(x, y);
    default: return Action();
  }
}

// 뒤로: 그래프·메뉴 → 메인, 기준 편집 → 기준 표, 하위 화면 → 메뉴. 뒤로가 없는 화면이면 false
// (CO2 확인 화면은 뒤로 없음, [취소]로. Wi-Fi 설정 모드 중에도 뒤로는 됨: AP는 계속 열려 있음)
bool Menu::tapBack() {
  if (page_ == Page::Main || page_ == Page::Co2Confirm || page_ == Page::PanelConfirm) return false;
  const bool volt = page_ == Page::VoltageGraph, offset = page_ == Page::OffsetEdit;
  leave(back_to_main_ ? Page::Main : parentOf(page_));  // 상태바 바로 가기로 온 화면은 메인으로 (REQ-UI-42)
  if (volt) {  // 누른 전압 줄이 보이던 자리로
    scroll_ = sensors_scroll_;
    clampScroll();
  }
  if (offset) scroll_ = offsets_scroll_;  // 누른 줄이 보이던 자리로
  return true;
}

Action Menu::tapMenu(int x, int y) {
  if (layout::kMenuTitle.contains(x, y)) {  // 제목: 일반 ↔ 개발자, 맨 위부터
    menu_dev_ = !menu_dev_;
    menu_scroll_ = 0;
    return Action();
  }
  if (y < layout::kMenuTop) return Action();  // 제목줄 (뒤로는 tapBack)
  for (int i = 0; i < kMenuCount; ++i) {
    if (!layout::menuRowShown(i, menu_dev_, st_available_)) continue;  // 두 메뉴의 줄은 같은 자리를 씀
    if (layout::menuRow(i, st_available_).contains(x, y + menu_scroll_)) return openItem(static_cast<MenuItem>(i));  // 줄 좌표는 내용 좌표
  }
  return Action();
}

Action Menu::openItem(MenuItem item) {
  Action a;
  switch (item) {  // 화면을 열기 전에 할 일
    case MenuItem::I2cScan: a.type = ActionType::RunI2cScan; break;  // 들어갈 때 한 번 스캔 (읽기 전용)
    case MenuItem::Co2Calibration: frc_ppm_ = kFrcDefaultPpm; break;
    case MenuItem::Altitude: altitude_edit_ = settings_.altitude_m; break;
    case MenuItem::Clock: startClockEdit(); break;
    case MenuItem::PanelChip: panel_edit_ = panel_; break;
    default: break;
  }
  for (const ItemPage& p : kItemPages) {
    if (p.item != item) continue;
    go(item == MenuItem::Token && stMode() == kStModeDirect ? Page::StDirect : p.page);
    break;
  }
  return a;
}

Action Menu::tapMain(int x, int y) {
  const int item = mainItemAt(settings_, x, y, mainPage());  // 지금 구성(전체/선택)·쪽의 타일·줄 (REQ-UI-41, B2)
  if (item >= 0) {
    graph_item_ = item;
    go(Page::Graph);
    return Action();
  }
  if (layout::kMenuButton.contains(x, y)) {
    go(Page::Menu);
    menu_dev_ = false;  // 메인에서 열면 늘 일반 메뉴, 맨 위부터
    menu_scroll_ = 0;
  } else if (layout::kWifiIconButton.contains(x, y) || layout::kHubIconButton.contains(x, y)) {
    // 상태바 아이콘 바로 가기 (REQ-UI-42, DEC-UI-33). 뒤로는 메인으로
    go(layout::kWifiIconButton.contains(x, y) ? Page::Wifi : (stMode() == kStModeDirect ? Page::StDirect : Page::Token));
    back_to_main_ = true;
  }
  return Action();
}

Action Menu::tapGraph(int x, int y) {
  for (int i = 0; i < kPeriodCount; ++i)
    if (layout::periodButton(i).contains(x, y)) {
      graph_period_ = i;
      graph_offset_ = 0;  // 기간 버튼 = '지금'으로 (같은 기간을 다시 눌러도)
    }
  return Action();
}

Action Menu::tapVoltageGraph(int x, int y) {
  for (int i = 0; i < kVoltPeriodCount; ++i)
    if (layout::periodButton(i).contains(x, y)) {
      volt_period_ = i;
      graph_offset_ = 0;
    }
  return Action();
}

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

Action Menu::tapCo2Confirm(int x, int y) {
  if (layout::kConfirmCancel.contains(x, y)) go(Page::Menu);
  // [실행]은 탭으로 실행 안 함 (2초 누름만)
  return Action();
}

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

Action Menu::tapTouchCal(int x, int y) {
  Action a;
  if (layout::kTouchCalStart.contains(x, y)) a.type = ActionType::RunTouchCal;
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

Action Menu::onLongPress(int x, int y) {
  Action a;
  if (!isHoldButton(x, y)) return a;
  if (isFnPage(page_)) {  // 화면은 그대로 (진행·결과를 보여 줌)
    a.type = ActionType::RunSensorAction;
    a.sensor = fnRowAction(fnRowOf(page_));
    return a;
  }
  switch (page_) {
    case Page::Co2Confirm:
      a.type = ActionType::RunFrc;
      a.frc_ppm = frc_ppm_;
      go(Page::Menu);
      break;
    case Page::Token:
      a.type = layout::kTokenPair.contains(x, y) ? ActionType::OpenPairing : ActionType::RegenerateToken;
      break;
    case Page::ApiToken: a.type = ActionType::RegenerateToken; break;
    case Page::Wifi: a.type = ActionType::WifiSetupMode; break;
    case Page::Info: a.type = ActionType::FactoryReset; break;
    case Page::Reboot: a.type = ActionType::Reboot; break;
    case Page::EventLog: a.type = ActionType::LogErase; break;
    case Page::Tuning:  // 모두 기본값
      tuning_ = Tuning();
      settings_.scd41_fast = false;
      a.type = ActionType::TuningChanged;
      break;
    case Page::PanelChip:
      a.type = ActionType::ApplyPanel;
      a.panel = panel_edit_;
      break;
    default: break;
  }
  return a;
}

int Menu::graphMaxOffset() const {
  const int extra = graph_avail_[slot()] - viewPoints();  // 한 화면을 넘는 점
  return extra > 0 ? extra : 0;  // 가장 오래된 점이 왼쪽 끝에 닿을 때까지 (DEC-UI-43)
}

// 가로로 끌면 손가락을 따라 점 단위로 시간 이동 (DEC-UI-43). 오른쪽으로 끌면 과거 (종이를 끌어 왼쪽 것을 보듯)
void Menu::onGraphDrag(const touch::Event& ev) {
  if (ev.first) {
    // 첫 Drag(움직임 20px 넘음)에서 방향을 정함. 이때까지 움직인 20px는 버림 (그래프가 갑자기 튀지 않게)
    const int ax = ev.dx < 0 ? -ev.dx : ev.dx, ay = ev.dy < 0 ? -ev.dy : ev.dy;
    drag_axis_ = ax >= ay ? kDragTime : kDragItem;
    drag_start_off_ = graph_offset_;
    drag_raw_px_ = drag_pos_px_ = drag_dir_ = 0;
    vel_n_ = 0;
    return;
  }
  if (drag_axis_ != kDragTime) return;  // 세로: 뗄 때 SwipeUp/Down으로 항목
  drag_raw_px_ += ev.dx;
  // 떨림 거르기: 같은 방향은 바로 따라가고, 거꾸로는 kGraphJitterPx를 넘어야 따라감
  const int d = drag_raw_px_ - drag_pos_px_;
  if (d > 0 && (drag_dir_ >= 0 || d > kGraphJitterPx)) {
    drag_pos_px_ = drag_raw_px_;
    drag_dir_ = 1;
  } else if (d < 0 && (drag_dir_ <= 0 || -d > kGraphJitterPx)) {
    drag_pos_px_ = drag_raw_px_;
    drag_dir_ = -1;
  }
  graph_offset_ = clampi(drag_start_off_ + dragPoints(drag_pos_px_), 0, graphMaxOffset());
  // 관성 속도용 기록 (B3)
  vel_t_[vel_n_ % kVelSamples] = now_ms_;
  vel_px_[vel_n_ % kVelSamples] = drag_pos_px_;
  ++vel_n_;
}

// px → 점: 점 간격 = 그래프 폭 / (한 화면 점 − 1). 반올림
int Menu::dragPoints(int px) const {
  const int span = viewPoints() - 1, w = layout::kGraphPlotW;
  const int num = px * span;
  return num >= 0 ? (num + w / 2) / w : -((-num + w / 2) / w);
}

// 떼기 직전 kGlideWindowMs 동안의 평균 속도로 관성 시작 (B3). 멈췄다 뗐거나 느리면 없음
void Menu::startGlide() {
  glide_v_ = 0.0f;
  const int n = vel_n_ < kVelSamples ? vel_n_ : kVelSamples;
  if (n < 2) return;
  const int last = (vel_n_ - 1) % kVelSamples;
  if (now_ms_ - vel_t_[last] > kGlideStillMs) return;
  int first = last;
  for (int i = 1; i < n; ++i) {
    const int j = (vel_n_ - 1 - i) % kVelSamples;
    if (vel_t_[last] - vel_t_[j] > kGlideWindowMs) break;
    first = j;
  }
  const uint32_t dt = vel_t_[last] - vel_t_[first];
  if (dt == 0) return;
  float v = static_cast<float>(vel_px_[last] - vel_px_[first]) / static_cast<float>(dt);
  if (fabsf(v) < kGlideMinV) return;
  if (v > kGlideMaxV) v = kGlideMaxV;
  if (v < -kGlideMaxV) v = -kGlideMaxV;
  glide_v_ = v;
  glide_px_ = static_cast<float>(drag_pos_px_);
  glide_ms_ = now_ms_;
}

// 관성 한 걸음: 위치를 옮기고 속도를 줄임. 화면이 바뀌면 true. 기록 끝(0·최대)에 닿거나 속도가 0이면 멈춤
bool Menu::stepGlide(uint32_t now) {
  uint32_t dt = now - glide_ms_;
  glide_ms_ = now;
  if (dt > 100) dt = 100;  // 오래 못 불렸어도 한 번에 멀리 가지 않게
  const float dv = kGlideDecel * static_cast<float>(dt);
  const float v0 = glide_v_;
  float v1 = v0 > 0 ? v0 - dv : v0 + dv;
  if ((v0 > 0) != (v1 > 0)) v1 = 0.0f;
  glide_px_ += (v0 + v1) * 0.5f * static_cast<float>(dt);
  glide_v_ = v1;
  const int before = graph_offset_, max = graphMaxOffset();
  const int target = drag_start_off_ + dragPoints(static_cast<int>(lroundf(glide_px_)));
  graph_offset_ = clampi(target, 0, max);
  if (target <= 0 || target >= max) glide_v_ = 0.0f;
  return graph_offset_ != before;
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

void Menu::setDeviceStatus(const Snapshot& s, int tz_offset_min) {
  epoch_ = s.epoch;
  time_synced_ = s.time_synced;
  log_last_epoch_ = s.log_last_epoch;
  tz_offset_min_ = tz_offset_min;
  log_state_ = s.log_state;
  log_fs_ok_ = s.log_fs_ok;
  log_has_data_ = s.log_records > 0 || s.log_bytes > 0;
}

void Menu::startClockEdit() {
  const uint32_t from = epoch_ != 0 ? epoch_ : log_last_epoch_;
  clock_edit_ = from != 0 ? clampClock(localDateTime(from, tz_offset_min_)) : LocalDateTime();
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

bool Menu::menuTimeoutExempt() const {
  return page_ == Page::PanelConfirm || (page_ == Page::Wifi && wifi_setup_active_) || (page_ == Page::Token && pairing_active_);
}

bool Menu::tick(uint32_t now_ms, bool pressed) {
  now_ms_ = now_ms;
  bool redraw = false;
  if (pressed) {
    last_input_ms_ = now_ms;
    glide_v_ = 0.0f;  // 다시 누르면 관성 멈춤
  } else if (glide_v_ != 0.0f) {
    if (!onGraphPage()) glide_v_ = 0.0f;
    else redraw = stepGlide(now_ms) || glide_v_ == 0.0f;
  }
  const int secs = settings_.menu_timeout_s < kMenuTimeoutRange.min ? kMenuTimeoutRange.min : settings_.menu_timeout_s;
  if (!pressed && (page_ != Page::Main || mainPage() != 0) && !menuTimeoutExempt() &&
      now_ms - last_input_ms_ >= static_cast<uint32_t>(secs) * 1000u) {
    onScreenOff();  // 편집 중 값 버림, 메인 1쪽
    redraw = true;
  }
  return redraw;
}

void Menu::setGraphAvailable(int period, int n, uint32_t pushed) {
  if (period >= 0 && period < kPeriodCount) setAvailable(period, n, pushed);
}

void Menu::setVoltAvailable(int period, int n, uint32_t pushed) {
  if (period >= 0 && period < kVoltPeriodCount) setAvailable(kPeriodCount + period, n, pushed);
}

void Menu::setAvailable(int period, int n, uint32_t pushed) {
  graph_avail_[period] = n < 0 ? 0 : n;
  // 끄는 중(과거를 보는 중) 새 점이 들어오면 그만큼 더 옛날로: 보던 점이 손가락 밑에 그대로 (DEC-UI-43)
  if (pushed != 0 && graph_pushed_[period] != 0 && pushed > graph_pushed_[period] && period == slot() &&
      (drag_axis_ == kDragTime || glide_v_ != 0.0f) && graph_offset_ > 0) {
    const int d = static_cast<int>(pushed - graph_pushed_[period]);
    graph_offset_ += d;
    drag_start_off_ += d;
  }
  if (pushed != 0) graph_pushed_[period] = pushed;
  if (period == slot()) graph_offset_ = clampi(graph_offset_, 0, graphMaxOffset());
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

void Menu::onScreenOff() {
  go(Page::Main);
  main_page_ = 0;
  menu_dev_ = false;
  menu_scroll_ = 0;
  frc_ppm_ = kFrcDefaultPpm;
  altitude_edit_ = settings_.altitude_m;
  thr_err_ = ThresholdError::None;
}

}  // namespace ui
