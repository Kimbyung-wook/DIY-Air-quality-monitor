// 허브: 허브 연결 끔 판정·푸시 큐·센서 오류 감시·허브 연결 창 (net_logic.cpp에서 나눔, 리팩토링 3단계)
#include "net_logic.h"

#include <stdio.h>
#include <string.h>

namespace net {

// --- 허브 연결 끔 (B11) -----------------------------------------------------------------

bool hubRequestBlocked(bool hub_enabled, const char* hub_host, const char* remote_ip, const char* path) {
  if (hub_enabled) return false;
  if (path != nullptr && (strcmp(path, "/api/subscribe") == 0 || strcmp(path, "/api/pair") == 0)) return true;
  return hub_host != nullptr && hub_host[0] != '\0' && remote_ip != nullptr && strcmp(hub_host, remote_ip) == 0;
}

// --- PushQueue ---------------------------------------------------------------------

void PushQueue::push(const char* event, const char* value, uint32_t ts, uint32_t now_ms) {
  if (n_ == kCap) {
    for (int i = 1; i < n_; ++i) q_[i - 1] = q_[i];
    --n_;
  }
  PushEvent& e = q_[n_++];
  e = PushEvent();
  snprintf(e.event, sizeof e.event, "%s", event);
  snprintf(e.value, sizeof e.value, "%s", value);
  e.ts = ts;
  e.next_ms = now_ms;
}

const PushEvent* PushQueue::due(uint32_t now_ms) const {
  if (n_ == 0) return nullptr;
  return static_cast<int32_t>(now_ms - q_[0].next_ms) >= 0 ? &q_[0] : nullptr;
}

void PushQueue::result(bool ok, uint32_t now_ms) {
  if (n_ == 0) return;
  PushEvent& e = q_[0];
  ++e.tries;
  if (ok || e.tries >= 2) {
    for (int i = 1; i < n_; ++i) q_[i - 1] = q_[i];
    --n_;
  } else {
    e.next_ms = now_ms + kRetryMs;
  }
}

uint8_t SensorErrorWatcher::update(const ui::SensorState* st) {
  uint8_t bits = 0;
  for (int i = 0; i < ui::kSensorCount; ++i) {
    if (started_ && st[i] == ui::SensorState::Error && last_[i] != ui::SensorState::Error) bits |= 1u << i;
    last_[i] = st[i];
  }
  started_ = true;
  return bits;
}

bool PairWindow::isOpen(uint32_t now_ms) {
  if (open_ && now_ms - since_ms_ >= kOpenMs) open_ = false;
  return open_;
}

int32_t PairWindow::secondsLeft(uint32_t now_ms) {
  if (!isOpen(now_ms)) return 0;
  return static_cast<int32_t>((kOpenMs - (now_ms - since_ms_) + 999) / 1000);
}

bool PairWindow::take(uint32_t now_ms) {
  if (!isOpen(now_ms)) return false;
  open_ = false;
  done_ = true;
  done_ms_ = now_ms;
  return true;
}

bool PairWindow::recentlyPaired(uint32_t now_ms) {
  if (done_ && now_ms - done_ms_ >= kDoneShowMs) done_ = false;
  return done_;
}

}  // namespace net
