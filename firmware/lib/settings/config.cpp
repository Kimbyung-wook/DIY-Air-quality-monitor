#include "config.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "graph_history.h"  // crc32

namespace cfg {

namespace {

enum Tag : uint8_t {
  kAlwaysOn = 1,
  kBrightness = 2,
  kTimeout = 3,
  kAltitude = 4,
  kSen68Offset = 5,
  kHubHost = 7,
  kHubPort = 8,
  kToken = 9,
  kSsid = 10,
  kPass = 11,
  kV5Scale = 12,
  kV33Scale = 13,
  kSleepEnabled = 14,
  kSleepStart = 15,
  kSleepEnd = 16,
  kSleepBrightness = 17,
  kTzOffset = 18,
  kFanCleanDays = 19,
  kMainLayout = 20,  // u8 0 전체 / 1 선택 (REQ-UI-41, DEC-UI-32)
  kMainRows = 21,    // u8 × 4 선택 줄 항목
  kThrBase = 0x20,  // + 항목 번호: 조건 u8 + float 4개 (경고 0·1, 위험 0·1)
};

class Writer {
 public:
  Writer(uint8_t* out, size_t cap) : p_(out), cap_(cap) {}
  void raw(uint8_t tag, const void* v, size_t n) {
    if (n > 255 || len_ + 2 + n > cap_) {
      ok_ = false;
      return;
    }
    p_[len_++] = tag;
    p_[len_++] = static_cast<uint8_t>(n);
    memcpy(p_ + len_, v, n);
    len_ += n;
  }
  void u8(uint8_t tag, uint8_t v) { raw(tag, &v, 1); }
  void i16(uint8_t tag, int v) {
    const uint8_t b[2] = {static_cast<uint8_t>(v), static_cast<uint8_t>(static_cast<uint16_t>(v) >> 8)};
    raw(tag, b, 2);
  }
  void f32(uint8_t tag, float v) {
    uint32_t u;
    memcpy(&u, &v, 4);
    const uint8_t b[4] = {static_cast<uint8_t>(u), static_cast<uint8_t>(u >> 8), static_cast<uint8_t>(u >> 16),
                          static_cast<uint8_t>(u >> 24)};
    raw(tag, b, 4);
  }
  void str(uint8_t tag, const char* s) { raw(tag, s, strlen(s)); }
  size_t len() const { return len_; }
  bool ok() const { return ok_; }

 private:
  uint8_t* p_;
  size_t cap_, len_ = 0;
  bool ok_ = true;
};

int16_t rd16(const uint8_t* b) { return static_cast<int16_t>(b[0] | (b[1] << 8)); }
float rdf(const uint8_t* b) {
  const uint32_t u = static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) |
                     (static_cast<uint32_t>(b[2]) << 16) | (static_cast<uint32_t>(b[3]) << 24);
  float f;
  memcpy(&f, &u, 4);
  return f;
}
void rdstr(char* dst, size_t cap, const uint8_t* v, size_t n) {
  if (n >= cap) n = cap - 1;
  memcpy(dst, v, n);
  dst[n] = '\0';
}

bool inRange(float v, float lo, float hi) { return v >= lo && v <= hi; }  // NaN은 false

// 범위 + 칸 맞춤 (안 맞으면 기본값)
bool fixStepped(int* v, const ui::NumberRange& r, int def) {
  if (*v < r.min || *v > r.max || (*v - r.min) % r.step != 0) {
    *v = def;
    return true;
  }
  return false;
}

}  // namespace

bool isIpv4(const char* s) {
  if (s == nullptr) return false;
  int parts = 0;
  const char* p = s;
  while (true) {
    if (*p < '0' || *p > '9') return false;
    int v = 0, digits = 0;
    while (*p >= '0' && *p <= '9') {
      v = v * 10 + (*p - '0');
      if (++digits > 3) return false;
      ++p;
    }
    if (v > 255) return false;
    ++parts;
    if (*p == '\0') break;
    if (*p != '.' || parts == 4) return false;
    ++p;
  }
  return parts == 4;
}

bool isToken(const char* s) {
  if (s == nullptr || strlen(s) != 32) return false;
  for (const char* p = s; *p; ++p)
    if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f'))) return false;
  return true;
}

bool validSsid(const char* s) {
  const size_t n = s ? strlen(s) : 0;
  return n >= 1 && n <= 32;
}

bool validPass(const char* s) {
  const size_t n = s ? strlen(s) : 0;
  return n == 0 || (n >= 8 && n <= 63);
}

