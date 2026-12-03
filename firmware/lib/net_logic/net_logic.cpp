#include "net_logic.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace net {

// --- WifiLogic ---------------------------------------------------------------------

uint8_t WifiLogic::begin(bool has_creds, uint32_t now_ms) {
  retry_ms_ = kRetryMinMs;
  next_try_ms_ = now_ms + retry_ms_;
  if (!has_creds) {
    ap_ = true;
    ap_activity_ms_ = now_ms;
    return kCmdStartAp;
  }
  return kCmdConnect;
}

uint8_t WifiLogic::poll(bool has_creds, bool link_up, uint32_t now_ms) {
  uint8_t cmd = kCmdNone;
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
  if (ap_ && has_creds && now_ms - ap_activity_ms_ >= kApIdleMs) {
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
  return kCmdStopAp;
}

uint8_t WifiLogic::requestReconnect(uint32_t now_ms) {
  retry_ms_ = kRetryMinMs;
  next_try_ms_ = now_ms + retry_ms_;
  return kCmdConnect;
}

int32_t WifiLogic::apSecondsLeft(bool has_creds, uint32_t now_ms) const {
  if (!ap_ || !has_creds) return -1;
  const uint32_t used = now_ms - ap_activity_ms_;
  return used >= kApIdleMs ? 0 : static_cast<int32_t>((kApIdleMs - used + 999) / 1000);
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

const char* sensorKey(int id) {
  static const char* const k[ui::kSensorCount] = {"sen68", "scd41", "sht45", "ze07"};
  return (id >= 0 && id < ui::kSensorCount) ? k[id] : "?";
}

const char* sensorStateKey(ui::SensorState s) {
  switch (s) {
    case ui::SensorState::Ok: return "ok";
    case ui::SensorState::Warmup: return "warmup";
    case ui::SensorState::Error: return "error";
    default: return "missing";
  }
}

// --- 기타 ---------------------------------------------------------------------------

void makeToken(const uint8_t rnd[16], char out[33]) {
  static const char kHex[] = "0123456789abcdef";
  for (int i = 0; i < 16; ++i) {
    out[2 * i] = kHex[rnd[i] >> 4];
    out[2 * i + 1] = kHex[rnd[i] & 15];
  }
  out[32] = '\0';
}

const char* resetReasonKey(int r) {
  static const char* const k[] = {"unknown", "poweron", "external", "software", "panic", "int_wdt",
                                  "task_wdt", "wdt", "deepsleep", "brownout", "sdio"};
  return (r >= 0 && r < static_cast<int>(sizeof k / sizeof k[0])) ? k[r] : "unknown";
}

bool isBrownout(int r) { return r == 9; }
bool isWatchdog(int r) { return r == 5 || r == 6 || r == 7; }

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

void formatMinSec(char* out, size_t cap, int32_t seconds) {
  if (cap == 0) return;
  if (seconds < 0) seconds = 0;
  snprintf(out, cap, "%ld:%02ld", static_cast<long>(seconds / 60), static_cast<long>(seconds % 60));
}

bool shouldSetClock(uint32_t device_epoch, uint32_t hub_epoch) {
  if (hub_epoch == 0) return false;
  if (device_epoch == 0) return true;
  const uint32_t d = device_epoch > hub_epoch ? device_epoch - hub_epoch : hub_epoch - device_epoch;
  return d > kClockToleranceS;
}

void apName(const uint8_t mac[6], char out[12]) { snprintf(out, 12, "AQMON-%02X%02X", mac[4], mac[5]); }
void deviceId(const uint8_t mac[6], char out[5]) { snprintf(out, 5, "%02x%02x", mac[4], mac[5]); }
void deviceHostname(const uint8_t mac[6], char out[11]) { snprintf(out, 11, "aqmon-%02x%02x", mac[4], mac[5]); }

size_t htmlEscape(const char* in, char* out, size_t cap) {
  if (cap == 0) return 0;
  size_t n = 0;
  for (const char* p = in; *p; ++p) {
    const char* rep = nullptr;
    switch (*p) {
      case '&': rep = "&amp;"; break;
      case '<': rep = "&lt;"; break;
      case '>': rep = "&gt;"; break;
      case '"': rep = "&quot;"; break;
      case '\'': rep = "&#39;"; break;
      default: break;
    }
    const size_t k = rep ? strlen(rep) : 1;
    if (n + k >= cap) break;
    if (rep) memcpy(out + n, rep, k);
    else out[n] = *p;
    n += k;
  }
  out[n] = '\0';
  return n;
}

namespace {

class Buf {
 public:
  Buf(char* p, size_t cap) : p_(p), cap_(cap) {
    if (cap_) p_[0] = '\0';
  }
  void add(const char* fmt, ...) {
    if (n_ + 1 >= cap_) return;
    va_list ap;
    va_start(ap, fmt);
    const int k = vsnprintf(p_ + n_, cap_ - n_, fmt, ap);
    va_end(ap);
    if (k > 0) n_ = (n_ + k < cap_) ? n_ + k : cap_ - 1;
  }
  void esc(const char* s) {
    char tmp[200];
    htmlEscape(s, tmp, sizeof tmp);
    add("%s", tmp);
  }
  size_t len() const { return n_; }

 private:
  char* p_;
  size_t cap_, n_ = 0;
};

}  // namespace

size_t buildPortalPage(const ScanEntry* nets, int n, const char* ap, const char* current_ssid, const char* msg,
                       char* out, size_t cap) {
  Buf b(out, cap);
  b.add("<!doctype html><html lang=ko><head><meta charset=utf-8>"
        "<meta name=viewport content='width=device-width,initial-scale=1'><title>");
  b.esc(ap);
  b.add(" 설정</title><style>body{font-family:sans-serif;margin:16px;max-width:420px}"
        "label{display:block;margin:6px 0}input[type=text],input[type=password]{width:100%%;padding:8px;box-sizing:border-box}"
        "button{padding:10px 16px;margin-top:12px}.m{color:#b45309}</style></head><body><h3>");
  b.esc(ap);
  b.add(" Wi-Fi 설정</h3>");
  if (msg && msg[0]) {
    b.add("<p class=m>");
    b.esc(msg);
    b.add("</p>");
  }
  if (current_ssid && current_ssid[0]) {
    b.add("<p>지금 설정: ");
    b.esc(current_ssid);
    b.add(" (새로 저장하기 전까지 유지)</p>");
  }
  b.add("<form method=post action=/save><p>공유기 (2.4GHz만)</p>");
  for (int i = 0; i < n; ++i) {
    b.add("<label><input type=radio name=pick value=\"");
    b.esc(nets[i].ssid);
    b.add("\" onclick=\"document.getElementById('s').value=this.value\"> ");
    b.esc(nets[i].ssid);
    b.add(" (%d dBm%s)</label>", nets[i].rssi, nets[i].open ? ", 비밀번호 없음" : "");
  }
  b.add("<label>SSID <input type=text id=s name=ssid maxlength=32 required></label>"
        "<label>비밀번호 <input type=password name=pass maxlength=63></label>"
        "<button type=submit>저장 후 재시작</button></form></body></html>");
  return b.len();
}

}  // namespace net
