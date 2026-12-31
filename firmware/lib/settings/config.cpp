#include "config.h"

#include <math.h>
#include <initializer_list>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "aq_util.h"  // crc32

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
  kTempSourceMode = 22,  // u8 온습도 출처 0 자동 / 1 SHT45 / 2 SEN68 / 3 SCD41 (REQ-SEN-03, 2026-12-05 추가: 옛 저장값엔 없음 → 자동)
  kMenuTimeout = 23,     // i16 메인 복귀 초 (B1, 0.3.0 추가: 옛 저장값엔 없음 → 기본 30)
  kWifiEnabled = 24,     // u8 Wi-Fi 켬 (B11, 0.4.0 추가: 옛 저장값엔 없음 → 켬)
  kHubEnabled = 25,      // u8 허브 연결 켬 (B11, 0.4.0 추가: 옛 저장값엔 없음 → 켬)
  kScd41Fast = 26,       // u8 SCD41 5초 간격 (0.4.1: 옛 저장값엔 없음 → 30초)
  kScd41Asc = 27,        // u8 SCD41 자동 보정 (0.4.1: 옛 저장값엔 없음 → 켬)
  kI2cKhz = 28,          // u8 I2C 속도 kHz (0.4.1 사용자 2026-12-26: 옛 저장값엔 없음 → 0 = 빌드 기본). API에 없음
  kIgnoreMask = 29,      // u8 센서 값 무시 비트 (0.4.1 사용자 2026-12-27: 옛 저장값엔 없음 → 전압 둘만 무시). API에 없음
  kThrBase = 0x20,  // + 항목 번호: 조건 u8 + float 4개 (경고 0·1, 위험 0·1)
  // 0x40부터: 경고 기준 뒤에 쓰는 태그 (0.4.2 보정 오프셋, 사용자 2026-12-27: 옛 저장값엔 없음 → 0)
  kHighBase = 0x40,
  kV5OffsetMv = 0x40,
  kV33OffsetMv = 0x41,
  kSht45TempOffset = 0x42,
  kScd41TempOffset = 0x43,
  kSht45RhOffset = 0x44,
  kSen68RhOffset = 0x45,
  kScd41RhOffset = 0x46,
  kCo2Offset = 0x47,
  kPmOffset = 0x48,
  kHchoOffset = 0x49,
  kCoOffset = 0x4A,
  // 측정 설정 (0.4.2 사용자 2026-12-27, 옛 저장값엔 없음 → 기본)
  kVoltSampleMs = 0x4B,
  kV5LowMv = 0x4C,
  kV33LowMv = 0x4D,
  kV33HighMv = 0x4E,
  kSht45Period = 0x4F,
  kPatrolS = 0x50,
  kPatrolFastMs = 0x51,
  kScd41Recover = 0x52,
  kTftPanel = 0x53,
  kTftInvert = 0x54,
  kTftTry = 0x55,
  kTftPrevPanel = 0x56,
  kTftPrevInvert = 0x57,
  // 0x58: 원격 제어 허용 bool (개발 중 0.4.2에만, 배포 없음) → 0x59로 대체, 쓰지 않음
  kRemoteMode = 0x59,  // 원격 제어 안 정함·금지·허용 (옛 저장값엔 없음 → 안 정함)
  kStMode = 0x5A,      // u8 SmartThings 연결 방식 0 자동 / 1 허브 / 2 직결 (사용자 2026-12-28, 옛 저장값엔 없음 → 자동). API에 없음
  kStDirectEnabled = 0x5B,  // u8 SmartThings 직결 켬 (사용자 2026-12-28, 옛 저장값엔 없음 → 켬). API에 없음
  kScreenFlip = 0x5C,  // 화면 180° 돌리기 (사용자 2026-12-29, 옛 저장값엔 없음 → 끔)
};
static_assert(kThrBase + ui::kItemCount <= kHighBase, "kThrBase + kItemCount > kHighBase");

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

