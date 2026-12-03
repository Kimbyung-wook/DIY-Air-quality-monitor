// 화면·메뉴 상태 머신 — 터치 입력 (하드웨어 무관, native 단위 테스트: test/test_menu)
// 동작 기준은 UI_DESIGN.md §3·§5, 터치 영역은 touch_layout.h (시뮬레이터와 같은 좌표).
//
// 메인: 타일을 누르면 그 항목의 그래프, [메뉴]를 누르면 메뉴
// 그래프: 좌우로 밀면 이전·다음 항목 (메인 순서), 위 버튼으로 1시간/24시간/30일, [< 뒤로] = 메인
// 메뉴: 줄을 누르면 하위 화면, [< 메인]. 하위 화면의 [< 메뉴]는 메뉴로 (기준 편집의 [< 취소]는 기준 표로)
// 숫자 −/+: 탭 = 한 칸, 누르고 있으면 0.5초 뒤 0.12초마다 반복, 15번 넘으면 10칸씩
// 되돌리기 어려운 동작 (CO2 보정 실행, API 토큰 재생성·허브 연결, Wi-Fi 설정 모드)은 버튼을 2초 누름(LongPress)으로만
// 화면이 꺼지면 메인으로 돌아가고 편집 중이던 값은 버림
#pragma once

#include <stdint.h>

#include "alert.h"
#include "items.h"
#include "touch_gesture.h"
#include "touch_layout.h"

namespace ui {

enum class Page : uint8_t {
  Main,
  Graph,       // graphItem() 항목, graphPeriod() 기간
  Menu,        // 메뉴 목록
  Sensors,     // 센서 값 확인 (스크롤)
  I2cScan,     // I2C ID 스캔 결과
  Wifi,        // Wi-Fi 연결 상태 (설정 모드면 AP 안내)
  Thresholds,  // 경고 기준 표
  ThrEdit,     // 경고 기준 편집 (thresholdEditItem())
  Display,     // 화면: 상시 켜기, 밝기, 유지 시간 (바로 저장), [취침 모드] 줄
  Sleep,       // 취침 모드: 켜기, 시작·끝, 취침 밝기 (바로 저장, 뒤로 → 화면)
  MainLayout,  // 메인 화면 구성: 전체/선택, 선택 4줄 항목 (바로 저장, 뒤로 → 화면) (REQ-UI-41, DEC-UI-32)
  Co2Set,      // CO2 보정 기준값 맞추기
  Co2Confirm,  // CO2 보정 실행 확인 ([실행] 2초)
  Altitude,    // 설치 고도 편집
  Token,       // API 토큰 보기·허브 연결·재생성 (이 화면을 떠나면 허브 연결 창 닫힘, main.cpp)
  TouchCal,    // 터치 보정 안내 ([시작])
  Info,        // 기기 정보
};

// 메뉴 목록 순서 (UI_DESIGN §3.3)
enum class MenuItem : uint8_t {
  Sensors,
  I2cScan,
  Wifi,
  Thresholds,
  Display,
  Co2Calibration,
  Altitude,
  Token,
  TouchCal,
  Info,
  kCount
};

const char* menuLabel(MenuItem item);
bool menuItemEnabled(MenuItem item);

// 메인 화면 구성 (REQ-UI-41, DEC-UI-32)
//   전체: 2열 5행 타일 (기본). 선택: 1행 온도·습도 타일 + 아래 4줄을 고른 항목 하나씩 가로 전체로
enum MainLayout : uint8_t { kLayoutAll = 0, kLayoutSelect = 1 };
constexpr int kMainRows = 4;
// 선택 줄에 고를 수 있는 항목: 온도·습도를 뺀 8개 (kPm1 ~ kHcho). 같은 항목을 두 줄에 골라도 됨
constexpr int kRowItemFirst = kPm1, kRowItemCount = kItemCount - kPm1;
inline bool rowItemValid(int id) { return id >= kRowItemFirst && id < kItemCount; }
// </> 버튼: dir +1 = 다음, -1 = 이전 (8개를 돌아감)
inline int cycleRowItem(int id, int dir) {
  if (!rowItemValid(id)) return kRowItemFirst;
  return kRowItemFirst + ((id - kRowItemFirst + dir) % kRowItemCount + kRowItemCount) % kRowItemCount;
}
constexpr uint8_t kDefaultMainRows[kMainRows] = {kCo2, kPm25, kVoc, kHcho};

struct Settings {
  bool always_on = false;
  int brightness_pct = 60;     // 10 ~ 100, 10 단위 (조도 센서 없음 → 고정값)
  int screen_timeout_s = 30;   // 10 ~ 300, 10 단위
  int altitude_m = 0;          // 0 ~ 3000, 10 단위
  // 취침 모드 (REQ-UI-38·39, DES-UI-06): 현지 시각 시작~끝(분, 10분 단위, 자정 넘김), 취침 밝기
  bool sleep_enabled = false;
  int sleep_start_min = 23 * 60;
  int sleep_end_min = 7 * 60;
  int sleep_brightness_pct = 10;  // 5 ~ 100, 5 단위
  Threshold thr[kItemCount];   // 경고·위험 기준 (기본 = 공식 기본값 §4.2)
  // 메인 화면 구성 (REQ-UI-41, DEC-UI-32)
  uint8_t main_layout = kLayoutAll;
  uint8_t main_rows[kMainRows];  // 선택 모드 2~5행 항목 (rowItemValid)

