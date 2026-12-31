// Wi-Fi 연결·설정 모드 상태 기계, AP 비밀번호·QR·비밀번호 표시 시간 (net_logic.cpp에서 나눔, 리팩토링 3단계)
#include "net_logic.h"

#include <stdint.h>

namespace net {

// --- WifiLogic ---------------------------------------------------------------------

uint8_t WifiLogic::begin(bool has_creds, uint32_t now_ms, bool enabled) {
  retry_ms_ = kRetryMinMs;
  next_try_ms_ = now_ms + retry_ms_;
  enabled_ = enabled;
  if (!enabled) return kCmdRadioOff;  // B11: Wi-Fi 끔 (설정 모드는 메뉴로만)
  if (!has_creds) {
    ap_ = true;
    ap_activity_ms_ = now_ms;
    return kCmdStartAp;
  }
  return kCmdConnect;
}

uint8_t WifiLogic::poll(bool has_creds, bool link_up, uint32_t now_ms) {
  uint8_t cmd = kCmdNone;
  if (!enabled_) {  // B11: Wi-Fi 끔 → 재연결 없음. 메뉴로 연 설정 모드만 10분 뒤 닫고 무선 끔
    was_up_ = false;
    if (ap_ && now_ms - ap_activity_ms_ >= kApIdleMs) {
      ap_ = false;
      cmd |= kCmdStopAp | kCmdRadioOff;
    }
    return cmd;
  }
  if (link_up) {
    was_up_ = true;
    retry_ms_ = kRetryMinMs;
  } else if (was_up_) {
    // 방금 끊김: 10초는 자동 재연결에 맡기고, 그 뒤부터 10·20·40…120초 간격으로 다시 시도
    was_up_ = false;
    retry_ms_ = kRetryMinMs;
    next_try_ms_ = now_ms + retry_ms_;
  } else if (has_creds && static_cast<int32_t>(now_ms - next_try_ms_) >= 0) {
    cmd |= kCmdConnect;
    next_try_ms_ = now_ms + retry_ms_;
    retry_ms_ = retry_ms_ * 2 > kRetryMaxMs ? kRetryMaxMs : retry_ms_ * 2;
  }
  if (ap_ && closesIdleAp(has_creds) && now_ms - ap_activity_ms_ >= kApIdleMs) {
    ap_ = false;
    cmd |= kCmdStopAp;
  }
  if (!ap_ && !has_creds) {  // 설정이 없어졌으면 (초기화) 다시 설정 모드
    ap_ = true;
    ap_activity_ms_ = now_ms;
    cmd |= kCmdStartAp;
  }
  return cmd;
}

uint8_t WifiLogic::requestSetup(uint32_t now_ms) {
  ap_activity_ms_ = now_ms;
  if (ap_) return kCmdNone;
  ap_ = true;
  return kCmdStartAp;
}

uint8_t WifiLogic::requestStopSetup() {
  if (!ap_) return kCmdNone;
  ap_ = false;
  return enabled_ ? kCmdStopAp : (kCmdStopAp | kCmdRadioOff);
}

uint8_t WifiLogic::requestReconnect(uint32_t now_ms) {
  if (!enabled_) return kCmdNone;
  retry_ms_ = kRetryMinMs;
  next_try_ms_ = now_ms + retry_ms_;
  return kCmdConnect;
}

uint8_t WifiLogic::setEnabled(bool enabled, uint32_t now_ms) {
  if (enabled == enabled_) return kCmdNone;
  enabled_ = enabled;
  was_up_ = false;
  retry_ms_ = kRetryMinMs;
  next_try_ms_ = now_ms + retry_ms_;
  if (!enabled) return ap_ ? kCmdStaOff : kCmdRadioOff;
  return kCmdConnect;  // 설정이 없으면 다음 poll이 설정 모드를 엶
}

int32_t WifiLogic::apSecondsLeft(bool has_creds, uint32_t now_ms) const {
  if (!ap_ || !closesIdleAp(has_creds)) return -1;
  const uint32_t used = now_ms - ap_activity_ms_;
  return used >= kApIdleMs ? 0 : static_cast<int32_t>((kApIdleMs - used + 999) / 1000);
}

void makeApPassword(RandFn rnd, char out[kApPassLen + 1]) {
  constexpr uint32_t kLimit = 4294967290UL;  // 10의 배수 (2^32 - 6), 이 이상은 버림
  for (int i = 0; i < kApPassLen; ++i) {
    uint32_t r;
    do {
      r = rnd();
    } while (r >= kLimit);
    out[i] = static_cast<char>('0' + r % 10);
  }
  out[kApPassLen] = '\0';
}

size_t wifiQrString(const char* ssid, const char* pass, char* out, size_t cap) {
  size_t n = 0;
  auto put = [&](char ch) {
    if (n + 1 < cap) out[n] = ch;
    ++n;
  };
  auto puts = [&](const char* s, bool esc) {
    for (; *s; ++s) {
      if (esc && (*s == '\\' || *s == ';' || *s == ',' || *s == ':' || *s == '"')) put('\\');
      put(*s);
    }
  };
  puts("WIFI:T:", false);
  puts(pass && pass[0] ? "WPA" : "nopass", false);
  puts(";S:", false);
  puts(ssid, true);
  puts(";", false);
  if (pass && pass[0]) {
    puts("P:", false);
    puts(pass, true);
    puts(";", false);
  }
  puts(";", false);
  if (cap == 0) return 0;
  if (n + 1 > cap) {
    out[0] = '\0';
    return 0;
  }
  out[n] = '\0';
  return n;
}

bool SecretReveal::visible(uint32_t now_ms) {
  if (on_ && now_ms - since_ms_ >= kShowMs) on_ = false;
  return on_;
}

int32_t SecretReveal::secondsLeft(uint32_t now_ms) {
  if (!visible(now_ms)) return 0;
  return static_cast<int32_t>((kShowMs - (now_ms - since_ms_) + 999) / 1000);
}

}  // namespace net