bool sanitize(Config* c) {
  const Config d;
  bool fixed = false;
  fixed |= fixStepped(&c->ui.brightness_pct, ui::kBrightnessRange, d.ui.brightness_pct);
  fixed |= fixStepped(&c->ui.screen_timeout_s, ui::kTimeoutRange, d.ui.screen_timeout_s);
  fixed |= fixStepped(&c->ui.altitude_m, ui::kAltitudeRange, d.ui.altitude_m);
  fixed |= fixStepped(&c->ui.sleep_start_min, ui::kSleepTimeRange, d.ui.sleep_start_min);
  fixed |= fixStepped(&c->ui.sleep_end_min, ui::kSleepTimeRange, d.ui.sleep_end_min);
  fixed |= fixStepped(&c->ui.sleep_brightness_pct, ui::kSleepBrightnessRange, d.ui.sleep_brightness_pct);
  fixed |= fixStepped(&c->tz_offset_min, ui::kTzRange, d.tz_offset_min);
  fixed |= fixStepped(&c->fan_clean_days, ui::kFanCleanDaysRange, d.fan_clean_days);
  if (c->ui.main_layout != ui::kLayoutAll && c->ui.main_layout != ui::kLayoutSelect) {
    c->ui.main_layout = d.ui.main_layout;
    fixed = true;
  }
  for (int k = 0; k < ui::kMainRows; ++k) {  // 줄마다 따로: 범위 밖이면 그 줄만 기본값
    if (!ui::rowItemValid(c->ui.main_rows[k])) {
      c->ui.main_rows[k] = d.ui.main_rows[k];
      fixed = true;
    }
  }
  for (int i = 0; i < ui::kItemCount; ++i) {
    if (ui::validateThreshold(i, c->ui.thr[i]) != ui::ThresholdError::None) {
      c->ui.thr[i] = ui::defaultThreshold(i);
      fixed = true;
    }
  }
  if (!inRange(c->sen68_temp_offset_c, -10.0f, 10.0f)) { c->sen68_temp_offset_c = 0; fixed = true; }
  if (!inRange(c->v5_scale, 0.8f, 1.2f)) { c->v5_scale = 1; fixed = true; }
  if (!inRange(c->v33_scale, 0.8f, 1.2f)) { c->v33_scale = 1; fixed = true; }
  if (c->hub_host[0] != '\0' && (!isIpv4(c->hub_host) || c->hub_port == 0)) {
    c->hub_host[0] = '\0';
    c->hub_port = 0;
    fixed = true;
  }
  if (c->hub_host[0] == '\0' && c->hub_port != 0) { c->hub_port = 0; fixed = true; }
  if (c->token[0] != '\0' && !isToken(c->token)) { c->token[0] = '\0'; fixed = true; }
  if (c->wifi_ssid[0] != '\0' && (!validSsid(c->wifi_ssid) || !validPass(c->wifi_pass))) {
    c->wifi_ssid[0] = c->wifi_pass[0] = '\0';
    fixed = true;
  }
  return fixed;
}

size_t serialize(const Config& c, uint8_t* out, size_t cap) {
  if (cap < 11) return 0;
  Writer w(out + 7, cap - 11);
  w.u8(kAlwaysOn, c.ui.always_on ? 1 : 0);
  w.i16(kBrightness, c.ui.brightness_pct);
  w.i16(kTimeout, c.ui.screen_timeout_s);
  w.i16(kAltitude, c.ui.altitude_m);
  w.f32(kSen68Offset, c.sen68_temp_offset_c);
  w.str(kHubHost, c.hub_host);
  w.i16(kHubPort, c.hub_port);
  w.str(kToken, c.token);
  w.str(kSsid, c.wifi_ssid);
  w.str(kPass, c.wifi_pass);
  w.f32(kV5Scale, c.v5_scale);
  w.f32(kV33Scale, c.v33_scale);
  w.u8(kSleepEnabled, c.ui.sleep_enabled ? 1 : 0);
  w.i16(kSleepStart, c.ui.sleep_start_min);
  w.i16(kSleepEnd, c.ui.sleep_end_min);
  w.i16(kSleepBrightness, c.ui.sleep_brightness_pct);
  w.i16(kTzOffset, c.tz_offset_min);
  w.i16(kFanCleanDays, c.fan_clean_days);
  w.u8(kMainLayout, c.ui.main_layout);
  w.raw(kMainRows, c.ui.main_rows, ui::kMainRows);
  for (int i = 0; i < ui::kItemCount; ++i) {
    const ui::Threshold& t = c.ui.thr[i];
    uint8_t b[17];
    b[0] = static_cast<uint8_t>(t.cond);
    memcpy(b + 1, t.warn, 8);    // ESP32·PC 모두 리틀 엔디언 IEEE754
    memcpy(b + 9, t.danger, 8);
    w.raw(static_cast<uint8_t>(kThrBase + i), b, sizeof b);
  }
  if (!w.ok()) return 0;
  memcpy(out, "AQCF", 4);
  out[4] = kFormatVersion;
  out[5] = static_cast<uint8_t>(w.len());
  out[6] = static_cast<uint8_t>(w.len() >> 8);
  const size_t n = 7 + w.len();
  const uint32_t crc = hist::crc32(out, n);
  for (int i = 0; i < 4; ++i) out[n + i] = static_cast<uint8_t>(crc >> (8 * i));
  return n + 4;
}

