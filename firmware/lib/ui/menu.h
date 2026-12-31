// 화면·메뉴 상태 머신 — 터치 입력 (하드웨어 무관, native 단위 테스트: test/test_menu)
// 동작 기준은 UI_DESIGN.md §3·§5, 터치 영역은 touch_layout.h (시뮬레이터와 같은 좌표).
//
// 메인: 타일을 누르면 그 항목의 그래프, [메뉴]를 누르면 메뉴
// 그래프: 가로로 끌면 손가락을 따라 시간 이동, 오른쪽 = 과거 (REQ-UI-51, DEC-UI-43), 위로 밀면 다음·아래로 이전 항목 (REQ-UI-46),
//        위 버튼으로 10분/1시간/24시간 (누르면 '지금'으로), [< 뒤로] = 메인
// 메뉴: 줄을 누르면 하위 화면, [< 메인]. 하위 화면의 [< 메뉴]는 메뉴로 (기준 편집의 [< 취소]는 기준 표로)
// 센서 값 확인의 전압 줄 → 전압 그래프: 조작은 그래프와 같음 (1분/10분/1시간, 위아래로 밀면 5V ↔ 3.3V), 뒤로 → 센서 값 (보던 자리)
//      제목을 누르면 일반 메뉴 ↔ 개발자 메뉴 (사용자 2026-12-26). 메인에서 열면 늘 일반, 하위 화면에서는 들어온 쪽·스크롤 자리로
// 숫자 −/+: 탭 = 한 칸, 누르고 있으면 0.5초 뒤 0.12초마다 반복, 15번 넘으면 10칸씩
// 되돌리기 어려운 동작 (CO2 보정 실행, API 토큰 재생성·허브 연결, Wi-Fi 설정 모드, 점검 기록 삭제)은 버튼을 2초 누름(LongPress)으로만
// 화면이 꺼지면 메인으로 돌아가고 편집 중이던 값은 버림
#pragma once

#include <stdint.h>

#include "alert.h"
#include "clock_edit.h"
#include "items.h"
#include "offset_items.h"
#include "sensor_functions.h"
#include "st_view.h"
#include "settings_model.h"  // Settings·MainLayout·NumberRange·k*Range
#include "snapshot.h"
#include "touch_gesture.h"
#include "remote_view.h"
#include "touch_layout.h"
#include "tuning.h"

