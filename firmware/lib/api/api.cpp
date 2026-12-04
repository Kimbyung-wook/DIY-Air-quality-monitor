#include "api.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "graph_history.h"  // epochValid
#include "net_logic.h"

namespace api {

namespace {

void setErr(char* err, size_t cap, const char* fmt, const char* a = "") {
  if (err && cap) snprintf(err, cap, fmt, a);
}

// 소수 dec자리로 반올림한 숫자, NaN이면 null
void num(JsonObject o, const char* key, float v, int dec) {
  if (!isfinite(v)) {
    o[key] = nullptr;
    return;
  }
  if (dec == 0) {
    o[key] = static_cast<long>(lround(v));
    return;
  }
  const double m = pow(10.0, dec);
  o[key] = round(static_cast<double>(v) * m) / m;
}

void numArr(JsonArray a, float v) {
  const double r = round(static_cast<double>(v) * 10.0) / 10.0;
  if (r == floor(r) && fabs(r) < 1e9) a.add(static_cast<long>(r));
  else a.add(r);
}

size_t finish(const JsonDocument& doc, char* out, size_t cap) {
  if (doc.overflowed()) return 0;
  const size_t need = measureJson(doc);
  if (need + 1 > cap) return 0;
  return serializeJson(doc, out, cap);
}

void sensorStates(JsonObject o, const ui::Snapshot& s) {
  for (int i = 0; i < ui::kSensorCount; ++i) o[net::sensorKey(i)] = net::sensorStateKey(s.sensors[i]);
}

bool readFloat(JsonVariantConst v, float lo, float hi, float* out) {
  if (!v.is<float>()) return false;
  const float f = v.as<float>();
  if (!(f >= lo && f <= hi)) return false;
  *out = f;
  return true;
}

bool readSteppedInt(JsonVariantConst v, const ui::NumberRange& r, int* out) {
  if (!v.is<int>()) return false;
  const int k = v.as<int>();
  if (k < r.min || k > r.max || (k - r.min) % r.step != 0) return false;
  *out = k;
  return true;
}

int itemFromKey(const char* k) {
  for (int i = 0; i < ui::kItemCount; ++i)
    if (strcmp(k, itemKey(i)) == 0) return i;
  return -1;
}

// 메인 화면 구성 (REQ-UI-41, DEC-UI-32): "all" / "select"
bool readMainLayout(JsonVariantConst v, uint8_t* out) {
  if (!v.is<const char*>()) return false;
  const char* s = v.as<const char*>();
  if (strcmp(s, "all") == 0) *out = ui::kLayoutAll;
  else if (strcmp(s, "select") == 0) *out = ui::kLayoutSelect;
  else return false;
  return true;
}

// 선택 줄 4개: 항목 키 배열 (temp·rh 제외, 중복 허용)
bool readMainRows(JsonVariantConst v, uint8_t* out) {
  if (!v.is<JsonArrayConst>()) return false;
  JsonArrayConst a = v.as<JsonArrayConst>();
  if (a.size() != ui::kMainRows) return false;
  uint8_t tmp[ui::kMainRows];
  int k = 0;
  for (JsonVariantConst e : a) {
    const int item = e.is<const char*>() ? itemFromKey(e.as<const char*>()) : -1;
    if (!ui::rowItemValid(item)) return false;
    tmp[k++] = static_cast<uint8_t>(item);
  }
  memcpy(out, tmp, sizeof tmp);
  return true;
}

bool readThreshold(int item, JsonVariantConst v, ui::Threshold* t, char* err, size_t cap) {
  if (!v.is<JsonObjectConst>()) {
    setErr(err, cap, "thresholds.%s: object", itemKey(item));
    return false;
  }
  ui::Threshold r = *t;
  JsonVariantConst cond = v["cond"];
  if (!cond.isNull()) {
    if (!cond.is<const char*>() || !ui::condFromKey(cond.as<const char*>(), &r.cond)) {
      setErr(err, cap, "thresholds.%s.cond: over/under/in/out", itemKey(item));
      return false;
    }
  }
  const int n = ui::condValueCount(r.cond);
  const char* names[2] = {"warn", "danger"};
  float* dst[2] = {r.warn, r.danger};
  for (int k = 0; k < 2; ++k) {
    JsonVariantConst a = v[names[k]];
    if (a.isNull()) {
      if (r.cond != t->cond) {  // 조건을 바꾸면 값도 같이 보내야 함
        setErr(err, cap, "thresholds.%s: 조건을 바꾸면 warn·danger 필요", itemKey(item));
        return false;
      }
      continue;
    }
    if (!a.is<JsonArrayConst>() || a.size() != static_cast<size_t>(n)) {
      setErr(err, cap, "thresholds.%s: 값 개수가 조건과 다름", itemKey(item));
      return false;
    }
    for (int i = 0; i < n; ++i) {
      if (!a[i].is<float>()) {
        setErr(err, cap, "thresholds.%s: 숫자 아님", itemKey(item));
        return false;
      }
      dst[k][i] = a[i].as<float>();
    }
  }
  const ui::ThresholdError e = ui::validateThreshold(item, r);
  if (e != ui::ThresholdError::None) {
    if (err && cap) snprintf(err, cap, "thresholds.%s: %s", itemKey(item), ui::thresholdErrorText(e));
    return false;
  }
  *t = r;
  return true;
}

}  // namespace

const char* itemKey(int item) {
  static const char* const k[ui::kItemCount] = {"temp", "rh", "pm1", "co2", "pm25", "co", "pm10", "voc", "nox", "hcho"};
  return (item >= 0 && item < ui::kItemCount) ? k[item] : "?";
}

Route match(const char* method, const char* path) {
  if (method == nullptr || path == nullptr) return Route::NotFound;
  const bool get = strcmp(method, "GET") == 0, post = strcmp(method, "POST") == 0,
             del = strcmp(method, "DELETE") == 0;
  if (strcmp(path, "/api/status") == 0) return get ? Route::Status : Route::MethodNotAllowed;
  if (strcmp(path, "/api/info") == 0) return get ? Route::Info : Route::MethodNotAllowed;
  if (strcmp(path, "/api/settings") == 0)
    return get ? Route::SettingsGet : post ? Route::SettingsPost : Route::MethodNotAllowed;
  if (strcmp(path, "/api/calibrate/co2") == 0) return post ? Route::CalibrateCo2 : Route::MethodNotAllowed;
  if (strcmp(path, "/api/subscribe") == 0)
    return post ? Route::Subscribe : del ? Route::Unsubscribe : Route::MethodNotAllowed;
  if (strcmp(path, "/api/pair") == 0) return post ? Route::Pair : Route::MethodNotAllowed;
  return Route::NotFound;
}

bool needsAuth(Route r) {
  return r == Route::SettingsPost || r == Route::CalibrateCo2 || r == Route::Subscribe || r == Route::Unsubscribe;
}

bool authorized(const char* header, const char* token) {
  if (token == nullptr || token[0] == '\0' || header == nullptr) return false;
  const size_t a = strlen(header), b = strlen(token);
  uint8_t diff = static_cast<uint8_t>(a != b);
  for (size_t i = 0; i < b; ++i) diff |= static_cast<uint8_t>(token[i] ^ (i < a ? header[i] : 0));
  return diff == 0;
}

size_t buildStatus(const ui::Snapshot& s, bool hub_registered, char* out, size_t cap) {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  num(o, "pm1", s.pm1, 1);
  num(o, "pm25", s.pm25, 1);
  num(o, "pm4", s.pm4, 1);
  num(o, "pm10", s.pm10, 1);
  num(o, "voc_index", s.voc_index, 0);
  num(o, "nox_index", s.nox_index, 0);
  num(o, "hcho_ppb", s.hcho_ppb, 1);
  num(o, "co2_ppm", s.co2_ppm, 0);
  num(o, "co_ppm", s.co_ppm, 1);
  num(o, "temp_c", s.temp_c, 2);
  num(o, "rh", s.rh, 1);
  if (s.wifi_connected) o["wifi_rssi"] = s.wifi_rssi;
  else o["wifi_rssi"] = nullptr;
  sensorStates(o["status"].to<JsonObject>(), s);
  o["uptime_s"] = s.uptime_s;
  o["hub_registered"] = hub_registered;
  o["time_synced"] = s.time_synced;
  return finish(doc, out, cap);
}

size_t buildInfo(const ui::Snapshot& s, const InfoExtra& x, char* out, size_t cap) {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  o["fw"] = s.fw_version;
  o["uptime_s"] = s.uptime_s;
  o["device_id"] = x.device_id;
  o["hostname"] = x.hostname;
  o["mac"] = x.mac;
  o["ip"] = s.ip;
  sensorStates(o["sensors"].to<JsonObject>(), s);
  o["scd41_variant"] = s.scd41_variant;
  o["sen68_product"] = s.sen68_product;
  JsonObject sup = o["supply"].to<JsonObject>();
  num(sup, "v5", s.v5, 2);
  num(sup, "v5_min", s.v5_min, 2);
  num(sup, "v5_max", s.v5_max, 2);
  num(sup, "v3v3_sensor", s.v3v3_sensor, 2);
  num(sup, "v3v3_sensor_min", s.v3v3_min, 2);
  num(sup, "v3v3_sensor_max", s.v3v3_max, 2);
  o["reset_reason"] = x.reset_reason;
  o["boot_count"] = x.boot_count;
  o["brownout_count"] = x.brownout_count;
  o["watchdog_count"] = x.watchdog_count;
  o["time_synced"] = s.time_synced;
  if (s.time_synced) o["epoch"] = s.epoch;
  else o["epoch"] = nullptr;
  o["hub_registered"] = x.hub_registered;
  JsonObject frc = o["frc"].to<JsonObject>();
  frc["status"] = x.frc_status;
  if (strcmp(x.frc_status, "done") == 0) frc["correction_ppm"] = x.frc_correction_ppm;
  o["hub_online"] = s.hub_online;
  JsonObject fc = o["fan_clean"].to<JsonObject>();
  if (x.fan_clean.last_epoch != 0) fc["last_epoch"] = x.fan_clean.last_epoch;
  else fc["last_epoch"] = nullptr;
  fc["since_s"] = x.fan_clean.since_s;
  fc["days"] = x.fan_clean.days;
  fc["running"] = x.fan_clean.running;
  JsonObject ls = o["link"].to<JsonObject>();
  for (int i = 0; i < ui::kSensorCount; ++i) {
    JsonObject e = ls[net::sensorKey(i)].to<JsonObject>();
    e["ok"] = x.link[i].ok;
    e["nack"] = x.link[i].nack;
    e["crc"] = x.link[i].crc;
    e["timeout"] = x.link[i].timeout;
    e["restarts"] = x.link[i].restarts;
  }
  ls["i2c_recoveries"] = x.i2c_recoveries;
  ls["ze07_frames"] = x.ze07_frames;
  ls["ze07_bad_frames"] = x.ze07_bad_frames;
  o["panel"] = s.panel;
  o["free_heap"] = s.free_heap;
  o["free_psram"] = s.free_psram;
  return finish(doc, out, cap);
}

size_t buildSettings(const cfg::Config& c, char* out, size_t cap) {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  o["screen_timeout_s"] = c.ui.screen_timeout_s;
  o["brightness_pct"] = c.ui.brightness_pct;
  o["always_on"] = c.ui.always_on;
  o["altitude_m"] = c.ui.altitude_m;
  num(o, "sen68_temp_offset_c", c.sen68_temp_offset_c, 2);
  num(o, "v5_scale", c.v5_scale, 4);
  num(o, "v33_scale", c.v33_scale, 4);
  JsonObject th = o["thresholds"].to<JsonObject>();
  for (int i = 0; i < ui::kItemCount; ++i) {
    const ui::Threshold& t = c.ui.thr[i];
    JsonObject e = th[itemKey(i)].to<JsonObject>();
    e["cond"] = ui::condKey(t.cond);
    JsonArray w = e["warn"].to<JsonArray>(), d = e["danger"].to<JsonArray>();
    for (int k = 0; k < ui::condValueCount(t.cond); ++k) {
      numArr(w, t.warn[k]);
      numArr(d, t.danger[k]);
    }
  }
  JsonObject hub = o["subscribe"].to<JsonObject>();
  if (c.hub_host[0]) {
    hub["host"] = c.hub_host;
    hub["port"] = c.hub_port;
  } else {
    hub["host"] = nullptr;
    hub["port"] = nullptr;
  }
  o["sleep_enabled"] = c.ui.sleep_enabled;
  char hm[6];
  snprintf(hm, sizeof hm, "%02d:%02d", c.ui.sleep_start_min / 60, c.ui.sleep_start_min % 60);
  o["sleep_start"] = hm;
  snprintf(hm, sizeof hm, "%02d:%02d", c.ui.sleep_end_min / 60, c.ui.sleep_end_min % 60);
  o["sleep_end"] = hm;
  o["sleep_brightness_pct"] = c.ui.sleep_brightness_pct;
  o["tz_offset_min"] = c.tz_offset_min;
  o["fan_clean_days"] = c.fan_clean_days;
  o["main_layout"] = c.ui.main_layout == ui::kLayoutSelect ? "select" : "all";
  JsonArray rows = o["main_rows"].to<JsonArray>();
  for (int k = 0; k < ui::kMainRows; ++k) rows.add(itemKey(c.ui.main_rows[k]));
  o["wifi_ssid"] = c.wifi_ssid;
  return finish(doc, out, cap);
}

size_t buildPush(const char* event, const char* value, uint32_t ts, char* out, size_t cap) {
  JsonDocument doc;
  doc["event"] = event;
  doc["value"] = value;
  doc["ts"] = ts;
  return finish(doc, out, cap);
}

size_t buildError(const char* msg, char* out, size_t cap) {
  JsonDocument doc;
  doc["error"] = msg;
  return finish(doc, out, cap);
}

// "HH:MM" (00:00~23:50, 10분 단위) → 분
static bool readHhmm(JsonVariantConst v, int* out) {
  if (!v.is<const char*>()) return false;
  const char* s = v.as<const char*>();
  if (strlen(s) != 5 || s[2] != ':') return false;
  static const int kDigits[4] = {0, 1, 3, 4};
  for (int i = 0; i < 4; ++i)
    if (s[kDigits[i]] < '0' || s[kDigits[i]] > '9') return false;
  const int h = (s[0] - '0') * 10 + (s[1] - '0'), m = (s[3] - '0') * 10 + (s[4] - '0');
  if (h > 23 || m > 59 || m % 10 != 0) return false;
  *out = h * 60 + m;
  return true;
}

bool applySettings(const char* body, cfg::Config* io, char* err, size_t cap) {
  JsonDocument doc;
  if (body == nullptr || deserializeJson(doc, body) != DeserializationError::Ok || !doc.is<JsonObject>()) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  cfg::Config c = *io;
  for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
    const char* k = kv.key().c_str();
    JsonVariantConst v = kv.value();
    bool ok = true;
    if (strcmp(k, "screen_timeout_s") == 0) ok = readSteppedInt(v, ui::kTimeoutRange, &c.ui.screen_timeout_s);
    else if (strcmp(k, "brightness_pct") == 0) ok = readSteppedInt(v, ui::kBrightnessRange, &c.ui.brightness_pct);
    else if (strcmp(k, "altitude_m") == 0) ok = readSteppedInt(v, ui::kAltitudeRange, &c.ui.altitude_m);
    else if (strcmp(k, "always_on") == 0) {
      ok = v.is<bool>();
      if (ok) c.ui.always_on = v.as<bool>();
    } else if (strcmp(k, "sen68_temp_offset_c") == 0) ok = readFloat(v, -10, 10, &c.sen68_temp_offset_c);
    else if (strcmp(k, "v5_scale") == 0) ok = readFloat(v, 0.8f, 1.2f, &c.v5_scale);
    else if (strcmp(k, "v33_scale") == 0) ok = readFloat(v, 0.8f, 1.2f, &c.v33_scale);
    else if (strcmp(k, "sleep_enabled") == 0) {
      ok = v.is<bool>();
      if (ok) c.ui.sleep_enabled = v.as<bool>();
    } else if (strcmp(k, "sleep_start") == 0) ok = readHhmm(v, &c.ui.sleep_start_min);
    else if (strcmp(k, "sleep_end") == 0) ok = readHhmm(v, &c.ui.sleep_end_min);
    else if (strcmp(k, "sleep_brightness_pct") == 0)
      ok = readSteppedInt(v, ui::kSleepBrightnessRange, &c.ui.sleep_brightness_pct);
    else if (strcmp(k, "tz_offset_min") == 0) ok = readSteppedInt(v, ui::kTzRange, &c.tz_offset_min);
    else if (strcmp(k, "fan_clean_days") == 0) ok = readSteppedInt(v, ui::kFanCleanDaysRange, &c.fan_clean_days);
    else if (strcmp(k, "main_layout") == 0) ok = readMainLayout(v, &c.ui.main_layout);
    else if (strcmp(k, "main_rows") == 0) ok = readMainRows(v, c.ui.main_rows);
    else if (strcmp(k, "thresholds") == 0) {
      if (!v.is<JsonObjectConst>()) {
        setErr(err, cap, "thresholds: object");
        return false;
      }
      for (JsonPairConst t : v.as<JsonObjectConst>()) {
        const int item = itemFromKey(t.key().c_str());
        if (item < 0) {
          setErr(err, cap, "thresholds: 모르는 항목 %s", t.key().c_str());
          return false;
        }
        if (!readThreshold(item, t.value(), &c.ui.thr[item], err, cap)) return false;
      }
    } else {
      setErr(err, cap, "모르는 키 %s", k);
      return false;
    }
    if (!ok) {
      setErr(err, cap, "%s: 범위 밖이거나 형식이 틀림", k);
      return false;
    }
  }
  *io = c;
  return true;
}

