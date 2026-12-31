#include "api.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "aq_util.h"  // epochValid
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

// 한 번만 훑음 (D6): serializeJson은 cap 바이트까지 쓰고 쓴 수를 돌려주므로, cap을 다 썼으면('\0' 자리 없음) 잘린 것
size_t finish(const JsonDocument& doc, char* out, size_t cap) {
  if (doc.overflowed() || cap == 0) return 0;
  const size_t n = serializeJson(doc, out, cap);
  if (n >= cap) {
    out[0] = '\0';
    return 0;
  }
  return n;
}

// 요청 본문 JSON 읽기: 중첩은 4단계까지 (설정의 thresholds.<항목>.warn[] 배열이 가장 깊은 4단계, D6)
constexpr uint8_t kMaxNesting = 4;
bool parseBody(JsonDocument& doc, const char* body) {
  return body != nullptr &&
         deserializeJson(doc, body, DeserializationOption::NestingLimit(kMaxNesting)) == DeserializationError::Ok &&
         doc.is<JsonObject>();
}

void sensorStates(JsonObject o, const ui::Snapshot& s) {
  for (int i = 0; i < ui::kSensorCount; ++i) o[net::sensorKey(i)] = net::sensorStateKey(s.sensors[i]);
}

// 값을 무시하는 항목 (개발자 메뉴 › 센서 값 무시): "sen68" "scd41" "sht45" "ze07" "v5" "v3v3_sensor"
void ignoredList(JsonArray a, const ui::Snapshot& s) {
  for (int i = 0; i < ui::kSensorCount; ++i)
    if (s.sensorIgnored(i)) a.add(net::sensorKey(i));
  if (s.ignored & ui::kIgnoreV5) a.add("v5");
  if (s.ignored & ui::kIgnoreV33) a.add("v3v3_sensor");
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

// 온습도 출처 (REQ-SEN-03): "auto"·"sht45"·"sen68"·"scd41"
bool readTempMode(JsonVariantConst v, uint8_t* out) {
  if (!v.is<const char*>()) return false;
  const char* s = v.as<const char*>();
  for (int m = 0; m < ui::kTempModeCount; ++m) {
    if (strcmp(s, ui::tempModeKey(m)) == 0) {
      *out = static_cast<uint8_t>(m);
      return true;
    }
  }
  return false;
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
  if (strcmp(path, "/api/voltage") == 0) return get ? Route::Voltage : Route::MethodNotAllowed;
  if (strcmp(path, "/api/i2c_log") == 0) return get ? Route::I2cLog : Route::MethodNotAllowed;
  if (strcmp(path, "/api/log") == 0) return get ? Route::EvLog : Route::MethodNotAllowed;
  if (strcmp(path, "/api/control") == 0) return post ? Route::Control : Route::MethodNotAllowed;
  return Route::NotFound;
}

bool needsAuth(Route r) {
  return r == Route::SettingsPost || r == Route::CalibrateCo2 || r == Route::Subscribe || r == Route::Unsubscribe ||
         r == Route::Control;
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
  // 대표 온습도를 준 센서 (REQ-SEN-03): "sht45"|"sen68"|"scd41", 없으면 null
  if (const char* src = ui::tempSourceKey(s.temp_source)) o["temp_source"] = src;
  else o["temp_source"] = nullptr;
  if (s.wifi_connected) o["wifi_rssi"] = s.wifi_rssi;
  else o["wifi_rssi"] = nullptr;
  // 값을 무시한 센서는 상태도 null (Edge 드라이버는 모르는 글자를 이상으로 보이지만 null은 건너뜀), 이름은 "ignored"에
  JsonObject so = o["status"].to<JsonObject>();
  sensorStates(so, s);
  for (int i = 0; i < ui::kSensorCount; ++i)
    if (s.sensorIgnored(i)) so[net::sensorKey(i)] = nullptr;
  ignoredList(o["ignored"].to<JsonArray>(), s);
  // 예열 (REQ-SEN-17, DEC-SEN-10): 예열 중인 값은 위에서 null, 남은 초는 여기 (예열 중인 것만). 학습 중 목록
  static const char* const kWarmKey[ui::kWarmCount] = {"pm", "voc", "nox", "hcho", "co2", "co"};
  JsonObject wo = o["warmup_s"].to<JsonObject>();
  JsonArray la = o["learning"].to<JsonArray>();
  for (int w = 0; w < ui::kWarmCount; ++w) {
    if (s.warm_left_s[w] > 0) wo[kWarmKey[w]] = s.warm_left_s[w];
    if (s.learning[w]) la.add(kWarmKey[w]);
  }
  o["uptime_s"] = s.uptime_s;
  o["hub_registered"] = hub_registered;
  o["time_synced"] = s.time_synced;  // 확정만 (false면 드라이버가 구독으로 시각을 다시 줌, REQ-ST-18)
  o["time_estimated"] = s.time_estimated;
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
  sensorStates(o["sensors"].to<JsonObject>(), s);  // 통신 점검용: 무시해도 드라이버 상태 그대로
  ignoredList(o["ignored"].to<JsonArray>(), s);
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
  JsonObject ota = o["ota"].to<JsonObject>();
  ota["slot"] = x.ota_slot;
  ota["pending"] = x.ota_pending;
  ota["previous"] = x.ota_previous;
  ota["reverted"] = x.ota_reverted;
  JsonObject ck = o["clock"].to<JsonObject>();  // 시계 밀림 학습 (사용자 2026-12-28)
  num(ck, "drift_ppm", x.clock_drift_valid ? x.clock_drift_ppm : NAN, 1);
  num(ck, "learned_h", x.clock_learned_h, 1);
  num(ck, "segment_h", x.clock_segment_h, 1);
  ck["samples"] = x.clock_samples;
  num(ck, "segment_ppm", x.clock_segment_known ? x.clock_segment_ppm : NAN, 1);
  num(ck, "segment_err_ppm", x.clock_segment_known ? x.clock_segment_err_ppm : NAN, 1);
  o["time_synced"] = s.time_synced;
  o["time_estimated"] = s.time_estimated;
  // 추정이어도 epoch를 넣음 (드라이버는 epoch를 안 읽고 time_synced만 봄, edge-driver init.lua). time_estimated로 구별
  if ((s.time_synced || s.time_estimated) && s.epoch != 0) o["epoch"] = s.epoch;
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
  o["fan_state"] = x.fan_state;
  JsonObject ls = o["link"].to<JsonObject>();
  for (int i = 0; i < ui::kSensorCount; ++i) {
    JsonObject e = ls[net::sensorKey(i)].to<JsonObject>();
    e["ok"] = x.link[i].ok;
    e["nack"] = x.link[i].nack;
    e["crc"] = x.link[i].crc;
    e["timeout"] = x.link[i].timeout;
    e["restarts"] = x.link[i].restarts;
    if (x.link[i].last_error) e["last_error"] = x.link[i].last_error;
    else e["last_error"] = nullptr;
  }
  ls["i2c_recoveries"] = x.i2c_recoveries;
  ls["ze07_frames"] = x.ze07_frames;
  ls["ze07_bad_frames"] = x.ze07_bad_frames;
  o["panel"] = s.panel;
  o["free_heap"] = s.free_heap;
  o["heap_total"] = s.heap_total;
  o["free_heap_min_24h"] = s.free_heap_min_24h;  // B9 (0.3.1): 최근 24시간 (켠 지 24시간 전이면 켠 뒤), 0 = 아직 없음
  o["free_heap_max_24h"] = s.free_heap_max_24h;
  o["free_heap_min_boot"] = x.free_heap_min_boot;  // 0.3.2: free_heap·heap_total과 같은 8비트 힙 기준 (InfoExtra 주석)
  o["heap_max_block"] = x.heap_max_block;
  o["hist_iram_bytes"] = x.hist_iram_bytes;
  JsonObject nt = o["net"].to<JsonObject>();  // 송신 통계 (0.3.2)
  nt["http_ok"] = x.http_ok;
  nt["http_fail"] = x.http_fail;
  nt["push_ok"] = x.push_ok;
  nt["push_fail"] = x.push_fail;
  o["free_psram"] = s.free_psram;
  // SEN68 VOC 기록용 (사용자 2026-12-25): raw_voc·raw_nox ticks, VOC 알고리즘 상태 8바이트 16진수 원본, 읽은 지 초
  const VocDebug vd = s.sensorIgnored(ui::kSen68) ? VocDebug() : x.voc_debug;  // 무시 중이면 원시값도 null
  JsonObject vo = o["voc_debug"].to<JsonObject>();
  if (vd.has_raw && vd.raw_voc != 0xFFFF) vo["raw_voc"] = vd.raw_voc;
  else vo["raw_voc"] = nullptr;
  if (vd.has_raw && vd.raw_nox != 0xFFFF) vo["raw_nox"] = vd.raw_nox;
  else vo["raw_nox"] = nullptr;
  if (vd.has_raw) vo["raw_age_s"] = vd.raw_age_s;
  else vo["raw_age_s"] = nullptr;
  if (vd.has_state) {
    char hex[17];
    for (int i = 0; i < 8; ++i) snprintf(hex + 2 * i, 3, "%02x", vd.state[i]);
    vo["state"] = hex;  // ArduinoJson이 복사 (const char*가 아닌 char[]로 넘김)
    vo["state_age_s"] = vd.state_age_s;
  } else {
    vo["state"] = nullptr;
    vo["state_age_s"] = nullptr;
  }
  // 주기 I2C 점검 (사용자 2026-12-25, 기록용): 60초마다 알려진 주소 ACK, 선은 읽기만. 센서 상태·link와 따로
  const I2cScanLog& is = x.i2c_scan;
  JsonObject io = o["i2c_scan"].to<JsonObject>();
  io["runs"] = is.runs;
  if (is.runs) io["age_s"] = is.age_s;
  else io["age_s"] = nullptr;
  io["deferred"] = is.deferred;
  JsonObject ia = io["addr"].to<JsonObject>();
  for (int i = 0; i < I2cScanLog::kAddrs; ++i) {
    char key[6];
    snprintf(key, sizeof key, "0x%02X", is.addr[i]);
    JsonObject a = ia[key].to<JsonObject>();  // ArduinoJson이 키를 복사 (char[])
    a["ack"] = is.ack[i];
    a["nack"] = is.nack[i];
    if (is.runs) a["last"] = is.last_ack[i];
    else a["last"] = nullptr;
  }
  if (is.lines_known) {
    io["sda_low"] = is.sda_low;
    io["scl_low"] = is.scl_low;
  } else {
    io["sda_low"] = nullptr;
    io["scl_low"] = nullptr;
  }
  if (is.lines_known && is.runs) {
    io["sda_last"] = is.last_sda_high ? "high" : "low";
    io["scl_last"] = is.last_scl_high ? "high" : "low";
  } else {
    io["sda_last"] = nullptr;
    io["scl_last"] = nullptr;
  }
  io["skipped"] = is.skipped;
  io["interval_ms"] = is.interval_ms;
  io["fast_entries"] = is.fast_entries;
  io["problems"] = is.problems;
  io["log_end"] = is.log_end;
  io["khz"] = is.khz;
  JsonObject ro = o["remote"].to<JsonObject>();  // 원격 제어 (0.4.2)
  ro["allowed"] = x.remote_allowed;
  JsonArray ra = ro["active"].to<JsonArray>();
  for (int h = 0; h < remote::kHoldCount; ++h)
    if (x.remote_active & (1u << h)) ra.add(remote::holdName(static_cast<remote::Hold>(h)));
  ro["left_s"] = x.remote_left_s;
  return finish(doc, out, cap);
}

// GET /api/i2c_log (ArduinoJson 없이 버퍼에 바로: 힙을 안 씀). 사건 한 줄 = [ms, 종류, a, b]
//   scan    [ms,"scan",응답 비트(1=0x44 2=0x62 4=0x6B), 표시(1 SDA high·2 SCL high·4 선 모름·8 ping 안 함·16 빠른 점검)]
//   err     [ms,"err","sen68"|"scd41"|"sht45","nack"|"crc"|"timeout"]
//   recover [ms,"recover",요청 센서 비트(1 SHT45·2 SCD41·4 SEN68), 1=문제로 셈]
//   co2     [ms,"co2",0,ppm]   SCD41 새 값 수신 (정확한 측정 순간 대신)
//   fan     [ms,"fan","start"|"done"|"failed",0]
//   status  [ms,"status",0,SEN68 상태 레지스터]
//   mode    [ms,"mode",빠른 이유 비트(1 문제·2 SEN68 팬 세정 구간),간격 ms]
//   restart [ms,"restart","sen68"|"scd41"|"sht45",0]   응답하던 센서가 초기화부터 다시
//   state   [ms,"state","sen68"|"scd41"|"sht45"|"ze07","missing"|"warmup"|"ok"|"error"]
//   line    [ms,"line","sda"|"scl","low"|"high"]   쉬는 버스에서 LOW 시작·풀림
//   boot    [ms,"boot",리셋 이유 키,부팅 횟수 하위 16비트]   첫 항목
//   action  [ms,"action","fan_clean"|"sen68_reset"|"sht45_heat"|"scd41_test"|"scd41_reset","start"|"done"|"failed"]
//           센서 기능 (메뉴 2초 누름). '지금 청소'는 fan 줄도 같이 남음
//   remote  [ms,"remote","sen68_stop"|"scd41_stop"|"sht45_stop"|"screen"|"brightness"|"wifi_quiet","start"|"end"|"timeout"|"release"]
//           원격 제어 임시 상태 (0.4.2, POST /api/control). 한 번 동작(팬 청소 등)은 action 줄
//   scan의 b 비트: 32 SEN68 팬 세정 중(0x6B 안 함)·64 센서 기능 중인 주소 안 함
//   recover의 b 비트: 1 문제로 셈·2 풀림(SDA HIGH)·4 전 SDA·8 전 SCL·16 뒤 SDA·32 뒤 SCL (HIGH면 1)·64 선 모름·128 부팅 때
size_t buildI2cLog(const I2cLogPage& p, char* out, size_t cap) {
  static const char* const kSensor[] = {"sen68", "scd41", "sht45", "ze07"};
  static const char* const kState[] = {"missing", "warmup", "ok", "error"};
  static const char* const kErr[] = {"nack", "crc", "timeout"};
  static const char* const kFan[] = {"start", "done", "failed"};
  // sensors::Action 순서 (None 포함, info_bridge.h static_assert)
  static const char* const kAction[] = {"none", "fan_clean", "sen68_reset", "sht45_heat", "scd41_test", "scd41_reset"};
  static const size_t kTail = 96;  // 끝맺음("],"next":…,"more":…}) 자리
  if (cap < 256) return 0;
  size_t n = static_cast<size_t>(snprintf(
      out, cap,
      "{\"boot_count\":%lu,\"reset_reason\":\"%s\",\"now_ms\":%lu,\"cap\":%lu,\"first\":%lu,\"end\":%lu,"
      "\"from\":%lu,\"lost\":%lu,\"restart\":%s,\"events\":[",
      static_cast<unsigned long>(p.boot_count), p.reset_reason ? p.reset_reason : "unknown",
      static_cast<unsigned long>(p.now_ms), static_cast<unsigned long>(p.cap), static_cast<unsigned long>(p.first),
      static_cast<unsigned long>(p.end), static_cast<unsigned long>(p.from), static_cast<unsigned long>(p.lost),
      p.restart ? "true" : "false"));
  int written = 0;
  for (int i = 0; i < p.n; ++i) {
    const I2cLogEvent& e = p.ev[i];
    char line[64];
    const unsigned long ms = e.ms, d = e.data;
    const char* sep = written ? "," : "";
    int k = 0;
    switch (e.kind) {
      case I2cLogKind::Scan: k = snprintf(line, sizeof line, "%s[%lu,\"scan\",%u,%lu]", sep, ms, e.arg, d); break;
      case I2cLogKind::Err:
        k = snprintf(line, sizeof line, "%s[%lu,\"err\",\"%s\",\"%s\"]", sep, ms, kSensor[e.arg < 3 ? e.arg : 0],
                     kErr[d < 3 ? d : 0]);
        break;
      case I2cLogKind::Recover: k = snprintf(line, sizeof line, "%s[%lu,\"recover\",%u,%lu]", sep, ms, e.arg, d); break;
      case I2cLogKind::Co2: k = snprintf(line, sizeof line, "%s[%lu,\"co2\",0,%lu]", sep, ms, d); break;
      case I2cLogKind::Fan:
        k = snprintf(line, sizeof line, "%s[%lu,\"fan\",\"%s\",0]", sep, ms, kFan[d < 3 ? d : 0]);
        break;
      case I2cLogKind::Status: k = snprintf(line, sizeof line, "%s[%lu,\"status\",0,%lu]", sep, ms, d); break;
      case I2cLogKind::Mode: k = snprintf(line, sizeof line, "%s[%lu,\"mode\",%u,%lu]", sep, ms, e.arg, d); break;
      case I2cLogKind::Restart:
        k = snprintf(line, sizeof line, "%s[%lu,\"restart\",\"%s\",0]", sep, ms, kSensor[e.arg < 4 ? e.arg : 0]);
        break;
      case I2cLogKind::State:
        k = snprintf(line, sizeof line, "%s[%lu,\"state\",\"%s\",\"%s\"]", sep, ms, kSensor[e.arg < 4 ? e.arg : 0],
                     kState[d < 4 ? d : 0]);
        break;
      case I2cLogKind::Line:
        k = snprintf(line, sizeof line, "%s[%lu,\"line\",\"%s\",\"%s\"]", sep, ms, e.arg ? "scl" : "sda",
                     d ? "low" : "high");
        break;
      case I2cLogKind::Action:
        k = snprintf(line, sizeof line, "%s[%lu,\"action\",\"%s\",\"%s\"]", sep, ms, kAction[e.arg < 6 ? e.arg : 0],
                     kFan[d < 3 ? d : 0]);
        break;
      case I2cLogKind::Remote: {
        static const char* const kRemote[] = {"end", "start", "timeout", "release"};
        k = snprintf(line, sizeof line, "%s[%lu,\"remote\",\"%s\",\"%s\"]", sep, ms,
                     remote::holdName(static_cast<remote::Hold>(e.arg)), kRemote[d < 4 ? d : 0]);
        break;
      }
      default:  // Boot
        k = snprintf(line, sizeof line, "%s[%lu,\"boot\",\"%s\",%lu]", sep, ms, net::resetReasonKey(e.arg), d);
        break;
    }
    if (k <= 0 || n + static_cast<size_t>(k) + kTail >= cap) break;
    memcpy(out + n, line, static_cast<size_t>(k));
    n += static_cast<size_t>(k);
    ++written;
  }
  const uint32_t next = p.from + static_cast<uint32_t>(written);
  const int t = snprintf(out + n, cap - n, "],\"next\":%lu,\"more\":%s}", static_cast<unsigned long>(next),
                         next < p.end ? "true" : "false");
  if (t <= 0 || n + static_cast<size_t>(t) >= cap) return 0;
  return n + static_cast<size_t>(t);
}

// GET /api/voltage (ArduinoJson 없이 버퍼에 바로). 다 안 들어가면 앞쪽만 쓰고 next로 이어 읽게 함
size_t buildVoltage(const VoltagePage& p, char* out, size_t cap) {
  static const size_t kTail = 48;
  if (cap < 384) return 0;
  size_t n = static_cast<size_t>(snprintf(
      out, cap,
      "{\"boot_count\":%lu,\"now_ms\":%lu,\"cap\":%lu,\"first\":%lu,\"end\":%lu,\"from\":%lu,\"lost\":%lu,\"restart\":%s,"
      "\"fields\":[\"ms\",\"v5_avg\",\"v5_min\",\"v5_max\",\"v33_avg\",\"v33_min\",\"v33_max\"],\"points\":[",
      static_cast<unsigned long>(p.boot_count), static_cast<unsigned long>(p.now_ms), static_cast<unsigned long>(p.cap),
      static_cast<unsigned long>(p.first), static_cast<unsigned long>(p.end), static_cast<unsigned long>(p.from),
      static_cast<unsigned long>(p.lost), p.restart ? "true" : "false"));
  int written = 0;
  for (int i = 0; i < p.n; ++i) {
    char line[64];
    int k = snprintf(line, sizeof line, "%s[%lu", written ? "," : "", static_cast<unsigned long>(p.pt[i].ms));
    for (int ch = 0; ch < VoltagePage::kChannels; ++ch) {
      const uint16_t* v = p.pt[i].mv[ch];
      const size_t left = sizeof line - static_cast<size_t>(k);
      k += v[0] ? snprintf(line + k, left, ",%u,%u,%u", v[0], v[1], v[2]) : snprintf(line + k, left, ",null,null,null");
    }
    line[k++] = ']';  // 가장 긴 줄 48자
    if (n + static_cast<size_t>(k) + kTail >= cap) break;
    memcpy(out + n, line, static_cast<size_t>(k));
    n += static_cast<size_t>(k);
    ++written;
  }
  const uint32_t next = p.from + static_cast<uint32_t>(written);
  const int t = snprintf(out + n, cap - n, "],\"next\":%lu,\"more\":%s}", static_cast<unsigned long>(next),
                         next < p.end ? "true" : "false");
  if (t <= 0 || n + static_cast<size_t>(t) >= cap) return 0;
  return n + static_cast<size_t>(t);
}

// GET /api/voltage?raw=N. 한 쪽에 많이 담으려고 항목별 배열 셋 (표본 하나 14자쯤). 들어갈 개수를 먼저 셈
size_t buildVoltageRaw(const VoltageRawPage& p, char* out, size_t cap) {
  static const size_t kTail = 72;  // 배열 사이 이름 + "],"next":…,"more":false}" + 끝 0
  if (cap < 384) return 0;
  size_t n = static_cast<size_t>(snprintf(
      out, cap,
      "{\"boot_count\":%lu,\"now_ms\":%lu,\"cap\":%lu,\"first\":%lu,\"end\":%lu,\"from\":%lu,\"lost\":%lu,\"restart\":%s,"
      "\"max_gap_ms\":%lu,\"late\":%lu,\"sample_ms\":%lu,\"ms0\":%lu,\"gap\":[",
      static_cast<unsigned long>(p.boot_count), static_cast<unsigned long>(p.now_ms), static_cast<unsigned long>(p.cap),
      static_cast<unsigned long>(p.first), static_cast<unsigned long>(p.end), static_cast<unsigned long>(p.from),
      static_cast<unsigned long>(p.lost), p.restart ? "true" : "false", static_cast<unsigned long>(p.max_gap_ms),
      static_cast<unsigned long>(p.late), static_cast<unsigned long>(p.sample_ms), static_cast<unsigned long>(p.ms0)));
  auto put = [](char* b, size_t left, const VoltageRawPage::Point& q, int col) {
    if (col > 0 && q.mv[col - 1] == 0) return static_cast<size_t>(snprintf(b, left, "null"));
    return static_cast<size_t>(snprintf(b, left, "%u", static_cast<unsigned>(col == 0 ? q.gap : q.mv[col - 1])));
  };
  int fit = 0;
  for (size_t used = n + kTail; fit < p.n; ++fit) {
    char tmp[8];
    for (int col = 0; col < 3; ++col) used += put(tmp, sizeof tmp, p.pt[fit], col) + 1;
    if (used >= cap) break;
  }
  static const char* const kNext[3] = {"],\"v5\":[", "],\"v33\":[", ""};
  for (int col = 0; col < 3; ++col) {
    for (int i = 0; i < fit; ++i) {
      if (i > 0) out[n++] = ',';
      n += put(out + n, cap - n, p.pt[i], col);
    }
    n += static_cast<size_t>(snprintf(out + n, cap - n, "%s", kNext[col]));
  }
  const uint32_t next = p.from + static_cast<uint32_t>(fit);
  const int t = snprintf(out + n, cap - n, "],\"next\":%lu,\"more\":%s}", static_cast<unsigned long>(next),
                         next < p.end ? "true" : "false");
  if (t <= 0 || n + static_cast<size_t>(t) >= cap) return 0;
  return n + static_cast<size_t>(t);
}

// GET /api/log (ArduinoJson 없이 버퍼에 바로). 다 안 들어가면 앞쪽만 쓰고 next로 이어 읽게 함
size_t buildEvLog(const EvLogPage& p, char* out, size_t cap) {
  static const size_t kTail = 64;
  if (cap < 256) return 0;
  size_t n = static_cast<size_t>(snprintf(
      out, cap, "{\"state\":\"%s\",\"session\":%u,\"first\":%lu,\"end\":%lu,\"last_alive\":{\"epoch\":%lu,\"uptime_s\":%lu,\"boot\":%lu},\"records\":[",
      p.state ? p.state : "off", p.session, static_cast<unsigned long>(p.first), static_cast<unsigned long>(p.end),
      static_cast<unsigned long>(p.alive_epoch), static_cast<unsigned long>(p.alive_uptime_s),
      static_cast<unsigned long>(p.alive_boot)));
  int written = 0;
  for (int i = 0; i < p.n; ++i) {
    const EvLogRecord& r = p.rec[i];
    char line[128];
    const int k = snprintf(line, sizeof line, "%s[%lu,%u,%u,%lu,%lu,\"%s\",%u,%lu,%u,%lu]", written ? "," : "",
                           static_cast<unsigned long>(r.seq), r.session, r.boot, static_cast<unsigned long>(r.uptime_ms),
                           static_cast<unsigned long>(r.epoch), r.kind ? r.kind : "?", r.arg,
                           static_cast<unsigned long>(r.data), r.count, static_cast<unsigned long>(r.last_ms));
    if (k <= 0 || n + static_cast<size_t>(k) + kTail >= cap) break;
    memcpy(out + n, line, static_cast<size_t>(k));
    n += static_cast<size_t>(k);
    ++written;
  }
  const uint32_t next = written ? p.rec[written - 1].seq + 1 : p.end;
  const int t = snprintf(out + n, cap - n, "],\"next\":%lu,\"more\":%s}", static_cast<unsigned long>(next),
                         next < p.end ? "true" : "false");
  if (t <= 0 || n + static_cast<size_t>(t) >= cap) return 0;
  return n + static_cast<size_t>(t);
}

// since 값: 10진 숫자만 (uint32 범위)
static bool parseSince(const char* s, uint32_t* v) {
  if (s == nullptr || *s == '\0') return false;
  uint64_t x = 0;
  for (int i = 0; s[i]; ++i) {
    if (s[i] < '0' || s[i] > '9' || i >= 10) return false;
    x = x * 10 + static_cast<uint64_t>(s[i] - '0');
  }
  if (x > 0xFFFFFFFFull) return false;
  *v = static_cast<uint32_t>(x);
  return true;
}

// 표(cfg::kFields)에 없는 형식의 GET 키: 경고 기준·허브 주소·메인 구성·SSID
static void writeSpecial(JsonObject o, const char* key, const cfg::Config& c) {
  if (strcmp(key, "thresholds") == 0) {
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
  } else if (strcmp(key, "subscribe") == 0) {
    JsonObject hub = o["subscribe"].to<JsonObject>();
    if (c.hub_host[0]) {
      hub["host"] = c.hub_host;
      hub["port"] = c.hub_port;
    } else {
      hub["host"] = nullptr;
      hub["port"] = nullptr;
    }
  } else if (strcmp(key, "main_layout") == 0) {
    o["main_layout"] = c.ui.main_layout == ui::kLayoutSelect ? "select" : "all";
  } else if (strcmp(key, "temp_source_mode") == 0) {
    o["temp_source_mode"] = ui::tempModeKey(c.ui.temp_source_mode);
  } else if (strcmp(key, "main_rows") == 0) {
    JsonArray rows = o["main_rows"].to<JsonArray>();
    for (int k = 0; k < ui::kMainRows; ++k) rows.add(itemKey(c.ui.main_rows[k]));
  } else if (strcmp(key, "wifi_ssid") == 0) {
    o["wifi_ssid"] = c.wifi_ssid;
  }
}

size_t buildSettings(const cfg::Config& c, char* out, size_t cap) {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  for (size_t i = 0; i < cfg::kFieldCount; ++i) {  // 표 순서 = 키 순서 (DES-NET-03)
    const cfg::FieldSpec& f = cfg::kFields[i];
    switch (f.json) {
      case cfg::Json::Bool: o[f.key] = cfg::fieldRef<bool>(c, f); break;
      case cfg::Json::Int:
      case cfg::Json::Choice: o[f.key] = cfg::fieldRef<int>(c, f); break;
      case cfg::Json::Hhmm: {
        const int m = cfg::fieldRef<int>(c, f);
        char hm[6];
        snprintf(hm, sizeof hm, "%02d:%02d", m / 60, m % 60);
        o[f.key] = hm;
        break;
      }
      case cfg::Json::Float: num(o, f.key, cfg::fieldRef<float>(c, f), f.decimals); break;
      case cfg::Json::Special: writeSpecial(o, f.key, c); break;
      case cfg::Json::None: break;  // 비밀값·허브 포트(subscribe에 포함)
    }
  }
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

// "HH:MM" → 분. 범위·칸은 표의 range (취침 시각 ui::kSleepTimeRange: 00:00~23:50, 10분 단위)
static bool readHhmm(JsonVariantConst v, const ui::NumberRange& r, int* out) {
  if (!v.is<const char*>()) return false;
  const char* s = v.as<const char*>();
  if (strlen(s) != 5 || s[2] != ':') return false;
  static const int kDigits[4] = {0, 1, 3, 4};
  for (int i = 0; i < 4; ++i)
    if (s[kDigits[i]] < '0' || s[kDigits[i]] > '9') return false;
  const int h = (s[0] - '0') * 10 + (s[1] - '0'), m = (s[3] - '0') * 10 + (s[4] - '0');
  if (h > 23 || m > 59) return false;
  const int k = h * 60 + m;
  if (k < r.min || k > r.max || (k - r.min) % r.step != 0) return false;
  *out = k;
  return true;
}

bool applySettings(const char* body, cfg::Config* io, char* err, size_t cap) {
  JsonDocument doc;
  if (!parseBody(doc, body)) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  // 호출한 쪽의 사본에 바로 씀 (D6: 함수 안 사본 하나 줄임). 실패하면 *io가 일부 바뀌어 있으므로 버려야 함
  cfg::Config& c = *io;
  for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
    const char* k = kv.key().c_str();
    JsonVariantConst v = kv.value();
    const cfg::FieldSpec* f = cfg::findField(k);
    bool ok = true;
    if (strcmp(k, "remote_mode") == 0 || strcmp(k, "remote_allowed") == 0) {  // 원격 제어 허용은 기기 메뉴에서만 (원격으로 스스로 허용하지 못하게)
      setErr(err, cap, "remote_mode: 기기 메뉴에서만 바꿈");
      return false;
    }
    if (f != nullptr && f->json == cfg::Json::Bool) {
      ok = v.is<bool>();
      if (ok) cfg::fieldRef<bool>(c, *f) = v.as<bool>();
    } else if (f != nullptr && f->json == cfg::Json::Int) {
      ok = readSteppedInt(v, *f->range, &cfg::fieldRef<int>(c, *f));
    } else if (f != nullptr && f->json == cfg::Json::Choice) {
      ok = v.is<int>() && f->choices->has(v.as<int>());
      if (ok) cfg::fieldRef<int>(c, *f) = v.as<int>();
    } else if (f != nullptr && f->json == cfg::Json::Hhmm) {
      ok = readHhmm(v, *f->range, &cfg::fieldRef<int>(c, *f));
    } else if (f != nullptr && f->json == cfg::Json::Float) {
      ok = readFloat(v, f->frange->min, f->frange->max, &cfg::fieldRef<float>(c, *f));
    } else if (strcmp(k, "main_layout") == 0) {
      ok = readMainLayout(v, &c.ui.main_layout);
    } else if (strcmp(k, "main_rows") == 0) {
      ok = readMainRows(v, c.ui.main_rows);
    } else if (strcmp(k, "temp_source_mode") == 0) {
      ok = readTempMode(v, &c.ui.temp_source_mode);
    } else if (strcmp(k, "thresholds") == 0) {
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
    } else {  // "subscribe"·"wifi_ssid"는 GET에만 (POST는 /api/subscribe·설정 모드로)
      setErr(err, cap, "모르는 키 %s", k);
      return false;
    }
    if (!ok) {
      setErr(err, cap, "%s: 범위 밖이거나 형식이 틀림", k);
      return false;
    }
  }
  if (c.v33_low_mv >= c.v33_high_mv) {  // 둘을 함께 보거나 하나만 바꿔도 (저장된 다른 쪽과)
    setErr(err, cap, "v33_low_mv < v33_high_mv 이어야 함");
    return false;
  }
  return true;
}

bool parseSubscribe(const char* body, char host[16], uint16_t* port, uint32_t* epoch, char* err, size_t cap) {
  JsonDocument doc;
  if (!parseBody(doc, body)) {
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
    if (!t.is<uint32_t>() || !util::epochValid(t.as<uint32_t>())) {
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

bool parseControl(const char* body, remote::Request* out, char* err, size_t cap) {
  JsonDocument doc;
  if (!parseBody(doc, body)) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  remote::Request r;
  for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
    const char* k = kv.key().c_str();
    JsonVariantConst v = kv.value();
    if (strcmp(k, "cmd") == 0) {
      if (!v.is<const char*>() || !remote::cmdFromName(v.as<const char*>(), &r.cmd)) {
        setErr(err, cap, "cmd: 모르는 명령");
        return false;
      }
    } else if (strcmp(k, "hold_s") == 0) {
      if (!v.is<int>() || v.as<int>() < 0) {
        setErr(err, cap, "hold_s: 0 이상의 정수");
        return false;
      }
      r.hold_s = static_cast<uint32_t>(v.as<int>());
    } else if (strcmp(k, "value") == 0) {
      if (!v.is<int>()) {
        setErr(err, cap, "value: 정수");
        return false;
      }
      r.value = v.as<int>();
    } else {
      setErr(err, cap, "모르는 키 %s", k);
      return false;
    }
  }
  if (r.cmd == remote::Cmd::None) {
    setErr(err, cap, "cmd 필요");
    return false;
  }
  *out = r;
  return true;
}

bool parseCalibrateCo2(const char* body, int* ppm, char* err, size_t cap) {
  JsonDocument doc;
  if (!parseBody(doc, body)) {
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
  const uint32_t wait = limiter_.retryAfterS(now_ms);
  doc["error"] = "토큰 오답이 많아 잠시 막음";
  doc["retry_after_s"] = wait;  // 본문에도 유지 (헤더를 못 읽는 클라이언트·Edge 드라이버용)
  Response r = json(429, finish(doc, buf_, sizeof buf_));
  if (r.status == 429) r.retry_after_s = wait > 0 ? wait : 1;
  return r;
}

const char* reasonPhrase(int status) {
  switch (status) {
    case 200: return "OK";
    case 202: return "Accepted";  // FRC 시작 (0.3.2부터 모든 응답을 직접 씀)
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 413: return "Content Too Large";
    case 429: return "Too Many Requests";
    case 500: return "Internal Server Error";
    case 503: return "Service Unavailable";
    default: return "";
  }
}

size_t buildResponseHead(const Response& r, size_t body_len, char* out, size_t cap) {
  char retry[40] = "";
  if (r.retry_after_s > 0) snprintf(retry, sizeof retry, "Retry-After: %lu\r\n", static_cast<unsigned long>(r.retry_after_s));
  const int n = snprintf(out, cap,
                         "HTTP/1.1 %d %s\r\nContent-Type: application/json\r\nContent-Length: %lu\r\n%s"
                         "Connection: close\r\n\r\n",
                         r.status, reasonPhrase(r.status), static_cast<unsigned long>(body_len), retry);
  return (n > 0 && static_cast<size_t>(n) < cap) ? static_cast<size_t>(n) : 0;
}

// 허브 연결 (REQ-SEC-11·12, DEC-SEC-06): 창이 열려 있을 때 한 번만 토큰을 주고 바로 닫음.
// 창이 닫혀 있을 때 온 요청은 토큰 오답과 같이 셈 (REQ-SEC-09)
Response Service::pair(const Request& q) {
  if (limiter_.locked(q.now_ms)) return lockedResponse(q.now_ms);
  const char* tok = b_->config().token;
  if (tok[0] == '\0' || !pair_.take(q.now_ms)) {
    limiter_.onFail(q.now_ms);
    return error(403, "허브 연결 대기 중이 아님 (측정기 메뉴 허브 연결 [허브 연결] 2초)");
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
  // 허브 연결 끔 (B11): 구독·허브 연결은 누구든, 그 밖은 구독 주소(허브)에서 온 요청만 거부 → 허브 앱에서 오프라인.
  // 토큰 검사 전 (허브가 계속 두드려도 토큰 오답 잠금에 안 걸리게). 구독 주소는 지우지 않음 (허브 구분용)
  {
    const cfg::Config& c = b_->config();
    if (net::hubRequestBlocked(cfg::hubActive(c), c.hub_host, q.remote_ip, q.path)) return error(503, "hub_disabled");
  }
  // 본문 크기 제한 (D6): kMaxBody보다 길면 JSON을 읽지 않고 413 (긴 본문은 kMaxBody+1 바이트까지만 셈)
  if (q.body != nullptr) {
    size_t n = 0;
    while (n <= kMaxBody && q.body[n] != '\0') ++n;
    if (n > kMaxBody) return error(413, "본문이 너무 김");
  }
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
      if (!q.viewer) b_->onStatusPolled(q.remote_ip);
      // 구독은 그대로, 허브에게만 '구독 없음'이라 답해 시각을 자주 받음 (시계 밀림 빨리 배우기)
      const bool registered = b_->config().hub_host[0] != '\0' && !(!q.viewer && b_->wantHubTime(q.remote_ip));
      return json(200, buildStatus(s, registered, buf_, sizeof buf_));
    }
    case Route::Info: {
      ui::Snapshot s;
      InfoExtra x;
      b_->snapshot(&s);
      b_->info(&x);
      return json(200, buildInfo(s, x, buf_, sizeof buf_));
    }
    case Route::SettingsGet: return json(200, buildSettings(b_->config(), buf_, sizeof buf_));
    case Route::I2cLog: {
      uint32_t since = 0;
      const bool has = q.since != nullptr;
      if (has && !parseSince(q.since, &since)) return error(400, "since는 0 이상의 정수");
      I2cLogPage p;  // 약 1KB (루프 태스크 스택)
      if (!b_->i2cLog(has, since, q.now_ms, &p)) return error(404, "not found");
      return json(200, buildI2cLog(p, buf_, sizeof buf_));
    }
    case Route::Voltage: {
      uint32_t since = 0;
      if (q.raw != nullptr) {
        if (!parseSince(q.raw, &since)) return error(400, "raw는 0 이상의 정수");
        VoltageRawPage p;  // 약 1.3KB (루프 태스크 스택)
        if (!b_->voltageRaw(since, q.now_ms, &p)) return error(404, "not found");
        return json(200, buildVoltageRaw(p, buf_, sizeof buf_));
      }
      const bool has = q.since != nullptr;
      if (has && !parseSince(q.since, &since)) return error(400, "since는 0 이상의 정수");
      VoltagePage p;  // 약 1KB (루프 태스크 스택)
      if (!b_->voltage(has, since, q.now_ms, &p)) return error(404, "not found");
      return json(200, buildVoltage(p, buf_, sizeof buf_));
    }
    case Route::EvLog: {
      uint32_t from = 0;
      const bool has = q.from != nullptr;
      if (has && !parseSince(q.from, &from)) return error(400, "from은 0 이상의 정수");
      EvLogPage p;  // 약 0.9KB (루프 태스크 스택)
      if (!b_->evLog(has, from, &p)) return error(404, "not found");
      return json(200, buildEvLog(p, buf_, sizeof buf_));
    }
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
    case Route::Control: {
      // 기기 메뉴 '원격 제어'가 금지면 403 (이 API만 막음. 구독·설정·페어링·OTA는 그대로)
      if (!cfg::remoteAllowed(b_->config())) return error(403, "remote_disabled");
      remote::Request rq;
      if (!parseControl(q.body, &rq, err, sizeof err)) return error(400, err);
      ControlReply rp;
      switch (b_->control(rq, q.now_ms, &rp)) {
        case ControlResult::Ok: break;
        case ControlResult::BadValue:
          return error(400, "hold_s (1~300, wifi_quiet 1~20) 또는 value (0~100) 범위 밖");
        case ControlResult::Busy: {
          JsonDocument doc;
          doc["error"] = "busy";
          doc["reason"] = rp.reason;
          return json(409, finish(doc, buf_, sizeof buf_));
        }
        case ControlResult::Unavailable: {
          JsonDocument doc;
          doc["error"] = "unavailable";
          doc["reason"] = rp.reason;
          return json(409, finish(doc, buf_, sizeof buf_));
        }
        case ControlResult::NotSupported: return error(404, "not found");
      }
      JsonDocument doc;
      doc["ok"] = true;
      doc["cmd"] = remote::cmdName(rq.cmd);
      JsonArray a = doc["active"].to<JsonArray>();
      for (int h = 0; h < remote::kHoldCount; ++h)
        if (rp.active & (1u << h)) a.add(remote::holdName(static_cast<remote::Hold>(h)));
      doc["left_s"] = rp.left_s;
      return json(200, finish(doc, buf_, sizeof buf_));
    }
    case Route::Subscribe: {
      cfg::Config c = b_->config();
      uint32_t epoch = 0;
      if (!parseSubscribe(q.body, c.hub_host, &c.hub_port, &epoch, err, sizeof err)) return error(400, err);
      // 같은 주소로 다시 구독이면 설정을 안 건드림 (NVS 쓰기 없음: 빨리 배우기 동안 약 60초마다 옴)
      const cfg::Config& old = b_->config();
      if (strcmp(old.hub_host, c.hub_host) != 0 || old.hub_port != c.hub_port) b_->applyConfig(c, true);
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