namespace ui {

enum class Page : uint8_t {
  Main,
  Graph,       // graphItem() 항목, graphPeriod() 기간
  Menu,        // 메뉴 목록
  Sensors,     // 센서 값 확인 (스크롤)
  I2cScan,     // I2C 상태/설정: 스캔 결과·선 상태·속도 (옛 I2C ID 스캔)
  Wifi,        // Wi-Fi 연결 상태 (설정 모드면 AP 안내)
  Thresholds,  // 경고 기준 표
  ThrEdit,     // 경고 기준 편집 (thresholdEditItem())
  Display,     // 화면: 상시 켜기, 밝기, 유지 시간 (바로 저장), [취침 모드] 줄
  Sleep,       // 취침 모드: 켜기, 시작·끝, 취침 밝기 (바로 저장, 뒤로 → 화면)
  MainLayout,  // 메인 화면 구성: 전체/선택, 선택 4줄 항목 (바로 저장, 뒤로 → 메뉴) (REQ-UI-41, DEC-UI-32)
  Co2Set,      // CO2 보정 기준값 맞추기
  Co2Confirm,  // CO2 보정 실행 확인 ([실행] 2초)
  Altitude,    // 설치 고도 편집
  Token,       // 메뉴 "허브 연결": API 토큰 보기·허브 연결·재생성 (이 화면을 떠나면 허브 연결 창 닫힘, main.cpp)
  TouchCal,    // 터치 보정 안내 ([시작])
  Info,        // 기기 정보
  TempSource,  // 온습도 출처: 자동·SHT45·SEN68·SCD41 (바로 저장, REQ-SEN-03)
  FontSizes,   // 글자 크기 보기 (읽기 전용, 스크롤, REQ-UI-47)
  Reboot,      // 재부팅 확인 ([재부팅] 2초, 사용자 2026-12-25). 설정·기록은 그대로
  Clock,       // 시각 설정: 연·월·일·시·분 편집, [저장]에서만 적용 (사용자 2026-12-26)
  EventLog,    // 점검 기록: 상태, 시작·중지·재시작·종료 탭, [삭제] 2초 (사용자 2026-12-26)
  EventLogView,  // 기록 보기: 종류 필터·정렬·스크롤. 뒤로 → 점검 기록
  IgnoreValues,  // 센서 값 무시: 줄 탭 = 사용 ↔ 무시 (바로 저장, 사용자 2026-12-27)
  VoltageGraph,  // 전압 그래프: voltChannel() 0 = 전체 5V, 1 = 센서 3.3V, voltPeriod() (사용자 2026-12-27). 뒤로 → 센서 값
  Offsets,       // 보정 목록 (스크롤). 줄 → 편집 (사용자 2026-12-27)
  OffsetEdit,    // 오프셋 편집 (offsetEditItem()): [저장]에서만 적용, 뒤로(취소) → 보정 목록
  Tuning,        // 측정 설정 (스크롤): 줄 탭 = 다음 값, 전압 기준 −/+ (바로 저장), [모두 기본값] 2초 (사용자 2026-12-27)
  Remote,        // 원격 제어: [금지] [허용] 바로 저장, 동작 중이면 [지금 멈추기] (사용자 2026-12-27)
  PanelChip,     // 화면 칩: 고른 뒤 [재부팅해서 적용] 2초에서만 저장
  PanelConfirm,  // 화면 칩을 바꾸고 재부팅한 뒤 "잘 보이나요?" [유지]. setPanelConfirm으로만 열림, 뒤로·메인 복귀 없음
  StMode,        // 스마트싱스 연결 방식: 자동·허브·직결 (바로 저장, 사용자 2026-12-28). 아래 둘과 함께 직결 SDK 빌드에서만
  StDirect,      // 직결 상태: 모자란 것과 할 일. 메뉴·상태바 아이콘·자동의 허브 연결 화면에서 열리고 연 곳으로 돌아감
  ApiToken,      // API 토큰 보기·재생성 2초 (직결이면 허브 연결 화면이 없어 개발자 메뉴에)
  SensorFn,    // 센서 기능 목록 (0.4.1). 아래 일곱 화면은 FnRow 순서 그대로 (fnPage), 뒤로 → 이 목록
  FnFanClean,      // SEN68 팬 청소: 자동 주기 (바로 저장), [지금 청소] 2초
  FnSen68Reset,    // SEN68 재부팅 2초
  FnSht45Heat,     // SHT45 가열 건조 2초
  FnSelfTest,      // SCD41 자가 진단 2초
  FnInterval,      // SCD41 측정 간격 30초/5초 (바로 저장)
  FnAsc,           // SCD41 CO2 자동 보정 켬/끔 (바로 저장)
  FnFactoryReset,  // SCD41 공장 초기화 2초
};

constexpr Page fnPage(FnRow r) { return static_cast<Page>(static_cast<int>(Page::FnFanClean) + static_cast<int>(r)); }
constexpr bool isFnPage(Page p) { return p >= Page::FnFanClean && p <= Page::FnFactoryReset; }
constexpr FnRow fnRowOf(Page p) { return static_cast<FnRow>(static_cast<int>(p) - static_cast<int>(Page::FnFanClean)); }
static_assert(fnPage(FnRow::FactoryReset) == Page::FnFactoryReset && layout::kFnGroupFirst[layout::kFnGroupCount] == kFnRowCount,
              "센서 기능 화면 순서");
static_assert(layout::kIgnoreGroupFirst[layout::kIgnoreGroupCount] == kIgnoreRows, "센서 값 무시 줄 수");
static_assert(layout::kOffsetGroupFirst[layout::kOffsetGroupCount] == kOffsetItems, "보정 줄 수");
static_assert(layout::kTuneGroupFirst[layout::kTuneGroupCount] == kTuneRows, "측정 설정 줄 수");

// 메뉴 목록 순서 (UI_DESIGN §3.3, REQ-UI-22): 일반 = 통신 → 화면 → 센서 → 기타, 개발자 = (통신) → 센서 → 기타 (사용자 2026-12-26).
// 분류 경계는 touch_layout.h kMenuGroupFirst와 같아야 함 (아래 static_assert)
enum class MenuItem : uint8_t {
  // 통신
  Wifi,
  Token,
  // 화면
  Display,
  MainLayout,  // 메인 화면 구성 (B6, 2026-12-06: 화면 설정 안에서 메뉴 첫 단계로)
  TouchCal,
  // 센서
  Thresholds,
  Offsets,  // 보정: 전압·센서 오프셋 (사용자 2026-12-27)
  Co2Calibration,
  Altitude,
  // 기타
  Clock,
  // --- 여기부터 개발자 메뉴 (layout::kMenuDevGroup) ---
  // 통신: 직결 SDK가 든 빌드에만 보임 (사용자 2026-12-28)
  StMode,
  ApiToken,
  // 센서
  Sensors,
  SensorFn,      // 센서 값 셋을 위로 같이 (사용자 2026-12-27)
  IgnoreValues,
  Tuning,  // 측정 설정 (사용자 2026-12-27)
  TempSource,
  I2cScan,
  // 기타
  Remote,  // 원격 제어 (사용자 2026-12-27)
  EventLog,
  Info,
  FontSizes,
  PanelChip,  // 화면 칩 (사용자 2026-12-27)
  Reboot,  // 맨 끝 (기기 정보 안 [공장 초기화]와 떨어뜨림, 색도 파랑)
  kCount
};

static_assert(layout::kMenuGroupFirst[0] == static_cast<int>(MenuItem::Wifi) &&
                  layout::kMenuGroupFirst[1] == static_cast<int>(MenuItem::Display) &&
                  layout::kMenuGroupFirst[2] == static_cast<int>(MenuItem::Thresholds) &&
                  layout::kMenuGroupFirst[layout::kMenuDevGroup] == static_cast<int>(MenuItem::StMode) &&
                  layout::kMenuGroupFirst[layout::kMenuDevGroup + 1] == static_cast<int>(MenuItem::Sensors) &&
                  layout::kMenuGroupFirst[3] == static_cast<int>(MenuItem::Clock) &&
                  layout::kMenuGroupFirst[6] == static_cast<int>(MenuItem::Remote) &&
                  layout::kMenuGroupFirst[layout::kMenuGroupCount] == static_cast<int>(MenuItem::kCount),
              "메뉴 분류 경계");

const char* menuLabel(MenuItem item);

// 메뉴 분류 머리줄 이름 (일반: 0 통신, 1 화면, 2 센서, 3 기타 / 개발자: 4 통신, 5 센서, 6 기타)
const char* menuGroupLabel(int group);

// [< 뒤로]로 갈 화면: 그래프·메뉴 → 메인, 기준 편집 → 기준 표, 취침·메인 구성 → 화면, 센서 기능 하위 → 센서 기능, 그 밖의 하위 화면 → 메뉴.
// 상태바 바로 가기로 연 화면(Menu::backToMain())은 이와 달리 메인으로 간다.
Page parentOf(Page p);

// 메인 화면에서 (x, y)에 있는 항목 (타일 또는 선택 줄). page = 선택 구성의 쪽 (B2). 없으면 -1
int mainItemAt(const Settings& s, int x, int y, int page = 0);

constexpr int kRepeatFastAfter = 15; // 반복이 이보다 많으면 10칸씩
constexpr int kPeriodCount = 3;      // 그래프 10분 / 1시간 / 24시간 (hist::Period 순서, DEC-UI-31). 30일은 0.3.2에서 뺌
// 그래프 한 화면 점 수 (hist::periodInfo().points와 같음, test_menu가 확인)
constexpr int kGraphViewPoints[kPeriodCount] = {60, 60, 144};
// 전압 그래프 1분 / 10분 / 1시간, 모두 60점 (power::VoltageHistory와 같음, test_menu가 확인)
constexpr int kVoltPeriodCount = 3, kVoltView = 60;
// 그래프 가로 끌기 (DEC-UI-43): 방향을 바꿀 때 이만큼(px) 넘게 움직여야 따라감 (저항막 좌표 떨림이 그래프 흔들림이 되지 않게)
constexpr int kGraphJitterPx = 4;
// 그래프 끌기 관성 (B3): 떼기 직전 kGlideWindowMs 동안의 속도가 kGlideMinV(px/ms) 넘으면 더 미끄러지다
// kGlideDecel(px/ms²)로 줄어 멈춤. 손가락이 kGlideStillMs 넘게 멈췄다 떼면 관성 없음
constexpr float kGlideMinV = 0.4f, kGlideMaxV = 3.0f, kGlideDecel = 0.004f;
constexpr uint32_t kGlideWindowMs = 120, kGlideStillMs = 80;

enum class ActionType : uint8_t {
  None,
  SettingsChanged,  // settings()를 적용·저장
  OffsetsChanged,   // offsets()를 적용·저장 (보정 편집 [저장])
  TuningChanged,    // tuning()과 settings().scd41_fast를 적용·저장 (측정 설정)
  ApplyPanel,       // 화면 칩 [재부팅해서 적용] 2초: Action::panel을 저장하고 재부팅 (확인 대기로)
  KeepPanel,        // 재부팅 뒤 [유지]: 지금 화면 칩 설정을 확정
  RemoteChanged,    // remoteAllowed()를 적용·저장. 금지면 진행 중인 원격 동작도 끝남 (로직 쪽)
  RemoteStop,       // 원격 동작 모두 끝내고 평소로 ([지금 멈추기])
  RunFrc,           // CO2 강제 보정 실행 (frc_ppm). 확인 화면 [실행] 2초 누름에서만
  RegenerateToken,  // API 토큰 재생성 ([재생성] 2초)
  OpenPairing,      // 허브 연결 창 2분 열기 ([허브 연결] 2초, REQ-SEC-11, DEC-SEC-06)
  WifiSetupMode,    // Wi-Fi 설정 모드(AP) 열기 ([설정 모드] 2초)
  WifiSetupStop,    // 설정 모드 끝내기 (기존 설정 유지)
  WifiShowSecret,   // 설정 모드 화면 탭: AP 비밀번호·QR을 다시 1분 표시 (DEC-SEC-01)
  WifiReconnect,    // Wi-Fi 다시 연결
  RunI2cScan,       // I2C 스캔 (읽기 전용, I2C 상태/설정에 들어갈 때와 [다시 스캔])
  RunTouchCal,      // 터치 4점 보정 시작 ([시작] 탭)
  FactoryReset,     // 기기 정보 [공장 초기화] 2초 → 설정·기록 지우고 재부팅 (REQ-UI-37)
  Reboot,           // 메뉴 재부팅 [재부팅] 2초 → 저장 뒤 다시 시작 (설정·기록 유지, 사용자 2026-12-25)
  LogStart,         // 점검 기록 [시작] 탭
  LogPause,         // [중지] 탭: 기록 중 → 중지됨 (같은 회차)
  LogResume,        // [재시작] 탭: 중지됨 → 기록 중 (같은 회차)
  LogStop,          // [종료] 탭: 회차 끝
  LogErase,         // [삭제] 꺼짐에서 2초 누름만 (REQ-SYS-05), 모든 회차
  SetClock,         // 시각 설정 [저장]: Action::epoch로 시계를 맞춤
  RunSensorAction,  // 센서 기능 화면의 2초 누름: Action::sensor를 시작해 달라 (0.4.1)
};

struct Action {
  ActionType type = ActionType::None;
  int frc_ppm = 0;
  sensors::Action sensor = sensors::Action::None;  // RunSensorAction일 때
  PanelChoice panel;                               // ApplyPanel일 때
  uint32_t epoch = 0;                              // SetClock일 때 (UTC 초)
};

class Menu {
 public:
  explicit Menu(const Settings& s = Settings()) : settings_(s) {}

