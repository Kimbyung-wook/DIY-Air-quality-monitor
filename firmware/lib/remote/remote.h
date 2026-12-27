// 원격 제어 (POST /api/control, 0.4.2 사용자 2026-12-27): 센서 동작에 따른 전원 변동을 PC에서 시험하려고
// 센서 측정·화면·밝기·Wi-Fi 송신을 잠깐 바꾼다. 하드웨어 무관 규칙만 (native 시험). 실제 동작은 src/app/remote_ctl.
//
// 허용: 개발자 메뉴 '원격 제어' (cfg::Config::remote_allowed, 기본 금지, 기기 메뉴에서만). 금지면 403 remote_disabled.
// 임시 상태 (Hold): 센서 멈춤 셋·화면 켬/끔·밝기·Wi-Fi 조용. hold_s(기본 60, 최대 300; Wi-Fi 1~20, 기본 10) 뒤 저절로 평소.
//   같은 명령을 다시 보내면 시간만 새로. *_start = 그 멈춤 끝, release = 모두 끝. 금지로 바꾸거나 재부팅해도 바로 평소
//   (재부팅은 RAM 상태라 저절로). NVS에 저장하지 않음
// 한 번 동작 (OneShot): sen68_fan_clean·sht45_heat·scd41_self_test = 메뉴 '센서 기능'과 같은 길
// 넣지 않음 (REQ-SYS-05): CO2 FRC, 공장 초기화 (기기·SCD41), 토큰·Wi-Fi 설정, 재부팅
// 409 busy: 센서 기능이 진행 중 / 한 번 동작의 센서를 멈춘 중 / 멈추려는 센서가 동작 중 (판단은 app이 SensorHub로)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace remote {

enum class Cmd : uint8_t {
  None,
  Sen68Stop, Sen68Start, Scd41Stop, Scd41Start, Sht45Stop, Sht45Start,
  Sen68FanClean, Sht45Heat, Scd41SelfTest,
  ScreenOn, ScreenOff, Brightness, WifiQuiet, Release,
};
constexpr int kCmdCount = 15;  // None 포함

// 임시 상태 (비트 = 1 << Hold)
enum Hold : uint8_t { kSen68Stop, kScd41Stop, kSht45Stop, kScreen, kBrightness, kWifiQuiet, kHoldCount };
constexpr uint8_t holdBit(Hold h) { return static_cast<uint8_t>(1u << h); }

constexpr uint32_t kDefaultHoldS = 60, kMaxHoldS = 300;
constexpr uint32_t kDefaultWifiQuietS = 10, kMaxWifiQuietS = 20;

const char* cmdName(Cmd c);    // "sen68_stop" … (API 이름), None이면 ""
bool cmdFromName(const char* s, Cmd* out);
const char* holdName(Hold h);  // "sen68_stop" "scd41_stop" "sht45_stop" "screen" "brightness" "wifi_quiet"

struct Request {
  Cmd cmd = Cmd::None;
  uint32_t hold_s = 0;  // 0 = 기본
  int value = -1;       // brightness 0~100
};

// 명령이 하는 일
struct Effect {
  uint8_t begin = 0;      // 시작(또는 시간만 새로)할 임시 상태
  uint8_t end = 0;        // 끝낼 임시 상태 (지금 켜진 것만)
  Cmd oneshot = Cmd::None;  // 한 번 동작
  uint32_t hold_ms = 0;   // begin의 유지 시간
  int value = -1;         // kScreen: 1 켬 / 0 끔, kBrightness: 0~100
};

enum class Check : uint8_t { Ok, BadValue };

// 요청 → 할 일 (상태는 안 바꿈). hold_s·value 범위 밖이면 BadValue
Check plan(const Request& r, uint8_t active_mask, Effect* out);

class Controller {
 public:
  // plan이 Ok이고 app이 실제로 해냈을 때 상태에 반영
  void commit(const Effect& e, uint32_t now_ms);
  // 시간이 지난 임시 상태를 끝내고 그 비트를 돌려줌 (app이 평소로 되돌림)
  uint8_t expire(uint32_t now_ms);
  // 모두 끝 (금지로 바꿈·release). 켜져 있던 비트
  uint8_t releaseAll();

  uint8_t activeMask() const { return mask_; }
  bool active(Hold h) const { return (mask_ & holdBit(h)) != 0; }
  int value(Hold h) const { return value_[h]; }
  uint32_t leftMs(Hold h, uint32_t now_ms) const;
  // 켜진 것 가운데 가장 늦게 끝나는 것까지 남은 초 (올림, 0 = 없음)
  uint32_t leftS(uint32_t now_ms) const;
  // 켜진 임시 상태 이름을 쉼표로 (화면·로그용). 쓴 길이
  size_t activeNames(char* out, size_t cap) const;

 private:
  uint8_t mask_ = 0;
  uint32_t until_ms_[kHoldCount] = {};
  int value_[kHoldCount] = {};
};

}  // namespace remote
