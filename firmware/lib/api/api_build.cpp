// 응답 만들기 (api.cpp에서 나눔, 리팩토링 3단계): GET /api/status·info·settings, 푸시·오류 본문 (ArduinoJson).
// 쪽으로 나눠 읽는 i2c_log·voltage·log는 api_pages.cpp
// 키 이름·순서는 DES-NET-03 (test/test_api/golden과 글자 단위로 같아야 함)
#include "api.h"
#include "api_internal.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "net_logic.h"

namespace api {

namespace detail {

size_t finish(const JsonDocument& doc, char* out, size_t cap) {
  if (doc.overflowed() || cap == 0) return 0;
  const size_t n = serializeJson(doc, out, cap);
  if (n >= cap) {
    out[0] = '\0';
    return 0;
  }
  return n;
}

}  // namespace detail

using detail::finish;

namespace {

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

// /api/info: 기기·센서 이름·전원 전압·리셋 횟수
void infoDevice(JsonObject o, const ui::Snapshot& s, const InfoExtra& x) {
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
}

// /api/info: OTA 칸·시계 밀림·시각
void infoOtaClock(JsonObject o, const ui::Snapshot& s, const InfoExtra& x) {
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
}

// /api/info: 허브·FRC·팬 세정
void infoState(JsonObject o, const ui::Snapshot& s, const InfoExtra& x) {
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
}

// /api/info: 센서 통신 통계
void infoLink(JsonObject o, const InfoExtra& x) {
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
}

// /api/info: 화면 칩·메모리·송신 통계
void infoMemory(JsonObject o, const ui::Snapshot& s, const InfoExtra& x) {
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
}

// /api/info: SEN68 VOC 원시값·알고리즘 상태
void infoVocDebug(JsonObject o, const ui::Snapshot& s, const InfoExtra& x) {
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
}

// /api/info: 주기 I2C 점검
void infoI2cScan(JsonObject o, const InfoExtra& x) {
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
}

// /api/info: 원격 제어
void infoRemote(JsonObject o, const InfoExtra& x) {
  JsonObject ro = o["remote"].to<JsonObject>();  // 원격 제어 (0.4.2)
  ro["allowed"] = x.remote_allowed;
  JsonArray ra = ro["active"].to<JsonArray>();
  for (int h = 0; h < remote::kHoldCount; ++h)
    if (x.remote_active & (1u << h)) ra.add(remote::holdName(static_cast<remote::Hold>(h)));
  ro["left_s"] = x.remote_left_s;
}

// 표(cfg::kFields)에 없는 형식의 GET 키: 경고 기준·허브 주소·메인 구성·SSID
void writeSpecial(JsonObject o, const char* key, const cfg::Config& c) {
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

}  // namespace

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
  // 키 순서 = 아래 묶음 순서 (DES-NET-03)
  infoDevice(o, s, x);
  infoOtaClock(o, s, x);
  infoState(o, s, x);
  infoLink(o, x);
  infoMemory(o, s, x);
  infoVocDebug(o, s, x);
  infoI2cScan(o, x);
  infoRemote(o, x);
  return finish(doc, out, cap);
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

}  // namespace api