  // 화면이 켜진 상태의 터치 이벤트만 넣는다 (꺼져 있을 때 첫 누름은 main.cpp가 소비).
  Action onTouch(const touch::Event& ev);

  // 화면이 꺼지면 편집 중이던 값은 버리고 메인(1쪽)으로 돌아간다.
  void onScreenOff();

  // 시간 흐름 (B1 메인 복귀, B3 관성). main이 터치를 읽을 때마다 onTouch보다 먼저 부름. 다시 그려야 하면 true.
  //   메인 밖 화면(또는 메인 2쪽 이상)에서 menu_timeout_s 동안 누름이 없으면 onScreenOff처럼 메인 1쪽으로
  //   (편집 중 값은 저장 안 하고 버림. 2초 누름 동작은 자동 실행 안 함, REQ-SYS-05).
  //   예외: Wi-Fi 설정 모드 안내 화면 (AP 비밀번호를 보며 휴대폰에 입력 중), 허브 연결 창이 열린 허브 연결 화면
  bool tick(uint32_t now_ms, bool pressed);
  // 허브 연결 창(2분)이 열려 있는지 (열린 동안 토큰 화면에서 메인 복귀 안 함)
  void setPairingActive(bool on) { pairing_active_ = on; }
  // 메인 쪽 (B2): 0 = 1쪽 (선택 구성의 고른 4줄), 1~ = 나머지 항목. 전체 구성은 늘 0
  int mainPage() const {
    const int n = mainPageCount(settings_);
    return main_page_ < n ? main_page_ : n - 1;
  }
  // 그래프가 관성으로 미끄러지는 중 (B3)
  bool graphGliding() const { return glide_v_ != 0.0f; }

