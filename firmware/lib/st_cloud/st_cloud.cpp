#include "st_cloud.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace stc {

namespace {
const char* const kNames[kFieldCount] = {"device_id", "server_url", "sn", "pubkey", "prikey",
                                         "mnid", "dip_id", "dip_major", "dip_minor"};

bool isUuid(const char* s) {
  if (strlen(s) != 36) return false;
  for (int i = 0; i < 36; ++i) {
    const char ch = s[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (ch != '-') return false;
    } else if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'))) {
      return false;
    }
  }
  return true;
}

// ED25519 32바이트 = base64 44자 (끝 '=')
bool isKey(const char* s) {
  if (strlen(s) != 44 || s[43] != '=') return false;
  for (int i = 0; i < 43; ++i) {
    const char ch = s[i];
    if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '+' || ch == '/'))
      return false;
  }
  return true;
}

// "ssl://호스트:포트" (SDK iot_util_url_parse가 받는 형식, TLS만)
bool isUrl(const char* s) {
  if (strncmp(s, "ssl://", 6) != 0) return false;
  const char* host = s + 6;
  const char* colon = strrchr(host, ':');
  if (!colon || colon == host) return false;
  for (const char* p = host; p < colon; ++p)
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == '.'))
      return false;
  const char* port = colon + 1;
  if (!*port) return false;
  long v = 0;
  for (const char* p = port; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    v = v * 10 + (*p - '0');
    if (v > 65535) return false;
  }
  return v > 0;
}

bool isToken(const char* s, size_t maxlen) {
  const size_t n = strlen(s);
  if (n == 0 || n > maxlen) return false;
  for (size_t i = 0; i < n; ++i)
    if (s[i] <= ' ' || s[i] > '~' || s[i] == '=') return false;
  return true;
}

bool parseSmallInt(const char* s, int* out) {
  if (!*s || strlen(s) > 3) return false;
  int v = 0;
  for (const char* p = s; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    v = v * 10 + (*p - '0');
  }
  *out = v;
  return true;
}

void copy(char* dst, size_t cap, const char* src) {
  strncpy(dst, src, cap - 1);
  dst[cap - 1] = '\0';
}
}  // namespace

const char* fieldName(int f) { return (f >= 0 && f < kFieldCount) ? kNames[f] : "?"; }

int fieldByName(const char* name) {
  for (int i = 0; i < kFieldCount; ++i)
    if (strcmp(name, kNames[i]) == 0) return i;
  return -1;
}

bool isSecret(int f) { return f == kPrikey; }

SetResult setField(Cred& c, int f, const char* v) {
  switch (f) {
    case kDeviceId:
      if (!isUuid(v)) return SetResult::BadValue;
      copy(c.device_id, sizeof c.device_id, v);
      return SetResult::Ok;
    case kServerUrl:
      if (strlen(v) >= sizeof c.server_url || !isUrl(v)) return SetResult::BadValue;
      copy(c.server_url, sizeof c.server_url, v);
      return SetResult::Ok;
    case kSn:
      if (!isToken(v, sizeof c.sn - 1)) return SetResult::BadValue;
      copy(c.sn, sizeof c.sn, v);
      return SetResult::Ok;
    case kPubkey:
    case kPrikey:
      if (!isKey(v)) return SetResult::BadValue;
      copy(f == kPubkey ? c.pubkey : c.prikey, sizeof c.pubkey, v);
      return SetResult::Ok;
    case kMnid:
      if (!isToken(v, sizeof c.mnid - 1)) return SetResult::BadValue;
      copy(c.mnid, sizeof c.mnid, v);
      return SetResult::Ok;
    case kDipId:
      if (!isUuid(v)) return SetResult::BadValue;
      copy(c.dip_id, sizeof c.dip_id, v);
      return SetResult::Ok;
    case kDipMajor:
    case kDipMinor: {
      int n = 0;
      if (!parseSmallInt(v, &n)) return SetResult::BadValue;
      (f == kDipMajor ? c.dip_major : c.dip_minor) = n;
      return SetResult::Ok;
    }
    default:
      return SetResult::UnknownField;
  }
}

