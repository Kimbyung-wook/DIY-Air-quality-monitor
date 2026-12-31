#include "net_logic.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aq_util.h"  // epochValid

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

const char* clockSourceKey(ClockSource s) {
  switch (s) {
    case ClockSource::Manual: return "manual";
    case ClockSource::Hub: return "hub";
    case ClockSource::Estimated: return "estimated";
    case ClockSource::Cloud: return "cloud";
    case ClockSource::Ntp: return "ntp";
    default: return "none";
  }
}

bool savedEpochUsable(uint32_t saved_epoch, uint32_t build_epoch) {
  return util::epochValid(saved_epoch) && saved_epoch >= build_epoch;
}

uint32_t buildDateEpoch(const char* date) {
  if (date == nullptr || strlen(date) < 11) return 0;
  static const char kMon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  int mon = -1;
  for (int i = 0; i < 12; ++i)
    if (strncmp(date, kMon + i * 3, 3) == 0) mon = i;
  const int day = (date[4] == ' ' ? 0 : date[4] - '0') * 10 + (date[5] - '0');
  const int year = atoi(date + 7);
  if (mon < 0 || day < 1 || day > 31 || year < 1970) return 0;
  // 날짜 → 1970-01-01부터 날 수 (그레고리력)
  static const int kCum[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  const int y = year - 1;
  long days = 365L * (year - 1970) + (y / 4 - y / 100 + y / 400) - (1969 / 4 - 1969 / 100 + 1969 / 400);
  days += kCum[mon] + (leap && mon >= 2 ? 1 : 0) + day - 1;
  return static_cast<uint32_t>(days) * 86400u;
}

bool ClockKeeper::fromSaved(uint32_t device_epoch, uint32_t saved_epoch, uint32_t build_epoch, uint32_t* after) {
  if (util::epochValid(device_epoch)) return false;  // 시계가 살아 있음 (소프트 재시작): 저장값 안 씀
  if (!savedEpochUsable(saved_epoch, build_epoch)) return false;
  src_ = ClockSource::Estimated;
  if (after) *after = saved_epoch;
  return true;
}

bool ClockSaver::due(uint32_t epoch, uint32_t now_ms) const {
  if (!util::epochValid(epoch) || (any_ && epoch == last_epoch_)) return false;
  return !any_ || force_ || now_ms - last_ms_ >= kClockSaveMs;
}

bool ClockKeeper::fromHub(uint32_t device_epoch, uint32_t hub_epoch, uint32_t* before, uint32_t* after) {
  if (!util::epochValid(hub_epoch)) return false;
  const bool was_estimated = estimated();
  src_ = ClockSource::Hub;
  hub_seen_ = hub_epoch;  // 맞추지 않아도 (5초 안) 허브가 확인한 시각
  if (!was_estimated && !shouldSetClock(device_epoch, hub_epoch)) return false;  // 추정이면 차이와 상관없이
  if (before) *before = device_epoch;
  if (after) *after = hub_epoch;
  return true;
}

bool ClockKeeper::fromCloud(uint32_t device_epoch, uint32_t cloud_epoch, uint32_t* before, uint32_t* after) {
  if (!util::epochValid(cloud_epoch)) return false;
  const bool loose = src_ == ClockSource::None || src_ == ClockSource::Estimated;
  src_ = ClockSource::Cloud;
  if (!loose && !shouldSetClock(device_epoch, cloud_epoch)) return false;
  if (before) *before = device_epoch;
  if (after) *after = cloud_epoch;
  return true;
}

bool ClockKeeper::fromNtp(uint32_t device_epoch, uint32_t ntp_epoch, uint32_t* before, uint32_t* after) {
  if (!util::epochValid(ntp_epoch)) return false;
  if (hub_seen_ != 0 && ntp_epoch >= hub_seen_ && ntp_epoch - hub_seen_ < kNtpHubFreshS) return false;  // 허브 우선
  const bool loose = src_ == ClockSource::None || src_ == ClockSource::Estimated;
  src_ = ClockSource::Ntp;
  if (!loose && !shouldSetClock(device_epoch, ntp_epoch)) return false;
  if (before) *before = device_epoch;
  if (after) *after = ntp_epoch;
  return true;
}

bool ClockKeeper::fromManual(uint32_t device_epoch, uint32_t utc_epoch, uint32_t* before, uint32_t* after) {
  if (!util::epochValid(utc_epoch)) return false;
  src_ = ClockSource::Manual;
  if (before) *before = device_epoch;
  if (after) *after = utc_epoch;
  return true;
}

void apName(const uint8_t mac[6], char out[12]) { snprintf(out, 12, "AQMON-%02X%02X", mac[4], mac[5]); }
void deviceId(const uint8_t mac[6], char out[5]) { snprintf(out, 5, "%02x%02x", mac[4], mac[5]); }
void deviceHostname(const uint8_t mac[6], char out[11]) { snprintf(out, 11, "aqmon-%02x%02x", mac[4], mac[5]); }

namespace {

// HTML 특수문자 → 바꿀 글자 (그대로 쓰면 nullptr). htmlEscape와 포털 Buf::esc가 같이 씀
const char* escapeOf(char c) {
  switch (c) {
    case '&': return "&amp;";
    case '<': return "&lt;";
    case '>': return "&gt;";
    case '"': return "&quot;";
    case '\'': return "&#39;";
    default: return nullptr;
  }
}

}  // namespace

size_t htmlEscape(const char* in, char* out, size_t cap) {
  if (cap == 0) return 0;
  size_t n = 0;
  for (const char* p = in; *p; ++p) {
    const char* rep = escapeOf(*p);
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

// HTML 쓰기 버퍼 (D5). 넘치면 overflow()가 true가 되고, 넘친 add·str·esc는 아무것도 안 쓴 것으로 되돌림
// (항상 '\0'로 끝남). mark·rewind로 목록 한 줄을 통째로 되돌림
class Buf {
 public:
  Buf(char* p, size_t cap) : p_(p), cap_(cap) {
    if (cap_) p_[0] = '\0';
    else over_ = true;
  }
  void add(const char* fmt, ...) {
    if (over_) return;
    va_list ap;
    va_start(ap, fmt);
    const int k = vsnprintf(p_ + n_, cap_ - n_, fmt, ap);
    va_end(ap);
    if (k < 0 || n_ + static_cast<size_t>(k) >= cap_) {
      fail();
      return;
    }
    n_ += static_cast<size_t>(k);
  }
  // 고정 문자열 (서식 없음)
  void str(const char* s) {
    if (over_) return;
    const size_t k = strlen(s);
    if (n_ + k >= cap_) {
      fail();
      return;
    }
    memcpy(p_ + n_, s, k + 1);
    n_ += k;
  }
  // HTML 특수문자를 바꿔 버퍼에 바로 씀 (임시 버퍼 없음)
  void esc(const char* s) {
    if (over_) return;
    const size_t start = n_;
    for (; *s; ++s) {
      const char* rep = escapeOf(*s);
      const size_t k = rep ? strlen(rep) : 1;
      if (n_ + k >= cap_) {
        n_ = start;
        fail();
        return;
      }
      if (rep) memcpy(p_ + n_, rep, k);
      else p_[n_] = *s;
      n_ += k;
    }
    p_[n_] = '\0';
  }
  size_t len() const { return n_; }
  size_t room() const { return over_ ? 0 : cap_ - n_; }  // '\0' 자리 포함 남은 칸
  bool overflow() const { return over_; }
  size_t mark() const { return n_; }
  void rewind(size_t m) {
    if (m >= cap_) return;
    n_ = m;
    over_ = false;
    p_[n_] = '\0';
  }

 private:
  void fail() {
    over_ = true;
    if (cap_) p_[n_] = '\0';  // vsnprintf가 남긴 조각을 잘라냄
  }
  char* p_;
  size_t cap_, n_ = 0;
  bool over_ = false;
};

// 페이지 꼬리: 직접 입력 칸·저장 버튼·닫는 태그. 공유기 목록이 길어도 꼬리 자리는 항상 남김
const char kPortalTail[] =
    "<label>SSID <input type=text id=s name=ssid maxlength=32 required></label>"
    "<label>비밀번호 <input type=password name=pass maxlength=63></label>"
    "<button type=submit>저장 후 재시작</button></form></body></html>";

}  // namespace

size_t buildPortalPage(const ScanEntry* nets, int n, const char* ap, const char* current_ssid, const char* msg,
                       char* out, size_t cap) {
  Buf b(out, cap);
  b.str("<!doctype html><html lang=ko><head><meta charset=utf-8>"
        "<meta name=viewport content='width=device-width,initial-scale=1'><title>");
  b.esc(ap);
  b.str(" 설정</title><style>body{font-family:sans-serif;margin:16px;max-width:420px}"
        "label{display:block;margin:6px 0}input[type=text],input[type=password]{width:100%;padding:8px;box-sizing:border-box}"
        "button{padding:10px 16px;margin-top:12px}.m{color:#b45309}</style></head><body><h3>");
  b.esc(ap);
  b.str(" Wi-Fi 설정</h3><p><a href=/view>측정값 보기</a></p>");
  if (msg && msg[0]) {
    b.str("<p class=m>");
    b.esc(msg);
    b.str("</p>");
  }
  if (current_ssid && current_ssid[0]) {
    b.str("<p>지금 설정: ");
    b.esc(current_ssid);
    b.str(" (새로 저장하기 전까지 유지)</p>");
  }
  b.str("<form method=post action=/save><p>공유기 (2.4GHz만)</p>");
  // 공유기 목록: 한 줄을 다 쓰고도 꼬리 자리가 남을 때만 둔다. 모자라면 그 줄부터 버림 (뒤쪽 공유기가 빠짐)
  for (int i = 0; i < n && !b.overflow(); ++i) {
    const size_t m = b.mark();
    b.str("<label><input type=radio name=pick value=\"");
    b.esc(nets[i].ssid);
    b.str("\" onclick=\"document.getElementById('s').value=this.value\"> ");
    b.esc(nets[i].ssid);
    b.add(" (%d dBm%s)</label>", nets[i].rssi, nets[i].open ? ", 비밀번호 없음" : "");
    if (b.overflow() || b.room() < sizeof kPortalTail) {
      b.rewind(m);
      break;
    }
  }
  b.str(kPortalTail);
  if (b.overflow()) {  // 머리와 꼬리도 안 들어가는 작은 버퍼: 빈 문자열
    if (cap) out[0] = '\0';
    return 0;
  }
  return b.len();
}

// --- 웹 화면 주소 ---
Page pageFor(bool ap_active, bool is_get, bool is_post, const char* path) {
  const bool root = strcmp(path, "/") == 0;
  if (is_get && (strcmp(path, "/view") == 0 || (root && !ap_active))) return Page::View;
  if (!ap_active) return Page::NotFound;
  if (is_post && strcmp(path, "/save") == 0) return Page::Save;
  return root ? Page::Portal : Page::Redirect;
}

size_t buildViewHead(size_t body_len, const char* csp, char* out, size_t cap) {
  const int n = snprintf(out, cap,
                         "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Encoding: gzip\r\n"
                         "Content-Length: %lu\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
                         "Referrer-Policy: no-referrer\r\nContent-Security-Policy: %s\r\nConnection: close\r\n\r\n",
                         static_cast<unsigned long>(body_len), csp);
  return (n > 0 && static_cast<size_t>(n) < cap) ? static_cast<size_t>(n) : 0;
}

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