  // 스크롤 화면(센서 값)의 내용 높이. 화면 그리기가 알려 준다 (스크롤 한계 계산). 메뉴는 layout::menuContentH
  void setScrollContentHeight(int h) { content_h_ = h; clampScroll(); }

  // 백라이트를 PWM으로 못 하면 (3.3V 고정) 밝기 −/+를 막는다 (화면에서도 숨김)
  void setBrightnessAdjustable(bool on) { brightness_adjustable_ = on; }
  bool brightnessAdjustable() const { return brightness_adjustable_; }

  // Wi-Fi 설정 모드(AP)가 열려 있는지 (Wi-Fi 화면 버튼이 달라짐)
  void setWifiSetupActive(bool on) { wifi_setup_active_ = on; }
  bool wifiSetupActive() const { return wifi_setup_active_; }

  // 센서 기능 (0.4.1): main이 SensorHub 상태를 옮겨 줌 (줄 흐리게·2초 누름 막기·진행과 결과 표시).
  // 센서 기능 화면을 보는 중에 표시가 달라졌으면 true (바로 다시 그리기). 동작이 진행 중인 화면은 메인 복귀 시간을 다시 셈
  bool setFunctions(const sensors::FunctionsView& v);
  const sensors::FunctionsView& functions() const { return fn_; }
  // 가열 건조 안내: SHT45를 '없음'으로 놓은 bridge::pickTemperature 결과 (출처, 온도·습도 값이 있는지)
  void setHeatFallback(TempSource source, bool usable) { heat_source_ = source; heat_usable_ = usable; }
  HeatNote heatNote() const { return heatDryNote(settings_.temp_source_mode, heat_source_, heat_usable_); }

