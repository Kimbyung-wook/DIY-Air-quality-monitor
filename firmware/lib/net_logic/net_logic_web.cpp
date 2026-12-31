// HTML: 글자 바꾸기·설정 모드 포털 페이지·웹 화면 경로와 머리 (net_logic.cpp에서 나눔, 리팩토링 3단계)
#include "net_logic.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace net {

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

}  // namespace net