// 필드 C 형식 → 저장 형식 (표의 wire·size를 멤버 형식에서 자동으로 정해 형식 실수를 막음)
constexpr Wire wireOf(const bool*) { return Wire::Bool8; }
constexpr Wire wireOf(const int*) { return Wire::I16; }
constexpr Wire wireOf(const uint16_t*) { return Wire::U16; }
constexpr Wire wireOf(const uint8_t*) { return Wire::U8; }
constexpr Wire wireOf(const float*) { return Wire::F32; }
template <size_t N>
constexpr Wire wireOf(const char (*)[N]) { return Wire::Str; }
template <size_t N>
constexpr Wire wireOf(const uint8_t (*)[N]) { return Wire::Bytes; }
constexpr Wire wireOf(const ui::Threshold (*)[ui::kItemCount]) { return Wire::None; }  // 경고 기준: 손으로

}  // namespace

#define AQ_MEMBER_PTR(m) static_cast<decltype(&static_cast<Config*>(nullptr)->m)>(nullptr)
#define AQ_FIELD(tag, m, key, json, range, frange, dec)                                                    \
  {                                                                                                        \
    tag, wireOf(AQ_MEMBER_PTR(m)), static_cast<uint16_t>(offsetof(Config, m)),                             \
        static_cast<uint16_t>(sizeof(static_cast<Config*>(nullptr)->m)), key, Json::json, range, frange, dec \
  }

#define AQ_CHOICE(tag, m, key, ch)                                                                         \
  {                                                                                                        \
    tag, wireOf(AQ_MEMBER_PTR(m)), static_cast<uint16_t>(offsetof(Config, m)),                             \
        static_cast<uint16_t>(sizeof(static_cast<Config*>(nullptr)->m)), key, Json::Choice, nullptr, nullptr, 0, &ch \
  }