bool hasField(const Cred& c, int f) {
  switch (f) {
    case kDeviceId: return c.device_id[0] != '\0';
    case kServerUrl: return c.server_url[0] != '\0';
    case kSn: return c.sn[0] != '\0';
    case kPubkey: return c.pubkey[0] != '\0';
    case kPrikey: return c.prikey[0] != '\0';
    case kMnid: return c.mnid[0] != '\0';
    case kDipId: return c.dip_id[0] != '\0';
    case kDipMajor: return c.dip_major >= 0;
    case kDipMinor: return c.dip_minor >= 0;
    default: return false;
  }
}

int firstMissing(const Cred& c) {
  for (int i = 0; i < kFieldCount; ++i)
    if (!hasField(c, i)) return i;
  return -1;
}

size_t serialize(const Cred& c, char* out, size_t cap) {
  size_t n = 0;
  for (int i = 0; i < kFieldCount; ++i) {
    if (!hasField(c, i)) continue;
    char num[8];
    const char* v = nullptr;
    switch (i) {
      case kDeviceId: v = c.device_id; break;
      case kServerUrl: v = c.server_url; break;
      case kSn: v = c.sn; break;
      case kPubkey: v = c.pubkey; break;
      case kPrikey: v = c.prikey; break;
      case kMnid: v = c.mnid; break;
      case kDipId: v = c.dip_id; break;
      case kDipMajor: snprintf(num, sizeof num, "%d", c.dip_major); v = num; break;
      default: snprintf(num, sizeof num, "%d", c.dip_minor); v = num; break;
    }
    const int w = snprintf(out + n, cap - n, "%s=%s\n", kNames[i], v);
    if (w < 0 || static_cast<size_t>(w) >= cap - n) return 0;
    n += static_cast<size_t>(w);
  }
  return n;
}

bool parse(const char* in, size_t n, Cred* c) {
  Cred r;
  char line[128];
  size_t pos = 0;
  while (pos < n) {
    size_t e = pos;
    while (e < n && in[e] != '\n') ++e;
    const size_t len = e - pos;
    if (len == 0 || len >= sizeof line) {
      wipe(&r);
      *c = Cred();
      return false;
    }
    memcpy(line, in + pos, len);
    line[len] = '\0';
    char* eq = strchr(line, '=');
    bool ok = eq != nullptr;
    if (ok) {
      *eq = '\0';
      const int f = fieldByName(line);
      ok = f >= 0 && setField(r, f, eq + 1) == SetResult::Ok;
    }
    memset(line, 0, sizeof line);
    if (!ok) {
      wipe(&r);
      *c = Cred();
      return false;
    }
    pos = e + 1;
  }
  *c = r;
  wipe(&r);
  return true;
}

void wipe(Cred* c) {
  volatile char* p = reinterpret_cast<volatile char*>(c);
  for (size_t i = 0; i < sizeof(Cred); ++i) p[i] = 0;
  c->dip_major = -1;
  c->dip_minor = -1;
}

// --- 보내기 규칙 ---
namespace {
struct ItemInfo {
  const char* cap;
  const char* attr;
  const char* unit;
  float step;
};
// 단위 문자열은 SmartThings 표준 capability 정의 그대로 ("μg/m^3"는 UTF-8 바이트로 적음: 글꼴 검사 대상 밖)
const ItemInfo kItems[kItemCount] = {
    {"carbonDioxideMeasurement", "carbonDioxide", "ppm", 1.0f},
    {"carbonMonoxideMeasurement", "carbonMonoxideLevel", "ppm", 0.1f},
    {"veryFineDustSensor", "veryFineDustLevel", "\xCE\xBCg/m^3", 1.0f},
    {"fineDustSensor", "fineDustLevel", "\xCE\xBCg/m^3", 1.0f},
    {"dustSensor", "dustLevel", "\xCE\xBCg/m^3", 1.0f},
    {"formaldehydeMeasurement", "formaldehydeLevel", "ppm", 0.001f},
    {"temperatureMeasurement", "temperature", "C", 0.1f},
    {"relativeHumidityMeasurement", "humidity", "%", 1.0f},
    {"towerbrook05775.vocIndex", "vocIndex", nullptr, 1.0f},
    {"towerbrook05775.noxIndex", "noxIndex", nullptr, 1.0f},
    {"dustSensor", "fineDustLevel", "\xCE\xBCg/m^3", 1.0f},
};
}  // namespace