bool deserialize(const uint8_t* in, size_t len, Config* out) {
  *out = Config();
  if (in == nullptr || len < 11 || memcmp(in, "AQCF", 4) != 0) return false;
  // 형식 버전이 더 높으면 (새 펌웨어가 쓴 것을 옛 펌웨어가 읽음): TLV라 아는 태그만 읽는다
  const size_t body = static_cast<size_t>(in[5] | (in[6] << 8));
  if (7 + body + 4 != len) return false;
  const uint32_t crc = static_cast<uint32_t>(in[len - 4]) | (static_cast<uint32_t>(in[len - 3]) << 8) |
                       (static_cast<uint32_t>(in[len - 2]) << 16) | (static_cast<uint32_t>(in[len - 1]) << 24);
  if (crc != hist::crc32(in, len - 4)) return false;

  const uint8_t* p = in + 7;
  const uint8_t* end = p + body;
  while (p + 2 <= end) {
    const uint8_t tag = p[0], n = p[1];
    const uint8_t* v = p + 2;
    if (v + n > end) {
      *out = Config();  // 앞에서 읽은 태그가 남지 않게 (CRC는 맞는데 TLV 길이가 틀린 blob)
      return false;
    }
    switch (tag) {
      case kAlwaysOn: if (n == 1) out->ui.always_on = v[0] != 0; break;
      case kBrightness: if (n == 2) out->ui.brightness_pct = rd16(v); break;
      case kTimeout: if (n == 2) out->ui.screen_timeout_s = rd16(v); break;
      case kAltitude: if (n == 2) out->ui.altitude_m = rd16(v); break;
      case kSen68Offset: if (n == 4) out->sen68_temp_offset_c = rdf(v); break;
      case kHubHost: rdstr(out->hub_host, sizeof out->hub_host, v, n); break;
      case kHubPort: if (n == 2) out->hub_port = static_cast<uint16_t>(rd16(v)); break;
      case kToken: rdstr(out->token, sizeof out->token, v, n); break;
      case kSsid: rdstr(out->wifi_ssid, sizeof out->wifi_ssid, v, n); break;
      case kPass: rdstr(out->wifi_pass, sizeof out->wifi_pass, v, n); break;
      case kV5Scale: if (n == 4) out->v5_scale = rdf(v); break;
      case kV33Scale: if (n == 4) out->v33_scale = rdf(v); break;
      case kSleepEnabled: if (n == 1) out->ui.sleep_enabled = v[0] != 0; break;
      case kSleepStart: if (n == 2) out->ui.sleep_start_min = rd16(v); break;
      case kSleepEnd: if (n == 2) out->ui.sleep_end_min = rd16(v); break;
      case kSleepBrightness: if (n == 2) out->ui.sleep_brightness_pct = rd16(v); break;
      case kTzOffset: if (n == 2) out->tz_offset_min = rd16(v); break;
      case kFanCleanDays: if (n == 2) out->fan_clean_days = rd16(v); break;
      case kMainLayout: if (n == 1) out->ui.main_layout = v[0]; break;
      case kMainRows: if (n == ui::kMainRows) memcpy(out->ui.main_rows, v, ui::kMainRows); break;
      default:
        if (tag >= kThrBase && tag < kThrBase + ui::kItemCount && n == 17 && v[0] <= 3) {
          ui::Threshold& t = out->ui.thr[tag - kThrBase];
          t.cond = static_cast<ui::Cond>(v[0]);
          memcpy(t.warn, v + 1, 8);
          memcpy(t.danger, v + 9, 8);
        }
        break;  // 모르는 태그는 건너뜀
    }
    p = v + n;
  }
  sanitize(out);
  return true;
}

}  // namespace cfg