  // 시각·점검 기록 상태: main이 Snapshot을 채울 때마다 부름 (Log… 동작·SetClock을 처리한 뒤에도 바로).
  // 쓰는 값: epoch, log_state·log_fs_ok·log_records·log_bytes·log_last_epoch. tz = 현지 시간대 (분)
  void setDeviceStatus(const Snapshot& s, int tz_offset_min);
  // 시각 설정 화면에서 편집 중인 현지 시각 (열 때 정함: 지금 시각 → 마지막 저장 시각 → 2026-01-01 00:00)
  const LocalDateTime& clockEdit() const { return clock_edit_; }
  // 점검 기록 버튼: 안 되는 것은 안 보임. 저장 공간을 못 써도 [중지]·[종료]는 됨
  LogState logState() const { return log_state_; }
  bool logCanStart() const { return log_state_ == LogState::Off && log_fs_ok_; }
  bool logCanView() const { return log_fs_ok_; }
  bool logCanErase() const { return log_state_ == LogState::Off && log_fs_ok_ && log_has_data_; }

  // 기록 보기 (log_view.h 머리말): 지금 필요한 쪽, 받은 쪽이 이것과 다른지, 받은 쪽 알려 주기 (전체 건수 → 스크롤 한계).
  // setLogRows는 전체 건수가 달라져 다시 그려야 하면 true
  const LogRowsRequest& logRequest() const { return log_req_; }
  bool logRowsWanted(const LogRows& r) const {
    return page_ == Page::EventLogView && (r.generation != log_req_.generation || r.offset != log_req_.offset);
  }
  bool setLogRows(const LogRows& r);

  // 바깥(API 등)에서 설정을 바꿨을 때. 편집 중인 값은 그대로
  void replaceSettings(const Settings& s) { settings_ = s; }