const char* itemCapability(int i) { return (i >= 0 && i < kItemCount) ? kItems[i].cap : "?"; }
const char* itemAttribute(int i) { return (i >= 0 && i < kItemCount) ? kItems[i].attr : "?"; }
const char* itemUnit(int i) { return (i >= 0 && i < kItemCount) ? kItems[i].unit : nullptr; }
bool itemCustom(int i) { return i == kVoc || i == kNox; }
float itemStep(int i) { return (i >= 0 && i < kItemCount) ? kItems[i].step : 1.0f; }

int Publisher::pick(const float v[kItemCount], const bool ok[kItemCount], uint32_t now, bool out[kItemCount],
                    float rounded[kItemCount]) {
  if (!window_valid_ || now - window_start_ >= kWindowMs) {
    window_start_ = now;
    window_count_ = 0;
    window_valid_ = true;
  }
  int n = 0;
  for (int i = 0; i < kItemCount; ++i) {
    out[i] = false;
    rounded[i] = NAN;
    if (!ok[i] || isnan(v[i]) || isinf(v[i])) continue;
    const float step = kItems[i].step;
    const float r = roundf(v[i] / step) * step;
    rounded[i] = r;
    if (have_[i] && fabsf(r - last_[i]) < step * 0.5f) continue;   // 안 바뀜
    if (have_[i] && now - last_ms_[i] < kMinIntervalMs) continue;  // 너무 빠름
    if (window_count_ + n >= kMaxPerWindow) continue;              // 이번 창 다 씀
    out[i] = true;
    ++n;
  }
  return n;
}

void Publisher::sent(const bool which[kItemCount], const float rounded[kItemCount], uint32_t now) {
  for (int i = 0; i < kItemCount; ++i) {
    if (!which[i]) continue;
    have_[i] = true;
    last_[i] = rounded[i];
    last_ms_[i] = now;
    ++window_count_;
  }
}

void Publisher::reset() { *this = Publisher(); }

void sensorSummary(const char* const state[kStatusSensors], char* out, size_t cap) {
  static const char* const kName[kStatusSensors] = {"sen68", "scd41", "sht45", "ze07"};
  if (cap == 0) return;
  out[0] = '\0';
  size_t n = 0;
  for (int i = 0; i < kStatusSensors; ++i) {
    const char* s = state[i];
    if (!s || strcmp(s, "ok") == 0) continue;
    const char* t = strcmp(s, "missing") == 0 ? "없음" : strcmp(s, "warmup") == 0 ? "예열 중" : strcmp(s, "error") == 0 ? "오류" : s;
    const int w = snprintf(out + n, cap - n, "%s%s: %s", n ? ", " : "", kName[i], t);
    if (w < 0 || static_cast<size_t>(w) >= cap - n) {
      out[n] = '\0';  // 안 들어가는 센서는 통째로 뺌 (글자가 중간에 잘리지 않게)
      break;
    }
    n += static_cast<size_t>(w);
  }
  if (n == 0) snprintf(out, cap, "%s", "정상");
}

bool TextPublisher::due(const char* text, uint32_t now) const {
  return !have_ || (strcmp(text, last_) != 0 && now - last_ms_ >= kMinIntervalMs);
}

void TextPublisher::sent(const char* text, uint32_t now) {
  snprintf(last_, sizeof last_, "%s", text);
  last_ms_ = now;
  have_ = true;
}

}  // namespace stc
