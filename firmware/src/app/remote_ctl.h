// 원격 제어 (0.4.2 사용자 2026-12-27 "센서 작동에 따른 전원 변동을 분석하기 위해 센서를 제어할 수 있는 기능"):
// POST /api/control을 실제 센서·화면·무선에 적용하고, 시간이 지나면 되돌림. 규칙(이름·범위·남은 시간)은 lib/remote (native 시험).
//   허용/금지 = cfg::remoteAllowed(config) (remote_mode 안 정함이면 빌드 기본값, 개발자 메뉴에서만). 금지로 바뀌면 다음 loop에 모두 되돌림.
//   재부팅하면 임시 상태는 없음 (저장 안 함).
//   I2C 사건 기록에 remote 줄 (시작·끝·시간 초과·해제) → /api/i2c_log·점검 기록에서 전압 표본과 시각을 맞춤.
// 화면(fw-ui)이 쓰는 것:
//   허용 여부   cfg::remoteAllowed(g_settings.config()) (바꾸기: c.remote_mode = cfg::kRemoteDeny·kRemoteAllow → g_settings.change)
//   지금 켜진 것 app::remoteActiveMask() (비트 = remote::Hold, remote::holdName), app::remoteActiveNames(buf, n) "sen68_stop,screen"
//   남은 초     app::remoteLeftS(millis()) (가장 늦게 끝나는 것, 올림, 0 = 없음)
//   main이 쓰는 것: remoteScreen() (-1 없음 / 0 끔 / 1 켬), remoteBrightnessPct() (-1 없음), remoteEnd(kScreen) (끈 화면을 누름)
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "api.h"
#include "remote.h"

namespace sensors {
class SensorHub;
}

namespace app {

class SettingsCtl;

void remoteBegin(SettingsCtl* settings, sensors::SensorHub* hub);
// ApiBackend::control (토큰·허용은 api::Service가 먼저 봄)
api::ControlResult remoteControl(const remote::Request& req, uint32_t now_ms, api::ControlReply* out);
// loop마다: 금지로 바뀌면 모두 되돌림, 시간 지난 것 되돌림, wifi_quiet 늦춘 시작 (HTTP 답을 보낸 뒤)
void remotePoll(uint32_t now_ms);
// 하나 끝 (release와 같게 기록)
void remoteEnd(remote::Hold h, uint32_t now_ms);
// 모두 평소로 (메뉴 [지금 멈추기], release와 같게 기록)
void remoteReleaseAll(uint32_t now_ms);
// 임시 상태 하나의 남은 초 (올림, 켜져 있지 않으면 0). 화면 목록: kHoldCount개를 돌며 remoteActiveMask()의 비트로 거름
uint32_t remoteHoldLeftS(remote::Hold h, uint32_t now_ms);

uint8_t remoteActiveMask();
uint32_t remoteLeftS(uint32_t now_ms);
size_t remoteActiveNames(char* out, size_t cap);
int remoteScreen();
int remoteBrightnessPct();

}  // namespace app