  Page page() const { return page_; }
  // 메뉴 화면이 개발자 메뉴인지 (제목 탭으로 바뀜). 하위 화면에 있는 동안은 돌아갈 쪽
  bool devMenu() const { return menu_dev_; }
  // 상태바 아이콘으로 연 Wi-Fi·허브 연결 화면이면 true: [< 메인]으로 메인에 돌아감 (REQ-UI-42, DEC-UI-33)
  bool backToMain() const { return back_to_main_; }
  int graphItem() const { return graph_item_; }
  int graphPeriod() const { return graph_period_; }
  // 전압 그래프 (Page::VoltageGraph). 시간 이동·끌기·관성은 아래 graph… 함수를 그대로 씀
  int voltChannel() const { return volt_channel_; }
  int voltPeriod() const { return volt_period_; }
  bool onGraphPage() const { return page_ == Page::Graph || page_ == Page::VoltageGraph; }
  // 시간 이동 (REQ-UI-51): 오른쪽 끝이 지금보다 몇 점 전인지 (0 = 지금). 화면을 떠나거나 기간 버튼을 누르면 0
  int graphOffset() const { return graph_offset_; }
  // 더 갈 수 있는 가장 옛날 (가장 오래된 점이 왼쪽 끝에 닿는 곳). offset == max > 0이면 기록 처음
  int graphMaxOffset() const;
  // 그래프를 가로로 끄는 중 (손가락을 따라 점 단위로 움직임, DEC-UI-43)
  bool graphDragging() const { return drag_axis_ == kDragTime; }
  // 가로로 끄는데 기록이 한 화면보다 짧아 움직일 곳이 없음 → 화면에 "기록이 짧아 이동 없음" (DEC-UI-44)
  bool graphDragBlocked() const { return graphDragging() && graphMaxOffset() == 0; }
  // 기간마다 지금 모인 점 수 (hist::Recorder::size)와 지금까지 넣은 점 수 (Recorder::pushed, 0 = 모름).
  // main이 터치를 읽을 때마다 알려 줌. 끄는 중 새 점이 들어오면 그만큼 offset을 늘려 그래프가 손가락 밑에서 안 튐
  void setGraphAvailable(int period, int n, uint32_t pushed = 0);
  void setVoltAvailable(int period, int n, uint32_t pushed);  // 같은 것, 전압 그래프 기간
  int scroll() const { return page_ == Page::Menu ? menu_scroll_ : scroll_; }  // 센서 값·메뉴 목록
  int frcPpm() const { return frc_ppm_; }
  int altitudeEdit() const { return altitude_edit_; }
  const Settings& settings() const { return settings_; }

  // 경고 기준 편집 상태
  int thresholdEditItem() const { return thr_item_; }
  const Threshold& thresholdEdit() const { return thr_edit_; }
  int thresholdEditBox() const { return thr_box_; }  // touch_layout thresholdBox 번호
  ThresholdError thresholdEditError() const { return thr_err_; }

  // 보정 오프셋: 저장 값 (main이 설정에서 옮겨 줌, 편집 중인 값은 그대로)과 편집 상태
  void replaceOffsets(const Offsets& o) { offsets_ = o; }
  const Offsets& offsets() const { return offsets_; }
  int offsetEditItem() const { return off_item_; }
  float offsetEdit() const { return off_edit_; }

  // 측정 설정·화면 칩: 저장 값 (main이 설정에서 옮겨 줌)
  void replaceTuning(const Tuning& t) { tuning_ = t; }
  const Tuning& tuning() const { return tuning_; }
  void replacePanel(const PanelChoice& p) { panel_ = p; }
  const PanelChoice& panelChoice() const { return panel_; }
  const PanelChoice& panelEdit() const { return panel_edit_; }  // 고르는 중 (열 때 저장 값)
  // 빌드가 정한 칩·색 반전 (build_flags AQ_TFT_FORCE_*·AQ_TFT_INVERT_FLIP)은 고를 수 없음
  void setPanelLocked(bool panel, bool invert) { panel_locked_ = panel; invert_locked_ = invert; }
  bool panelLocked() const { return panel_locked_; }
  bool invertLocked() const { return invert_locked_; }
  bool panelCanApply() const { return !(panel_edit_ == panel_); }
  // 원격 제어: 허용 여부 (설정), 진행 중인 동작 (main이 그리기 전마다, 바뀌었으면 true)
  // chosen: 메뉴에서 정한 적 있음. 정한 적 없으면 (빌드 기본값) 지금과 같은 쪽을 눌러도 저장
  void replaceRemoteAllowed(bool on, bool chosen) {
    remote_allowed_ = on;
    remote_chosen_ = chosen;
  }
  bool remoteAllowed() const { return remote_allowed_; }
  bool setRemote(const RemoteView& v) {
    if (sameRemote(v, remote_)) return false;
    remote_ = v;
    return true;
  }
  const RemoteView& remote() const { return remote_; }
  // 스마트싱스 연결 방식 (st_view.h). available = 직결 SDK가 든 빌드. 부르지 않으면 늘 허브 방식, 메뉴도 예전 그대로.
  // main이 그리기 전마다, 바뀌었으면 true
  bool setStDirect(bool available, const st_mode::Status& v);
  bool stAvailable() const { return st_available_; }
  StView stDirect() const { return StView(st_, settings_.st_direct_enabled, st_lingering_); }
  uint8_t stMode() const { return !st_available_ ? kStModeHub : stModeValid(settings_.st_mode) ? settings_.st_mode : kStModeAuto; }
  // 직결 상태 화면에 [시각 설정]이 보이는지: 손으로 맞추면 나을 수 있는 오류일 때 (stClockMayHelp)
  bool stNeedsClock() const { return stClockMayHelp(stDirect(), time_synced_); }
  // 메뉴 줄 이름: 허브 연결 줄은 방식에 따라 바뀜, 나머지는 menuLabel
  const char* itemLabel(MenuItem item) const;
  // 제목줄 왼쪽 "< …"에 쓸 이름: 상태바에서 열었으면 메인, 다른 하위 화면에서 열었으면 그 화면
  const char* backLabel() const;
  // 화면 칩 확인 대기: 남은 초 (0 = 아님). 0보다 크면 확인 화면을 열고 붙잡음, 0이 되면 메인. 다시 그려야 하면 true.
  // main이 화면을 그리기 전마다 부름
  bool setPanelConfirm(int seconds_left);
  int panelConfirmSeconds() const { return panel_left_; }