bool parseSubscribe(const char* body, char host[16], uint16_t* port, uint32_t* epoch, char* err, size_t cap) {
  JsonDocument doc;
  if (body == nullptr || deserializeJson(doc, body) != DeserializationError::Ok || !doc.is<JsonObject>()) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  const char* h = doc["host"];
  if (h == nullptr || !cfg::isIpv4(h)) {
    setErr(err, cap, "host: IPv4 주소");
    return false;
  }
  if (!doc["port"].is<int>() || doc["port"].as<int>() < 1 || doc["port"].as<int>() > 65535) {
    setErr(err, cap, "port: 1~65535");
    return false;
  }
  JsonVariantConst t = doc["time"];
  uint32_t e = 0;
  if (!t.isNull()) {
    if (!t.is<uint32_t>() || !hist::epochValid(t.as<uint32_t>())) {
      setErr(err, cap, "time: UTC epoch 초 (2024년 이후)");
      return false;
    }
    e = t.as<uint32_t>();
  }
  snprintf(host, 16, "%s", h);
  *port = static_cast<uint16_t>(doc["port"].as<int>());
  *epoch = e;
  return true;
}

bool parseCalibrateCo2(const char* body, int* ppm, char* err, size_t cap) {
  JsonDocument doc;
  if (body == nullptr || deserializeJson(doc, body) != DeserializationError::Ok || !doc.is<JsonObject>()) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  if (!doc["ppm"].is<int>()) {
    setErr(err, cap, "ppm: 정수");
    return false;
  }
  const int v = doc["ppm"].as<int>();
  if (v < ui::kFrcRange.min || v > ui::kFrcRange.max) {
    if (err && cap) snprintf(err, cap, "ppm: %d~%d", ui::kFrcRange.min, ui::kFrcRange.max);
    return false;
  }
  *ppm = v;
  return true;
}