// 표 순서 = GET /api/settings 키 순서 (DES-NET-03). 범위는 settings_model.h의 ui::k*Range·이 파일의 k*Range
const FieldSpec kFields[] = {
    AQ_FIELD(kTimeout, ui.screen_timeout_s, "screen_timeout_s", Int, &ui::kTimeoutRange, nullptr, 0),
    AQ_FIELD(kMenuTimeout, ui.menu_timeout_s, "menu_timeout_s", Int, &ui::kMenuTimeoutRange, nullptr, 0),
    AQ_FIELD(kBrightness, ui.brightness_pct, "brightness_pct", Int, &ui::kBrightnessRange, nullptr, 0),
    AQ_FIELD(kAlwaysOn, ui.always_on, "always_on", Bool, nullptr, nullptr, 0),
    AQ_FIELD(kScreenFlip, ui.screen_flip, "screen_flip", Bool, nullptr, nullptr, 0),
    AQ_FIELD(kAltitude, ui.altitude_m, "altitude_m", Int, &ui::kAltitudeRange, nullptr, 0),
    AQ_FIELD(kSen68Offset, sen68_temp_offset_c, "sen68_temp_offset_c", Float, nullptr, &kTempOffsetRange, 2),
    AQ_FIELD(kV5OffsetMv, v5_offset_mv, "v5_offset_mv", Int, &kVoltOffsetRange, nullptr, 0),
    AQ_FIELD(kV33OffsetMv, v33_offset_mv, "v33_offset_mv", Int, &kVoltOffsetRange, nullptr, 0),
    AQ_FIELD(kSht45TempOffset, sht45_temp_offset_c, "sht45_temp_offset_c", Float, nullptr, &kTempOffsetRange, 2),
    AQ_FIELD(kScd41TempOffset, scd41_temp_offset_c, "scd41_temp_offset_c", Float, nullptr, &kTempOffsetRange, 2),
    AQ_FIELD(kSht45RhOffset, sht45_rh_offset, "sht45_rh_offset", Float, nullptr, &kRhOffsetRange, 1),
    AQ_FIELD(kSen68RhOffset, sen68_rh_offset, "sen68_rh_offset", Float, nullptr, &kRhOffsetRange, 1),
    AQ_FIELD(kScd41RhOffset, scd41_rh_offset, "scd41_rh_offset", Float, nullptr, &kRhOffsetRange, 1),
    AQ_FIELD(kCo2Offset, co2_offset_ppm, "co2_offset_ppm", Int, &kCo2OffsetRange, nullptr, 0),
    AQ_FIELD(kPmOffset, pm_offset_ugm3, "pm_offset_ugm3", Float, nullptr, &kPmOffsetRange, 1),
    AQ_FIELD(kHchoOffset, hcho_offset_ppb, "hcho_offset_ppb", Int, &kHchoOffsetRange, nullptr, 0),
    AQ_FIELD(kCoOffset, co_offset_ppm, "co_offset_ppm", Float, nullptr, &kCoOffsetRange, 1),
    AQ_CHOICE(kVoltSampleMs, volt_sample_ms, "volt_sample_ms", kVoltSampleChoices),
    AQ_FIELD(kV5LowMv, v5_low_mv, "v5_low_mv", Int, &kV5LowRange, nullptr, 0),
    AQ_FIELD(kV33LowMv, v33_low_mv, "v33_low_mv", Int, &kV33LowRange, nullptr, 0),
    AQ_FIELD(kV33HighMv, v33_high_mv, "v33_high_mv", Int, &kV33HighRange, nullptr, 0),
    AQ_CHOICE(kSht45Period, sht45_period_s, "sht45_period_s", kSht45PeriodChoices),
    AQ_CHOICE(kPatrolS, i2c_patrol_s, "i2c_patrol_s", kPatrolChoices),
    AQ_CHOICE(kPatrolFastMs, i2c_patrol_fast_ms, "i2c_patrol_fast_ms", kPatrolFastChoices),
    AQ_FIELD(kScd41Recover, scd41_recover, "scd41_recover", Bool, nullptr, nullptr, 0),
    AQ_FIELD(kTftPanel, tft_panel, "tft_panel", Int, &kTftChoiceRange, nullptr, 0),
    AQ_FIELD(kTftInvert, tft_invert, "tft_invert", Int, &kTftChoiceRange, nullptr, 0),
    AQ_FIELD(kTftTry, tft_try, nullptr, None, nullptr, nullptr, 0),  // 화면 칩 확인 상태 (app/tft_ctl), API에 없음
    AQ_FIELD(kTftPrevPanel, tft_prev_panel, nullptr, None, nullptr, nullptr, 0),
    AQ_FIELD(kTftPrevInvert, tft_prev_invert, nullptr, None, nullptr, nullptr, 0),
    AQ_FIELD(kRemoteMode, remote_mode, "remote_mode", Int, &kRemoteModeRange, nullptr, 0),  // GET만 (api.cpp가 POST 거부)
    AQ_FIELD(0, ui.thr, "thresholds", Special, nullptr, nullptr, 0),        // 저장은 kThrBase + 항목
    AQ_FIELD(kHubHost, hub_host, "subscribe", Special, nullptr, nullptr, 0),  // GET만 {host, port}
    AQ_FIELD(kHubPort, hub_port, nullptr, None, nullptr, nullptr, 0),
    AQ_FIELD(kSleepEnabled, ui.sleep_enabled, "sleep_enabled", Bool, nullptr, nullptr, 0),
    AQ_FIELD(kSleepStart, ui.sleep_start_min, "sleep_start", Hhmm, &ui::kSleepTimeRange, nullptr, 0),
    AQ_FIELD(kSleepEnd, ui.sleep_end_min, "sleep_end", Hhmm, &ui::kSleepTimeRange, nullptr, 0),
    AQ_FIELD(kSleepBrightness, ui.sleep_brightness_pct, "sleep_brightness_pct", Int, &ui::kSleepBrightnessRange, nullptr, 0),
    AQ_FIELD(kTzOffset, tz_offset_min, "tz_offset_min", Int, &ui::kTzRange, nullptr, 0),
    AQ_FIELD(kFanCleanDays, ui.fan_clean_days, "fan_clean_days", Int, &ui::kFanCleanDaysRange, nullptr, 0),
    AQ_FIELD(kMainLayout, ui.main_layout, "main_layout", Special, nullptr, nullptr, 0),  // "all"/"select"
    AQ_FIELD(kMainRows, ui.main_rows, "main_rows", Special, nullptr, nullptr, 0),        // 항목 키 4개
    AQ_FIELD(kTempSourceMode, ui.temp_source_mode, "temp_source_mode", Special, nullptr, nullptr, 0),  // "auto"…
    AQ_FIELD(kWifiEnabled, ui.wifi_enabled, "wifi_enabled", Bool, nullptr, nullptr, 0),  // B11
    AQ_FIELD(kHubEnabled, ui.hub_enabled, "hub_enabled", Bool, nullptr, nullptr, 0),     // B11
    AQ_FIELD(kScd41Fast, ui.scd41_fast, "scd41_fast", Bool, nullptr, nullptr, 0),
    AQ_FIELD(kScd41Asc, ui.scd41_asc, "scd41_asc", Bool, nullptr, nullptr, 0),
    AQ_FIELD(kSsid, wifi_ssid, "wifi_ssid", Special, nullptr, nullptr, 0),               // GET만
    AQ_FIELD(kI2cKhz, ui.i2c_khz, nullptr, None, nullptr, nullptr, 0),                  // 메뉴에서만 (API로 안 바꿈)
    AQ_FIELD(kIgnoreMask, ui.ignore_mask, nullptr, None, nullptr, nullptr, 0),          // 메뉴에서만
    AQ_FIELD(kStMode, ui.st_mode, nullptr, None, nullptr, nullptr, 0),                  // 개발자 메뉴에서만
    AQ_FIELD(kStDirectEnabled, ui.st_direct_enabled, nullptr, None, nullptr, nullptr, 0),  // 개발자 메뉴에서만
    AQ_FIELD(kV5Scale, v5_scale, nullptr, None, nullptr, nullptr, 0),     // 옛 배율 (migrateVoltScale), API에 없음
    AQ_FIELD(kV33Scale, v33_scale, nullptr, None, nullptr, nullptr, 0),
    AQ_FIELD(kToken, token, nullptr, None, nullptr, nullptr, 0),                         // 비밀값: API에 없음
    AQ_FIELD(kPass, wifi_pass, nullptr, None, nullptr, nullptr, 0),
};
const size_t kFieldCount = sizeof kFields / sizeof kFields[0];

