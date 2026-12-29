// st_select.h 설명
#include "st_select.h"

namespace st_mode {

namespace {
constexpr uint8_t kAuto = 0, kHub = 1, kDirect = 2;  // ui::kStModeAuto·Hub·Direct (settings_model.h와 같음, 시험이 확인)
// 지난 시간. 폴링 시각(콜백의 millis())이 이번 loop의 now보다 몇 ms 늦을 수 있음 → 0으로
// (전에는 거꾸로 빼서 49일이 되어, 허브가 정상인데 자동이 부팅 10분 뒤 직결로 넘어감. aqmon-f9d0 2026-12-29)
uint32_t elapsed(uint32_t now_ms, uint32_t then_ms) {
  const uint32_t d = now_ms - then_ms;
  return static_cast<int32_t>(d) < 0 ? 0 : d;
}
}  // namespace

void Selector::trackHub(uint32_t now_ms, const Inputs& in) {
  if (in.wifi_up && !wifi_was_up_) {  // Wi-Fi가 새로 이어짐: 조용한 시간을 여기부터 셈
    wifi_up_ms_ = now_ms;
    streak_ = false;
  }
  wifi_was_up_ = in.wifi_up;
  // 새 폴링 = HubLink의 마지막 폴링 시각이 바뀜
  if (in.hub_ever_polled && (!seen_poll_ || in.hub_last_poll_ms != last_poll_ms_)) {
    const uint32_t t = in.hub_last_poll_ms;
    if (!streak_ || !seen_poll_ || t - last_poll_ms_ > kPollGapMs) {
      streak_ = true;
      streak_start_ms_ = t;
    }
    seen_poll_ = true;
    last_poll_ms_ = t;
  }
  if (streak_ && seen_poll_ && elapsed(now_ms, last_poll_ms_) > kPollGapMs) streak_ = false;  // 폴링이 끊김

  if (in.mode != kAuto || !in.sdk_built) {
    engaged_ = false;
    return;
  }
  if (!engaged_) {
    if (!in.wifi_up) return;
    const uint32_t since_wifi = elapsed(now_ms, wifi_up_ms_);
    const uint32_t since_poll = seen_poll_ ? elapsed(now_ms, last_poll_ms_) : since_wifi;
    const uint32_t quiet = since_poll < since_wifi ? since_poll : since_wifi;
    if (quiet >= kAutoQuietMs) engaged_ = true;
  } else if (streak_ && last_poll_ms_ - streak_start_ms_ >= kAutoBackMs) {
    engaged_ = false;  // 허브가 5분 넘게 이어서 폴링 → 허브로 (직결은 보내기만 멈춤)
  }
}

bool Selector::retryWaiting(uint32_t now_ms) const {
  return retry_ && static_cast<int32_t>(retry_at_ms_ - now_ms) > 0;
}

Action Selector::tick(uint32_t now_ms, const Inputs& in) {
  trackHub(now_ms, in);
  Action a;
  st_.mode = in.mode;
  st_.retry_in_s = 0;
  st_.time = in.time;
  st_.time_from_server = in.time_from_server;
  st_.time_from = in.time_from;
  st_.time_error = in.time_error;

  const bool want =
      in.sdk_built && in.direct_enabled && (in.mode == kDirect || (in.mode == kAuto && engaged_));
  want_ = want;
  const bool started = in.run != Run::NotStarted;

  if (!in.sdk_built) {
    st_.direct = Direct::NoSdk;
  } else if (!in.direct_enabled && in.mode != kHub) {
    st_.direct = Direct::Disabled;  // 자동 = 허브만, 직결 = 아무 데도 안 보냄 (허브로 안 넘어감, cfg::hubActive)
  } else if (!want) {
    st_.direct = started && (in.run == Run::Connected || in.run == Run::Connecting || in.run == Run::Disconnected)
                     ? Direct::Paused
                     : Direct::Off;
    if (started && (in.run == Run::Deleted || in.run == Run::Failed)) st_.direct = Direct::Error;
    // 자동에서 허브를 쓰며 쉬는 중: 등록 값이 없으면 '등록 필요' (화면이 '준비됨'과 구별, Off는 등록 값이 있을 때만)
    if (!started && in.mode == kAuto && !in.cred_ok) st_.direct = Direct::NeedCred;
  } else if (started) {
    switch (in.run) {
      case Run::Connected: st_.direct = in.wifi_up ? Direct::Connected : Direct::NoWifi; break;
      case Run::Connecting:
      case Run::Disconnected:
        st_.direct = !in.wifi_up ? Direct::NoWifi : in.time_error ? Direct::Error : Direct::Connecting;
        break;
      default: st_.direct = Direct::Error; break;  // 앱에서 삭제·시작 실패: 다시 쓰려면 재부팅 (자동 재부팅 안 함)
    }
    a.send = in.run == Run::Connected && in.wifi_up;
  } else if (!in.cred_ok) {
    st_.direct = Direct::NeedCred;  // 등록 값이 없으면 시도 안 함
  } else if (!in.wifi_up) {
    st_.direct = Direct::NoWifi;
  } else if (in.ota_pending) {
    st_.direct = Direct::OtaPending;  // 메모리를 많이 써서 새 펌웨어 확인 판단을 흐리지 않게
  } else if (retryWaiting(now_ms)) {
    st_.direct = retry_reason_;
    st_.retry_in_s = (retry_at_ms_ - now_ms + 999) / 1000;
  } else {
    st_.direct = retry_ ? retry_reason_ : Direct::Connecting;
    a.start = true;
  }

  // hub_online은 허브 길이 켜져 있을 때만 참 (부르는 쪽: cfg::hubActive && HubLink::online)
  st_.path = a.send ? Path::Direct : in.hub_online ? Path::Hub : Path::None;
  return a;
}

void Selector::onStartResult(uint32_t now_ms, StartResult r) {
  if (r == StartResult::Ok) {
    retry_ = false;
    retry_gap_ms_ = 0;
    st_.direct = Direct::Connecting;
    return;
  }
  if (r == StartResult::NoCred) {  // 다음 tick에 cred_ok가 false로 들어오면 '등록 필요'
    st_.direct = Direct::NeedCred;
    return;
  }
  retry_gap_ms_ = retry_gap_ms_ == 0 ? kRetryFirstMs : (retry_gap_ms_ >= kRetryMaxMs / 2 ? kRetryMaxMs : retry_gap_ms_ * 2);
  retry_ = true;
  retry_at_ms_ = now_ms + retry_gap_ms_;
  retry_reason_ = r == StartResult::NoMemory ? Direct::NoMemory : Direct::Error;
  st_.direct = retry_reason_;
  st_.retry_in_s = (retry_gap_ms_ + 999) / 1000;
}

}  // namespace st_mode