Response Service::json(int status, size_t n) {
  Response r;
  if (n == 0) {
    r.status = 500;
    snprintf(buf_, sizeof buf_, "{\"error\":\"응답이 너무 김\"}");
  } else {
    r.status = status;
  }
  r.body = buf_;
  return r;
}

bool AuthLimiter::locked(uint32_t now_ms) {
  if (locked_ && now_ms - lock_start_ms_ >= kLockMs) locked_ = false;
  return locked_;
}

uint32_t AuthLimiter::retryAfterS(uint32_t now_ms) {
  if (!locked(now_ms)) return 0;
  return (kLockMs - (now_ms - lock_start_ms_) + 999) / 1000;
}

void AuthLimiter::onFail(uint32_t now_ms) {
  fails_[head_] = now_ms;
  head_ = (head_ + 1) % (kMaxFails + 1);
  if (n_ < kMaxFails + 1) ++n_;
  int recent = 0;
  for (int i = 0; i < n_; ++i)
    if (now_ms - fails_[i] < kWindowMs) ++recent;
  if (recent > kMaxFails) {
    locked_ = true;
    lock_start_ms_ = now_ms;
    n_ = head_ = 0;  // 풀린 뒤에는 새로 셈
  }
}

Response Service::error(int status, const char* msg) { return json(status, buildError(msg, buf_, sizeof buf_)); }