  Settings() {
    for (int i = 0; i < kItemCount; ++i) thr[i] = defaultThreshold(i);
    for (int k = 0; k < kMainRows; ++k) main_rows[k] = kDefaultMainRows[k];
  }
};

// 메인 화면에서 (x, y)에 있는 항목 (타일 또는 선택 줄). 없으면 -1
int mainItemAt(const Settings& s, int x, int y);

struct NumberRange {
  int min, max, step;
};
constexpr NumberRange kBrightnessRange{10, 100, 10};
constexpr NumberRange kTimeoutRange{10, 300, 10};
constexpr NumberRange kAltitudeRange{0, 3000, 10};
constexpr NumberRange kSleepTimeRange{0, 1430, 10};       // 분
constexpr NumberRange kSleepBrightnessRange{5, 100, 5};
constexpr NumberRange kTzRange{-720, 840, 15};            // 시간대 (분), 기본 +540
constexpr NumberRange kFanCleanDaysRange{1, 30, 1};       // SEN68 팬 세정 주기 (일), 기본 7
constexpr NumberRange kFrcRange{400, 2000, 10};
constexpr int kFrcDefaultPpm = 420;  // 실외 공기 기준
constexpr int kRepeatFastAfter = 15; // 반복이 이보다 많으면 10칸씩
constexpr int kPeriodCount = 4;      // 그래프 10분 / 1시간 / 24시간 / 30일 (hist::Period 순서, DEC-UI-31)

enum class ActionType : uint8_t {
  None,
  SettingsChanged,  // settings()를 적용·저장
  RunFrc,           // CO2 강제 보정 실행 (frc_ppm). 확인 화면 [실행] 2초 누름에서만
  RegenerateToken,  // API 토큰 재생성 ([재생성] 2초)
  OpenPairing,      // 허브 연결 창 2분 열기 ([허브 연결] 2초, REQ-SEC-11, DEC-SEC-06)
  WifiSetupMode,    // Wi-Fi 설정 모드(AP) 열기 ([설정 모드] 2초)
  WifiSetupStop,    // 설정 모드 끝내기 (기존 설정 유지)
  WifiShowSecret,   // 설정 모드 화면 탭: AP 비밀번호·QR을 다시 1분 표시 (DEC-SEC-01)
  WifiReconnect,    // Wi-Fi 다시 연결
  RunI2cScan,       // I2C ID 스캔 (읽기 전용, 화면 들어갈 때와 [다시 스캔])
  RunTouchCal,      // 터치 4점 보정 시작 ([시작] 탭)
  FactoryReset,     // 기기 정보 [공장 초기화] 2초 → 설정·기록 지우고 재부팅 (REQ-UI-37)
};

struct Action {
  ActionType type = ActionType::None;
  int frc_ppm = 0;
};

class Menu {
 public:
  explicit Menu(const Settings& s = Settings()) : settings_(s) {}