#undef AQ_CHOICE
#undef AQ_FIELD
#undef AQ_MEMBER_PTR

namespace {

// 태그로 찾기 (경고 기준·모르는 태그는 nullptr)
const FieldSpec* byTag(uint8_t tag) {
  if (tag == 0) return nullptr;
  for (size_t i = 0; i < kFieldCount; ++i)
    if (kFields[i].tag == tag) return &kFields[i];
  return nullptr;
}

void writeField(Writer& w, const Config& c, const FieldSpec& f) {
  switch (f.wire) {
    case Wire::Bool8: w.u8(f.tag, fieldRef<bool>(c, f) ? 1 : 0); break;
    case Wire::U8: w.u8(f.tag, fieldRef<uint8_t>(c, f)); break;
    case Wire::I16: w.i16(f.tag, fieldRef<int>(c, f)); break;
    case Wire::U16: w.i16(f.tag, fieldRef<uint16_t>(c, f)); break;
    case Wire::F32: w.f32(f.tag, fieldRef<float>(c, f)); break;
    case Wire::Str: w.str(f.tag, &fieldRef<char>(c, f)); break;
    case Wire::Bytes: w.raw(f.tag, &fieldRef<uint8_t>(c, f), f.size); break;
    case Wire::None: break;
  }
}

// 길이가 형식과 다르면 무시 (기본값 유지). 문자열은 버퍼에 맞게 자름
void readField(Config* c, const FieldSpec& f, const uint8_t* v, size_t n) {
  switch (f.wire) {
    case Wire::Bool8: if (n == 1) fieldRef<bool>(*c, f) = v[0] != 0; break;
    case Wire::U8: if (n == 1) fieldRef<uint8_t>(*c, f) = v[0]; break;
    case Wire::I16: if (n == 2) fieldRef<int>(*c, f) = rd16(v); break;
    case Wire::U16: if (n == 2) fieldRef<uint16_t>(*c, f) = static_cast<uint16_t>(rd16(v)); break;
    case Wire::F32: if (n == 4) fieldRef<float>(*c, f) = rdf(v); break;
    case Wire::Str: rdstr(&fieldRef<char>(*c, f), f.size, v, n); break;
    case Wire::Bytes: if (n == f.size) memcpy(&fieldRef<uint8_t>(*c, f), v, n); break;
    case Wire::None: break;
  }
}

}  // namespace