Response Service::lockedResponse(uint32_t now_ms) {
  JsonDocument doc;
  doc["error"] = "토큰 오답이 많아 잠시 막음";
  doc["retry_after_s"] = limiter_.retryAfterS(now_ms);
  return json(429, finish(doc, buf_, sizeof buf_));
}

// 허브 연결 (REQ-SEC-11·12, DEC-SEC-06): 창이 열려 있을 때 한 번만 토큰을 주고 바로 닫음.
// 창이 닫혀 있을 때 온 요청은 토큰 오답과 같이 셈 (REQ-SEC-09)
Response Service::pair(const Request& q) {
  if (limiter_.locked(q.now_ms)) return lockedResponse(q.now_ms);
  const char* tok = b_->config().token;
  if (tok[0] == '\0' || !pair_.take(q.now_ms)) {
    limiter_.onFail(q.now_ms);
    return error(403, "허브 연결 대기 중이 아님 (측정기 메뉴 API 토큰 [허브 연결] 2초)");
  }
  b_->onPaired(q.remote_ip);
  JsonDocument doc;
  doc["token"] = tok;
  return json(200, finish(doc, buf_, sizeof buf_));
}

Response Service::handle(const Request& q) {
  const Route route = match(q.method, q.path);
  if (route == Route::NotFound) return error(404, "not found");
  if (route == Route::MethodNotAllowed) return error(405, "method not allowed");
  if (route == Route::Pair) return pair(q);
  if (needsAuth(route)) {
    if (limiter_.locked(q.now_ms)) return lockedResponse(q.now_ms);
    if (!authorized(q.token, b_->config().token)) {
      limiter_.onFail(q.now_ms);
      return error(401, "X-Auth-Token 필요");
    }
  }

  char err[96] = "";
  switch (route) {
    case Route::Status: {
      ui::Snapshot s;
      b_->snapshot(&s);
      b_->onStatusPolled(q.remote_ip);
      return json(200, buildStatus(s, b_->config().hub_host[0] != '\0', buf_, sizeof buf_));
    }
    case Route::Info: {
      ui::Snapshot s;
      InfoExtra x;
      b_->snapshot(&s);
      b_->info(&x);
      return json(200, buildInfo(s, x, buf_, sizeof buf_));
    }
    case Route::SettingsGet: return json(200, buildSettings(b_->config(), buf_, sizeof buf_));
    case Route::SettingsPost: {
      cfg::Config c = b_->config();
      if (!applySettings(q.body, &c, err, sizeof err)) return error(400, err);
      b_->applyConfig(c, false);
      return json(200, buildSettings(b_->config(), buf_, sizeof buf_));
    }
    case Route::CalibrateCo2: {
      int ppm = 0;
      if (!parseCalibrateCo2(q.body, &ppm, err, sizeof err)) return error(400, err);
      switch (b_->runFrc(ppm)) {
        case FrcStart::Accepted: break;
        case FrcStart::NotRunning: return error(409, "SCD41이 측정 중이 아님");
        case FrcStart::TooSoon: return error(409, "SCD41 측정 시작 후 3분이 지나야 함");
        case FrcStart::Busy: return error(409, "보정이 이미 진행 중");
        default: return error(400, "ppm 범위 밖");
      }
      JsonDocument doc;
      doc["ok"] = true;
      doc["ppm"] = ppm;
      doc["status"] = "running";
      return json(202, finish(doc, buf_, sizeof buf_));
    }
    case Route::Subscribe: {
      cfg::Config c = b_->config();
      uint32_t epoch = 0;
      if (!parseSubscribe(q.body, c.hub_host, &c.hub_port, &epoch, err, sizeof err)) return error(400, err);
      b_->applyConfig(c, true);
      const bool set = epoch != 0 && b_->onHubTime(epoch);
      JsonDocument doc;
      doc["ok"] = true;
      doc["time_set"] = set;
      doc["host"] = c.hub_host;
      doc["port"] = c.hub_port;
      return json(200, finish(doc, buf_, sizeof buf_));
    }
    case Route::Unsubscribe: {
      cfg::Config c = b_->config();
      c.hub_host[0] = '\0';
      c.hub_port = 0;
      b_->applyConfig(c, true);
      JsonDocument doc;
      doc["ok"] = true;
      return json(200, finish(doc, buf_, sizeof buf_));
    }
    default: return error(404, "not found");
  }
}

}  // namespace api
