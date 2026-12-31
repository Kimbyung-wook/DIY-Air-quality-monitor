// 메뉴 상태 머신: 화면 이동, 터치 나눠 주기, 메뉴 목록, 2초 누름, 메인 복귀.
// 화면별 누름은 menu_graph·menu_sensors·menu_system.cpp, 숫자 −/+는 menu_adjust.cpp
#include "menu.h"

#include "menu_util.h"

namespace ui {

namespace {

using touch::EventType;

constexpr int kMenuCount = static_cast<int>(MenuItem::kCount);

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

void Menu::setDeviceStatus(const Snapshot& s, int tz_offset_min) {
  epoch_ = s.epoch;
  time_synced_ = s.time_synced;
  log_last_epoch_ = s.log_last_epoch;
  tz_offset_min_ = tz_offset_min;
  log_state_ = s.log_state;
  log_fs_ok_ = s.log_fs_ok;
  log_has_data_ = s.log_records > 0 || s.log_bytes > 0;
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
