#include "ui_logic.h"

#include "clock_edit.h"

#include <math.h>
#include <stdio.h>

namespace ui {

namespace {

Grade byThresholds(float v, float good, float moderate, float bad) {
  if (isnan(v) || v < 0.0f) return Grade::Unknown;
  const float r = roundf(v);  // 기준표가 정수 구간이라 반올림 후 비교
  if (r <= good) return Grade::Good;
  if (r <= moderate) return Grade::Moderate;
  if (r <= bad) return Grade::Bad;
  return Grade::VeryBad;
}

}  // namespace

Grade gradePm25(float v) { return byThresholds(v, 15, 35, 75); }
Grade gradePm10(float v) { return byThresholds(v, 30, 80, 150); }
Grade gradeCo2(float v) { return byThresholds(v, 1000, 2000, 5000); }

const char* gradeLabel(Grade g) {
  switch (g) {
    case Grade::Good: return "좋음";
    case Grade::Moderate: return "보통";
    case Grade::Bad: return "나쁨";
    case Grade::VeryBad: return "매우나쁨";
    default: return "--";
  }
}

uint16_t gradeColor565(Grade g) {
  switch (g) {
    case Grade::Good: return 0x1C9F;      // 파랑 (30,144,255)
    case Grade::Moderate: return 0x064A;  // 초록 (0,200,83)
    case Grade::Bad: return 0xFD00;       // 주황 (255,160,0)
    case Grade::VeryBad: return 0xE145;   // 빨강 (230,40,40)
    default: return 0x8410;               // 회색
  }
}

uint32_t brightnessToDuty(float brightness, uint8_t bits) {
  const uint32_t max = (1u << bits) - 1;
  if (!(brightness > 0.0f)) return 0;
  if (brightness >= 1.0f) return max;
  return static_cast<uint32_t>(lroundf(brightness * max));
}

void ScreenPower::wake(uint32_t now_ms) {
  on_ = true;
  last_activity_ms_ = now_ms;
}

bool ScreenPower::onUserInput(uint32_t now_ms) {
  const bool was_off = !on_;
  wake(now_ms);
  return was_off;
}

void ScreenPower::update(uint32_t now_ms, bool sleeping) {
  if (p_.always_on && !sleeping) {
    wake(now_ms);  // 상시 켜기를 끄면 그 순간부터 유지 시간이 흐른다
    return;
  }
  if (on_ && now_ms - last_activity_ms_ >= p_.timeout_ms) on_ = false;
}

void formatFixed(char* buf, size_t n, float v, int decimals) {
  if (n == 0) return;
  if (!isfinite(v)) {
    snprintf(buf, n, "--");
    return;
  }
  snprintf(buf, n, "%.*f", decimals, static_cast<double>(v));
}

void formatWarmLeft(char* buf, size_t n, int left_s) {
  if (n == 0) return;
  if (left_s <= 0) {
    buf[0] = '\0';
    return;
  }
  snprintf(buf, n, "예열 %d:%02d", left_s / 60, left_s % 60);
}

void formatUptime(char* buf, size_t n, uint32_t s) {
  if (n == 0) return;
  const unsigned long d = s / 86400, h = (s % 86400) / 3600, m = (s % 3600) / 60;
  if (s < 60) snprintf(buf, n, "%lus", static_cast<unsigned long>(s));
  else if (s < 3600) snprintf(buf, n, "%lum", m);
  else if (s < 86400) snprintf(buf, n, "%luh%lum", h, m);
  else snprintf(buf, n, "%lud%luh", d, h);
}

void formatClock(char* buf, size_t n, bool synced, uint32_t epoch, int tz_offset_min) {
  if (n == 0) return;
  if (!synced || epoch == 0) {
    snprintf(buf, n, "--:--:--");
    return;
  }
  const int64_t local = static_cast<int64_t>(epoch) + static_cast<int64_t>(tz_offset_min) * 60;
  const int64_t day = ((local % 86400) + 86400) % 86400;
  snprintf(buf, n, "%02d:%02d:%02d", static_cast<int>(day / 3600), static_cast<int>(day % 3600 / 60),
           static_cast<int>(day % 60));
}

void formatDateClock(char* buf, size_t n, bool synced, uint32_t epoch, int tz_offset_min) {
  if (n == 0) return;
  buf[0] = '\0';
  if (!synced || epoch == 0) return;
  const LocalDateTime t = localDateTime(epoch, tz_offset_min);
  snprintf(buf, n, "%02d.%02d.%02d/%02d:%02d:%02d", t.year % 100, t.month, t.day, t.hour, t.minute, static_cast<int>(epoch % 60));
}

int logUsedPct(uint32_t bytes, uint32_t cap_bytes) {
  if (bytes == 0 || cap_bytes == 0) return 0;
  const uint64_t pct = static_cast<uint64_t>(bytes) * 100 / cap_bytes;
  return pct < 1 ? 1 : (pct > 100 ? 100 : static_cast<int>(pct));
}

void formatHhmm(char* buf, size_t n, int minutes) {
  snprintf(buf, n, "%02d:%02d", (minutes / 60) % 24, minutes % 60);
}

void formatLocalClockTz(char* buf, size_t n, bool synced, uint32_t epoch, int tz_offset_min) {
  if (n == 0) return;
  const int lm = localMinuteOfDay(synced ? epoch : 0, tz_offset_min);
  if (lm < 0) {
    snprintf(buf, n, "모름 (허브 시각 전)");
    return;
  }
  const int tz = tz_offset_min;
  const int a = tz < 0 ? -tz : tz;
  if (a % 60 == 0)
    snprintf(buf, n, "%02d:%02d (UTC%c%d)", lm / 60, lm % 60, tz < 0 ? '-' : '+', a / 60);
  else
    snprintf(buf, n, "%02d:%02d (UTC%c%d:%02d)", lm / 60, lm % 60, tz < 0 ? '-' : '+', a / 60, a % 60);
}

void formatFanClean(char* buf, size_t n, bool known, bool running, bool ever, uint32_t since_s, int days) {
  char cycle[20];
  if (days > 0) snprintf(cycle, sizeof cycle, "%d일 주기", days);
  else snprintf(cycle, sizeof cycle, "자동 끔");
  if (!known) {
    snprintf(buf, n, "-");
  } else if (running) {
    snprintf(buf, n, "세정 중 · %s", cycle);
  } else if (!ever) {
    snprintf(buf, n, "기록 없음 · %s", cycle);
  } else {
    // 기기 정보 칸(kr12, x 90~240 = 150 px)에 들어가게 짧게 (2026-12-05): 하루 넘으면 일, 아니면 시간만
    if (since_s >= 86400)
      snprintf(buf, n, "%lu일 전 · %s", static_cast<unsigned long>(since_s / 86400), cycle);
    else
      snprintf(buf, n, "%lu시간 전 · %s", static_cast<unsigned long>(since_s / 3600), cycle);
  }
}

int wifiBars(bool connected, int rssi_dbm) {
  if (!connected) return -1;
  if (rssi_dbm >= -60) return 3;
  if (rssi_dbm >= -70) return 2;
  if (rssi_dbm >= -80) return 1;
  return 0;
}

LinkIcon wifiIconState(bool wifi_enabled, bool connected, bool setup_active) {
  if (!wifi_enabled || setup_active) return LinkIcon::Off;
  return connected ? LinkIcon::Up : LinkIcon::Down;
}

LinkIcon hubIconState(bool hub_enabled, bool wifi_enabled, bool hub_online) {
  if (!hub_enabled || !wifi_enabled) return LinkIcon::Off;
  return hub_online ? LinkIcon::Up : LinkIcon::Down;
}

void LinkWait::update(uint32_t now_ms, bool on, bool connected) {
  if (!seen_) {
    seen_ = true;
    since_ms_ = 0;  // 처음 볼 때 켬이면 부팅 때부터 켠 것 (millis 0)
  } else if (on && !on_) {
    since_ms_ = now_ms;  // 끔 → 켬: 다시 기다림
  }
  if (!on) ever_ = false;
  on_ = on;
  if (on && connected) ever_ = true;
}

LinkStatus wifiLinkStatus(bool wifi_enabled, bool has_ssid, bool connected, bool waiting) {
  if (!wifi_enabled) return LinkStatus::Off;
  if (!has_ssid) return LinkStatus::NeedsSetup;
  if (connected) return LinkStatus::Connected;
  return waiting ? LinkStatus::On : LinkStatus::Disconnected;
}

LinkStatus hubLinkStatus(bool hub_enabled, bool registered, bool wifi_enabled, bool hub_online, bool waiting) {
  if (!hub_enabled) return LinkStatus::Off;
  if (!registered) return LinkStatus::NeedsSetup;
  if (!wifi_enabled) return LinkStatus::Disconnected;
  if (hubIconState(hub_enabled, wifi_enabled, hub_online) == LinkIcon::Up) return LinkStatus::Connected;
  return waiting ? LinkStatus::On : LinkStatus::Disconnected;
}

const char* linkStatusShort(LinkStatus st) {
  switch (st) {
    case LinkStatus::Off: return "꺼짐";
    case LinkStatus::On: return "켜짐";
    case LinkStatus::NeedsSetup: return "설정 필요";
    case LinkStatus::Disconnected: return "연결 안 됨";
    case LinkStatus::Connected: return "연결됨";
  }
  return "?";
}

const char* wifiStatusText(LinkStatus st) {
  switch (st) {
    case LinkStatus::Off: return "꺼짐";
    case LinkStatus::On: return "켜짐";
    case LinkStatus::NeedsSetup: return "켜짐 / 설정 필요";
    case LinkStatus::Disconnected: return "켜짐 / 연결 안 됨";
    case LinkStatus::Connected: return "켜짐 / 연결됨";
  }
  return "?";
}

const char* hubStatusText(LinkStatus st, bool wifi_enabled) {
  if (st == LinkStatus::Off) return "꺼짐 · 앱에서 오프라인";
  if (st == LinkStatus::Disconnected && !wifi_enabled) return "켜짐 / Wi-Fi 꺼짐";
  return wifiStatusText(st);
}

bool hubOnline(uint32_t now_ms, bool ever_polled, uint32_t last_poll_ms, uint32_t window_ms) {
  const uint32_t d = now_ms - last_poll_ms;  // 폴링 시각이 이번 loop의 now보다 조금 늦으면 음수 → 방금 폴링
  return ever_polled && (static_cast<int32_t>(d) < 0 || d <= window_ms);
}

void HubLink::onPoll(uint32_t now_ms) {
  if (polled_) interval_ms_ = now_ms - last_ms_;
  polled_ = true;
  last_ms_ = now_ms;
}

uint32_t HubLink::windowMs() const {
  const uint64_t w = static_cast<uint64_t>(interval_ms_) * 2;
  if (w < kMinWindowMs) return kMinWindowMs;
  return w > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<uint32_t>(w);
}

int localMinuteOfDay(uint32_t utc_epoch, int tz_offset_min) {
  if (utc_epoch == 0) return -1;
  const int64_t local = static_cast<int64_t>(utc_epoch) + static_cast<int64_t>(tz_offset_min) * 60;
  int64_t sec = local % 86400;
  if (sec < 0) sec += 86400;
  return static_cast<int>(sec / 60);
}

bool inSleepWindow(const SleepSchedule& s, uint32_t utc_epoch, int tz_offset_min) {
  if (!s.enabled) return false;
  const int m = localMinuteOfDay(utc_epoch, tz_offset_min);
  if (m < 0 || s.start_min == s.end_min) return false;
  if (s.start_min < s.end_min) return m >= s.start_min && m < s.end_min;
  return m >= s.start_min || m < s.end_min;  // 자정 넘김
}

}  // namespace ui