  // 화면이 켜진 상태의 터치 이벤트만 넣는다 (꺼져 있을 때 첫 누름은 main.cpp가 소비).
  Action onTouch(const touch::Event& ev);

  // 화면이 꺼지면 편집 중이던 값은 버리고 메인으로 돌아간다.
  void onScreenOff();

  // 스크롤 화면(센서 값)의 내용 높이. 화면 그리기가 알려 준다 (스크롤 한계 계산)
  void setScrollContentHeight(int h) { content_h_ = h; clampScroll(); }

  // 백라이트를 PWM으로 못 하면 (3.3V 고정) 밝기 −/+를 막는다 (화면에서도 숨김)
  void setBrightnessAdjustable(bool on) { brightness_adjustable_ = on; }
  bool brightnessAdjustable() const { return brightness_adjustable_; }

  // Wi-Fi 설정 모드(AP)가 열려 있는지 (Wi-Fi 화면 버튼이 달라짐)
  void setWifiSetupActive(bool on) { wifi_setup_active_ = on; }
  bool wifiSetupActive() const { return wifi_setup_active_; }

  // 바깥(API 등)에서 설정을 바꿨을 때. 편집 중인 값은 그대로
  void replaceSettings(const Settings& s) { settings_ = s; }

  Page page() const { return page_; }
  // 상태바 아이콘으로 연 Wi-Fi·API 토큰 화면이면 true: [< 메인]으로 메인에 돌아감 (REQ-UI-42, DEC-UI-33)
  bool backToMain() const { return back_to_main_; }
  int graphItem() const { return graph_item_; }
  int graphPeriod() const { return graph_period_; }
  int scroll() const { return scroll_; }
  int frcPpm() const { return frc_ppm_; }
  int altitudeEdit() const { return altitude_edit_; }
  const Settings& settings() const { return settings_; }

  // 경고 기준 편집 상태
  int thresholdEditItem() const { return thr_item_; }
  const Threshold& thresholdEdit() const { return thr_edit_; }
  int thresholdEditBox() const { return thr_box_; }  // touch_layout thresholdBox 번호
  ThresholdError thresholdEditError() const { return thr_err_; }

  // 이 페이지에서 (x, y)가 2초 누름 버튼 위인지 (그리기: 진행 막대)
  bool isHoldButton(int x, int y) const;

 private:
  Action onTap(int x, int y);
  Action onAdjust(int x, int y, int mult);  // −/+ (탭 mult=1, 반복은 1 또는 10)
  Action onLongPress(int x, int y);
  Action onThrEditTap(int x, int y);
  void adjustThreshold(int dir, int mult);
  void go(Page p);
  void clampScroll();

  Settings settings_;
  Page page_ = Page::Main;
  int graph_item_ = 0;
  int graph_period_ = 0;
  int scroll_ = 0;
  int content_h_ = 0;
  int frc_ppm_ = kFrcDefaultPpm;
  int altitude_edit_ = 0;
  bool brightness_adjustable_ = true;
  bool wifi_setup_active_ = false;
  bool back_to_main_ = false;
  int thr_item_ = 0;
  Threshold thr_edit_ = defaultThreshold(0);
  int thr_box_ = 0;
  ThresholdError thr_err_ = ThresholdError::None;
};

}  // namespace ui