const FieldSpec* findField(const char* key) {
  if (key == nullptr) return nullptr;
  for (size_t i = 0; i < kFieldCount; ++i)
    if (kFields[i].key != nullptr && strcmp(kFields[i].key, key) == 0) return &kFields[i];
  return nullptr;
}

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
  for (size_t i = 0; i < kFieldCount; ++i) {  // 표의 숫자 필드: 범위(·칸) 밖이면 기본값
    const FieldSpec& f = kFields[i];
    if (f.json == Json::Int || f.json == Json::Hhmm) {
      fixed |= fixStepped(&fieldRef<int>(*c, f), *f.range, fieldRef<int>(d, f));
    } else if (f.json == Json::Choice) {
      int& v = fieldRef<int>(*c, f);
      if (!f.choices->has(v)) {
        v = fieldRef<int>(d, f);
        fixed = true;
      }
    } else if (f.json == Json::Float) {
      float& v = fieldRef<float>(*c, f);
      if (!inRange(v, f.frange->min, f.frange->max)) {
        v = fieldRef<float>(d, f);
        fixed = true;
      }
    }
  }
  // 아래는 손으로: 3.3V 경고 아래 < 위, 화면 칩 확인 상태, 옛 전압 배율·메인 구성·경고 기준·허브 주소·토큰·Wi-Fi
  if (c->v33_low_mv >= c->v33_high_mv) {
    c->v33_low_mv = d.v33_low_mv;
    c->v33_high_mv = d.v33_high_mv;
    fixed = true;
  }
  if (c->tft_try < 0 || c->tft_try > 2) { c->tft_try = 0; fixed = true; }
  for (int* p : {&c->tft_prev_panel, &c->tft_prev_invert}) {
    if (*p < kTftChoiceRange.min || *p > kTftChoiceRange.max) { *p = kTftAuto; fixed = true; }
  }
  for (float* s : {&c->v5_scale, &c->v33_scale}) {
    if (!inRange(*s, kVoltScaleRange.min, kVoltScaleRange.max)) {
      *s = 1.0f;
      fixed = true;
    }
  }
  if (c->ui.main_layout != ui::kLayoutAll && c->ui.main_layout != ui::kLayoutSelect) {
    c->ui.main_layout = d.ui.main_layout;
    fixed = true;
  }
  if (c->ui.i2c_khz != 0 && !ui::i2cKhzValid(c->ui.i2c_khz)) {  // 목록 밖 → 빌드 기본
    c->ui.i2c_khz = 0;
    fixed = true;
  }
  if (!ui::stModeValid(c->ui.st_mode)) {  // 모르는 방식 → 자동
    c->ui.st_mode = ui::kStModeAuto;
    fixed = true;
  }
  if (c->ui.ignore_mask & ~ui::kIgnoreAll) {  // 모르는 비트는 버림
    c->ui.ignore_mask &= ui::kIgnoreAll;
    fixed = true;
  }
  if (!ui::tempModeValid(c->ui.temp_source_mode)) {
    c->ui.temp_source_mode = d.ui.temp_source_mode;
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

bool migrateVoltScale(Config* c) {
  bool moved = false;
  auto move = [&moved](float* scale, int* offset, int nominal) {
    if (!inRange(*scale, kVoltScaleRange.min, kVoltScaleRange.max)) *scale = 1.0f;  // sanitize와 같음
    if (*scale == 1.0f) return;
    // 배율은 소수 4자리로 맞추고 보여 왔음 (API·시리얼 %.4f) → 정수로 계산해 float 오차 없이 반올림
    // (0.9857f는 0.98570001이라 float로 하면 -71.49994 → -71, 정수로는 5000 × -143 / 10000 = -71.5 → -72)
    const long s4 = lroundf(*scale * 10000.0f) - 10000;  // 배율 − 1 (× 10000)
    const long num = static_cast<long>(nominal) * s4;    // mV × 10000
    int mv = static_cast<int>((num >= 0 ? num + 5000 : num - 5000) / 10000);  // 0에서 먼 쪽으로 반올림
    if (mv < kVoltOffsetRange.min) mv = kVoltOffsetRange.min;
    if (mv > kVoltOffsetRange.max) mv = kVoltOffsetRange.max;
    *offset = mv;  // 더하지 않고 바꿈: 배율이 1이 아니면 아직 옮기지 않은 것 (옛 펌웨어는 0x40~ 태그를 지우고 씀)
    *scale = 1.0f;
    moved = true;
  };
  move(&c->v5_scale, &c->v5_offset_mv, kV5NominalMv);
  move(&c->v33_scale, &c->v33_offset_mv, kV33NominalMv);
  return moved;
}

size_t serialize(const Config& c, uint8_t* out, size_t cap) {
  if (cap < 11) return 0;
  Writer w(out + 7, cap - 11);
  // 태그 오름차순 (예전 손으로 쓴 순서와 같음 → 저장 바이트 불변, test_settings 골든 시험)
  for (int tag = 1; tag < kThrBase; ++tag) {
    const FieldSpec* f = byTag(static_cast<uint8_t>(tag));
    if (f != nullptr) writeField(w, c, *f);
  }
  for (int i = 0; i < ui::kItemCount; ++i) {
    const ui::Threshold& t = c.ui.thr[i];
    uint8_t b[17];
    b[0] = static_cast<uint8_t>(t.cond);
    memcpy(b + 1, t.warn, 8);    // ESP32·PC 모두 리틀 엔디언 IEEE754
    memcpy(b + 9, t.danger, 8);
    w.raw(static_cast<uint8_t>(kThrBase + i), b, sizeof b);
  }
  for (int tag = kHighBase; tag <= 0xFF; ++tag) {  // 경고 기준 뒤 태그 (오름차순 유지)
    const FieldSpec* f = byTag(static_cast<uint8_t>(tag));
    if (f != nullptr) writeField(w, c, *f);
  }
  if (!w.ok()) return 0;
  memcpy(out, "AQCF", 4);
  out[4] = kFormatVersion;
  out[5] = static_cast<uint8_t>(w.len());
  out[6] = static_cast<uint8_t>(w.len() >> 8);
  const size_t n = 7 + w.len();
  const uint32_t crc = util::crc32(out, n);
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
  if (crc != util::crc32(in, len - 4)) return false;

  const uint8_t* p = in + 7;
  const uint8_t* end = p + body;
  while (p + 2 <= end) {
    const uint8_t tag = p[0], n = p[1];
    const uint8_t* v = p + 2;
    if (v + n > end) {
      *out = Config();  // 앞에서 읽은 태그가 남지 않게 (CRC는 맞는데 TLV 길이가 틀린 blob)
      return false;
    }
    const FieldSpec* f = byTag(tag);
    if (f != nullptr) {
      readField(out, *f, v, n);
    } else if (tag >= kThrBase && tag < kThrBase + ui::kItemCount && n == 17 && v[0] <= 3) {
      ui::Threshold& t = out->ui.thr[tag - kThrBase];
      t.cond = static_cast<ui::Cond>(v[0]);
      memcpy(t.warn, v + 1, 8);
      memcpy(t.danger, v + 9, 8);
    }  // 모르는 태그는 건너뜀
    p = v + n;
  }
  sanitize(out);
  return true;
}

}  // namespace cfg
