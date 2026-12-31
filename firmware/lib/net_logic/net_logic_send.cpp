// 제한 시간 송신·송신 통계·로그 줄이기·푸시 요청 머리·HTTP 상태 줄 (net_logic.cpp에서 나눔, 리팩토링 3단계)
#include "net_logic.h"

#include <stdio.h>
#include <string.h>

namespace net {

// --- 제한 시간 송신 (0.3.2) ---
BoundedSend::Next BoundedSend::begin(size_t total, uint32_t now_ms, uint32_t budget_ms) {
  total_ = total;
  sent_ = 0;
  start_ms_ = now_ms;
  budget_ms_ = budget_ms;
  return total == 0 ? Next::Done : Next::Write;
}

BoundedSend::Next BoundedSend::onResult(long res, bool would_block, uint32_t now_ms) {
  if (res > 0) {
    sent_ += static_cast<size_t>(res);
    if (sent_ >= total_) {
      sent_ = total_;
      return Next::Done;
    }
    // 일부만 나감: 예산 안이면 이어서
    return (now_ms - start_ms_ >= budget_ms_) ? Next::GiveUpTimeout : Next::Write;
  }
  if (res < 0 && !would_block) return Next::GiveUpError;
  return (now_ms - start_ms_ >= budget_ms_) ? Next::GiveUpTimeout : Next::Wait;
}

uint32_t BoundedSend::waitMs(uint32_t now_ms) const {
  const uint32_t used = now_ms - start_ms_;
  if (used >= budget_ms_) return 0;
  const uint32_t left = budget_ms_ - used;
  return left < kWaitSliceMs ? left : kWaitSliceMs;
}

void SendStats::count(BoundedSend::Next n) {
  switch (n) {
    case BoundedSend::Next::Done: ++ok; break;
    case BoundedSend::Next::GiveUpTimeout: ++timeout; break;
    case BoundedSend::Next::GiveUpError: ++error; break;
    default: break;
  }
}

bool LogThrottle::allow(uint32_t now_ms, uint32_t* skipped) {
  if (!any_ || now_ms - last_ms_ >= interval_ms_) {
    any_ = true;
    last_ms_ = now_ms;
    if (skipped != nullptr) *skipped = skipped_;
    skipped_ = 0;
    return true;
  }
  ++skipped_;
  return false;
}

size_t buildPushHead(const char* host, uint16_t port, size_t body_len, char* out, size_t cap) {
  const int n = snprintf(out, cap,
                         "POST /push HTTP/1.1\r\nHost: %s:%u\r\nContent-Type: application/json\r\n"
                         "Content-Length: %lu\r\nConnection: close\r\n\r\n",
                         host, static_cast<unsigned>(port), static_cast<unsigned long>(body_len));
  if (n <= 0 || static_cast<size_t>(n) >= cap) {
    if (cap > 0) out[0] = '\0';
    return 0;
  }
  return static_cast<size_t>(n);
}

int parseHttpStatus(const char* line) {
  if (line == nullptr || strncmp(line, "HTTP/1.", 7) != 0) return -1;
  const char* p = line + 7;
  if (*p != '0' && *p != '1') return -1;
  ++p;
  if (*p != ' ') return -1;
  ++p;
  int code = 0;
  for (int i = 0; i < 3; ++i, ++p) {
    if (*p < '0' || *p > '9') return -1;
    code = code * 10 + (*p - '0');
  }
  if (*p != ' ' && *p != '\0' && *p != '\r') return -1;
  return code;
}

}  // namespace net
