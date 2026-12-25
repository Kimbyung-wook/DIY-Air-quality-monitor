#include "sensor_functions.h"

#include <stdio.h>

#include "settings_model.h"  // TempSourceMode

namespace ui {

using sensors::Action;
using sensors::ActionState;
using sensors::FanState;
using sensors::FunctionsView;

const char* fnRowLabel(FnRow r) {
  switch (r) {
    case FnRow::FanClean: return "팬 청소";
    case FnRow::Sen68Reset: return "센서 재부팅";
    case FnRow::Sht45Heat: return "가열 건조";
    case FnRow::SelfTest: return "자가 진단";
    case FnRow::Interval: return "측정 간격";
    case FnRow::Asc: return "CO2 자동 보정";
    case FnRow::FactoryReset: return "공장 초기화";
    default: return "?";
  }
}

const char* fnGroupLabel(int group) {
  static const char* const k[] = {"SEN68", "SHT45", "SCD41"};
  return group >= 0 && group < 3 ? k[group] : "?";
}

Action fnRowAction(FnRow r) {
  switch (r) {
    case FnRow::FanClean: return Action::Sen68FanClean;
    case FnRow::Sen68Reset: return Action::Sen68Reset;
    case FnRow::Sht45Heat: return Action::Sht45Heat;
    case FnRow::SelfTest: return Action::Scd41SelfTest;
    case FnRow::FactoryReset: return Action::Scd41FactoryReset;
    default: return Action::None;
  }
}

bool fnPresent(const FunctionsView& v, FnRow r) {
  switch (r) {
    case FnRow::FanClean:
    case FnRow::Sen68Reset: return v.sen68_present;
    case FnRow::Sht45Heat: return v.sht45_present;
    default: return v.scd41_present;
  }
}

namespace {
bool running(const FunctionsView& v) { return v.status.state == ActionState::Running; }
bool ownStatus(const FunctionsView& v, FnRow r) {
  const Action a = fnRowAction(r);
  return a != Action::None && v.status.action == a;
}
}  // namespace

bool fnRowEnabled(const FunctionsView& v, FnRow r) { return fnPresent(v, r) || (running(v) && ownStatus(v, r)); }

bool fnCanRun(const FunctionsView& v, Action a) {
  return a != Action::None && !running(v) && v.available[static_cast<int>(a)];
}

const char* fanStateLabel(FanState s) {
  switch (s) {
    case FanState::Ok: return "정상";
    case FanState::SpeedWarn: return "속도 이상";
    case FanState::Stopped: return "멈춤";
    case FanState::Cleaning: return "청소 중";
    default: return "모름";
  }
}

FnTone formatFnStatus(char* buf, size_t n, const FunctionsView& v, FnRow r) {
  if (n > 0) buf[0] = '\0';
  const bool own = ownStatus(v, r);
  const bool diag = r == FnRow::SelfTest;
  if (own && v.status.state == ActionState::Running) {
    snprintf(buf, n, "%s", r == FnRow::Sht45Heat ? "가열 중..." : r == FnRow::FanClean ? "청소 중..."
                           : diag                ? "진단 중..."
                                                 : "진행 중...");
    return FnTone::Busy;
  }
  if (own && v.status.state == ActionState::Failed) {
    if (!diag) snprintf(buf, n, "실패");
    else if (v.status.detail != 0) snprintf(buf, n, "결과: 이상 (0x%04X)", static_cast<unsigned>(v.status.detail));
    else snprintf(buf, n, "진단을 끝내지 못함");  // 센서가 결과를 주지 않음
    return FnTone::Bad;
  }
  if (r == FnRow::Sht45Heat && v.sht45_hold_left_s > 0) {
    const unsigned long s = v.sht45_hold_left_s;
    snprintf(buf, n, "남은 시간 %lu:%02lu", s / 60, s % 60);
    return FnTone::Busy;
  }
  if (own && v.status.state == ActionState::Done) {
    snprintf(buf, n, "%s", diag ? "결과: 정상" : "성공");
    return FnTone::Good;
  }
  return FnTone::None;
}

const char* fnBlockedText(const FunctionsView& v, FnRow r) {
  if (fnRowAction(r) == Action::None || fnCanRun(v, fnRowAction(r))) return nullptr;
  if (running(v)) return ownStatus(v, r) ? nullptr : "다른 동작 진행 중";
  return fnPresent(v, r) ? "지금은 실행할 수 없음" : "센서 응답 없음";
}

HeatNote heatDryNote(uint8_t mode, TempSource source, bool usable) {
  static const char* const kNoTemp = "5분 동안 온습도 표시 안됨.";
  if (mode == kTempSht45) return HeatNote{kNoTemp, nullptr};
  if (usable && source == TempSource::Sen68)
    return HeatNote{mode == kTempSen68 ? "온습도는 SEN68 값으로 표시" : "온습도는 자동(SEN68) 값으로 표시", nullptr};
  if (usable && source == TempSource::Scd41)
    return HeatNote{mode == kTempScd41 ? "온습도는 SCD41 값으로 표시" : "온습도는 자동(SCD41) 값으로 표시", nullptr};
  return HeatNote{"가용센서 없음.", kNoTemp};  // 한 줄이면 240px를 넘음
}

void formatLocalDateTime(char* buf, size_t n, uint32_t epoch, int tz_offset_min) {
  if (epoch == 0) {
    snprintf(buf, n, "모름");
    return;
  }
  const int64_t t = static_cast<int64_t>(epoch) + static_cast<int64_t>(tz_offset_min) * 60;
  const int32_t mins = static_cast<int32_t>((t % 86400) / 60);
  // 1970-01-01부터의 날 수 → 월·일 (3월 1일을 해의 처음으로 놓는 계산, 그레고리력)
  const int32_t z = static_cast<int32_t>(t / 86400) + 719468;
  const int32_t doe = z % 146097;
  const int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int32_t mp = (5 * doy + 2) / 153;
  const int day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  const int month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  snprintf(buf, n, "%02d-%02d %02d:%02d", month, day, static_cast<int>(mins / 60), static_cast<int>(mins % 60));
}

}  // namespace ui
