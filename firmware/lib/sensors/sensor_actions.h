// 메뉴 › 센서 › '센서 기능'의 접점 (0.4.1, 사용자 2026-12-25). 화면(lib/ui·src/display)과 드라이버(lib/sensors)가
// 이 형식만 같이 쓴다. 되돌리기 어려운 동작이라 2초 누름으로만 시작 (REQ-SYS-05), 자동 실행 금지.
#pragma once

#include <stdint.h>

namespace sensors {

enum class Action : uint8_t { None, Sen68FanClean, Sen68Reset, Sht45Heat, Scd41SelfTest, Scd41FactoryReset };
constexpr int kActionCount = 6;  // None 포함

// 한 번에 하나만 실행. Done·Failed는 다음 동작을 시작할 때까지 남음 (화면이 결과를 보여 줌)
enum class ActionState : uint8_t { Idle, Running, Done, Failed };
struct ActionStatus {
  Action action = Action::None;
  ActionState state = ActionState::Idle;
  uint32_t started_ms = 0, finished_ms = 0;
  uint16_t detail = 0;  // Scd41SelfTest: 센서가 준 값 (0 = 이상 없음, 0이 아니면 Failed)
};

// SEN68 상태 레지스터 비트 21(속도 경고)·4(0 RPM). RPM 값은 센서가 주지 않음
enum class FanState : uint8_t { Unknown, Ok, SpeedWarn, Stopped, Cleaning };

// SHT45 가열 뒤 값을 쓰지 않는 시간
constexpr uint32_t kSht45HoldMs = 5ul * 60 * 1000;

// SensorHub에 붙일 함수 (구현: 드라이버 구획)
//   bool actionAvailable(Action a) const;             // 센서가 응답하고 다른 동작이 없을 때
//   bool startAction(Action a, uint32_t now_ms);      // 시작했으면 true
//   const ActionStatus& actionStatus() const;
//   FanState fanState() const;
//   uint32_t sht45HoldLeftMs(uint32_t now_ms) const;  // 0 = 값을 써도 됨
//   void setScd41Fast(bool fast);  void setScd41Asc(bool on);

// 화면이 받는 값 (main이 SensorHub에서 채움). 화면 구획은 SensorHub를 직접 부르지 않는다
struct FunctionsView {
  bool available[kActionCount] = {};
  bool sen68_present = false, sht45_present = false, scd41_present = false;  // 없으면 줄을 흐리게
  ActionStatus status;
  FanState fan = FanState::Unknown;
  uint32_t fan_last_epoch = 0;  // 마지막 팬 청소 (0 = 모름)
  uint32_t sht45_hold_left_s = 0;
};

}  // namespace sensors