  // 이 페이지에서 (x, y)가 2초 누름 버튼 위인지 (그리기: 진행 막대)
  bool isHoldButton(int x, int y) const;

 private:
  Action onTap(int x, int y);
  Action onAdjust(int x, int y, int mult);  // −/+ (탭 mult=1, 반복은 1 또는 10)
  Action onLongPress(int x, int y);
  // 화면별 누름 (onTap이 page_로 고름). 구현 파일은 menu.cpp 머리말
  bool tapBack();
  Action openItem(MenuItem item);
  Action tapMain(int x, int y);
  Action tapGraph(int x, int y);
  Action tapVoltageGraph(int x, int y);
  Action tapMenu(int x, int y);
  Action tapSensors(int x, int y);
  Action tapI2c(int x, int y);
  Action tapThresholds(int x, int y);
  Action tapTuning(int x, int y);
  Action tapRemote(int x, int y);
  Action tapPanelChip(int x, int y);
  Action tapPanelConfirm(int x, int y);
  Action tapOffsets(int x, int y);
  Action tapOffsetEdit(int x, int y);
  Action tapDisplay(int x, int y);
  Action tapTempSource(int x, int y);
  Action tapIgnore(int x, int y);
  Action tapSensorFn(int x, int y);
  Action tapFnChoice(int x, int y);
  Action tapMainLayout(int x, int y);
  Action tapSleep(int x, int y);
  Action tapCo2Set(int x, int y);
  Action tapCo2Confirm(int x, int y);
  Action tapAltitude(int x, int y);
  Action tapClock(int x, int y);
  Action tapEventLog(int x, int y);
  Action tapLogView(int x, int y);
  Action tapWifi(int x, int y);
  Action tapToken(int x, int y);
  Action tapStMode(int x, int y);
  Action tapStDirect(int x, int y);
  Action tapTouchCal(int x, int y);
  Action onThrEditTap(int x, int y);
  void adjustThreshold(int dir, int mult);
  void go(Page p);
  // 하위 화면에서 다른 하위 화면으로 (허브 연결 → 직결 상태 → 시각 설정). 뒤로는 연 곳으로
  void push(Page p);
  void leave(Page otherwise);  // 연 곳이 있으면 거기로, 없으면 otherwise
  struct Return {
    Page page;
    bool to_main;
  };
  static constexpr int kReturns = 2;
  Return ret_[kReturns] = {};
  int ret_n_ = 0;
  bool st_available_ = false;
  st_mode::Status st_;
  bool time_synced_ = false;  // setDeviceStatus
  bool st_lingering_ = false;  // 연결된 채 직결을 껐음 (저장 안 함: 재부팅하면 연결도 끊김)
  void startClockEdit();
  void clampScroll();
  bool menuTimeoutExempt() const;
  void startGlide();
  bool stepGlide(uint32_t now);
  int dragPoints(int px) const;  // 끈 거리(px) → 점 수 (반올림)

  Settings settings_;
  Page page_ = Page::Main;
  int graph_item_ = 0;
  int graph_period_ = 0;
  int graph_offset_ = 0;
  int volt_channel_ = 0, volt_period_ = 0;
  int sensors_scroll_ = 0;  // 전압 그래프에서 돌아올 때 센서 값 스크롤 자리
  // 기간 번호: 0~2 = 그래프, 3~5 = 전압 그래프
  static constexpr int kSlots = kPeriodCount + kVoltPeriodCount;
  int slot() const { return page_ == Page::VoltageGraph ? kPeriodCount + volt_period_ : graph_period_; }
  int viewPoints() const { return page_ == Page::VoltageGraph ? kVoltView : kGraphViewPoints[graph_period_]; }
  void setAvailable(int slot, int n, uint32_t pushed);
  int graph_avail_[kSlots] = {};
  uint32_t graph_pushed_[kSlots] = {};
  // 그래프 끌기 (DEC-UI-43): 첫 Drag에서 방향을 정함. 가로면 시간, 세로면 뗄 때 항목 (SwipeUp/Down)
  static constexpr int kDragNone = 0, kDragTime = 1, kDragItem = 2;
  int drag_axis_ = kDragNone;
  int drag_start_off_ = 0;  // 끌기 시작 때 offset
  int drag_raw_px_ = 0;     // 방향을 정한 뒤 손가락 가로 이동 합
  int drag_pos_px_ = 0;     // 떨림을 거른 위치 (방향을 바꿀 땐 kGraphJitterPx를 넘어야 따라감)
  int drag_dir_ = 0;        // 마지막으로 따라간 방향 (−1, 0, 1)
  // 관성 (B3): 최근 끌기 위치·시각 고리, 미끄러지는 속도(px/ms, 0 = 멈춤)·위치
  static constexpr int kVelSamples = 8;
  uint32_t vel_t_[kVelSamples] = {};
  int vel_px_[kVelSamples] = {};
  int vel_n_ = 0;
  float glide_v_ = 0.0f, glide_px_ = 0.0f;
  uint32_t glide_ms_ = 0;
  // 시간 (B1): 마지막 tick 시각, 마지막 입력 시각
  uint32_t now_ms_ = 0, last_input_ms_ = 0;
  bool pairing_active_ = false;
  int main_page_ = 0;
  void onGraphDrag(const touch::Event& ev);
  int scroll_ = 0;
  int menu_scroll_ = 0;  // 메뉴 목록 스크롤: 하위 화면에서 돌아와도 유지, 메인에서 열 때·일반 ↔ 개발자를 바꿀 때 0
  bool menu_dev_ = false;  // 개발자 메뉴: 하위 화면에서 돌아와도 유지, 메인에서 열 때·화면이 꺼질 때 일반
  int content_h_ = 0;
  int frc_ppm_ = kFrcDefaultPpm;
  int altitude_edit_ = 0;
  bool brightness_adjustable_ = true;
  bool wifi_setup_active_ = false;
  sensors::FunctionsView fn_;
  TempSource heat_source_ = TempSource::None;
  bool heat_usable_ = false;
  bool back_to_main_ = false;
  LocalDateTime clock_edit_;
  uint32_t epoch_ = 0, log_last_epoch_ = 0;
  int tz_offset_min_ = 540;  // main이 setDeviceStatus로 알려 줌
  LogState log_state_ = LogState::Off;
  bool log_fs_ok_ = false, log_has_data_ = false;
  LogRowsRequest log_req_;
  uint32_t log_total_ = 0;
  void reloadLog();     // 맨 위부터 새로 읽기 (들어올 때, 필터·정렬을 누를 때)
  void moveLogWindow(); // 스크롤에 맞춰 읽을 쪽을 옮김
  Tuning tuning_;
  bool remote_allowed_ = false, remote_chosen_ = false;
  RemoteView remote_;
  PanelChoice panel_, panel_edit_;
  int panel_left_ = 0;
  bool panel_locked_ = false, invert_locked_ = false;
  Offsets offsets_;
  int off_item_ = 0;
  float off_edit_ = 0.0f;
  int offsets_scroll_ = 0;  // 편집에서 돌아올 때 보정 목록 스크롤 자리
  int thr_item_ = 0;
  Threshold thr_edit_ = defaultThreshold(0);
  int thr_box_ = 0;
  ThresholdError thr_err_ = ThresholdError::None;
};

}  // namespace ui
