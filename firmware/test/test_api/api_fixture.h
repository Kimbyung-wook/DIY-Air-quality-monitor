// test_api 공용 준비: 가짜 Backend·요청 만들기·설정 바꾸기·최악 크기 도우미 (test_main.cpp에서 옮김, 리팩토링 4단계)
#pragma once

#include <unity.h>
#include <ArduinoJson.h>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "api.h"
#include "readings_bridge.h"

using namespace api;

namespace {

const char* const kTok = "0123456789abcdef0123456789abcdef";

class FakeBackend : public Backend {
 public:
  FakeBackend() { strcpy(cfg_.token, kTok); }
  void snapshot(ui::Snapshot* s) override {
    s->pm1 = 3.2f; s->pm25 = 5.1f; s->pm4 = 6.0f; s->pm10 = 6.8f;
    s->voc_index = 102; s->nox_index = 1; s->hcho_ppb = 12.5f;
    s->co2_ppm = 612; s->co_ppm = NAN; s->temp_c = 23.414f; s->rh = 42.3f;
    s->temp_source = temp_source;
    s->wifi_connected = true; s->wifi_rssi = -58; s->uptime_s = 12345;
    s->sensors[ui::kSen68] = ui::SensorState::Ok;
    s->sensors[ui::kScd41] = ui::SensorState::Ok;
    s->sensors[ui::kSht45] = ui::SensorState::Ok;
    s->sensors[ui::kZe07] = ui::SensorState::Error;
    s->v5 = 4.97f; s->v5_min = 4.81f;
    s->fw_version = "1.0";
    strcpy(s->scd41_variant, "SCD41");
    s->free_heap = 61000; s->free_heap_min_24h = 48500; s->free_heap_max_24h = 70200;
  }
  void info(InfoExtra* x) override {
    x->reset_reason = "brownout";
    x->ota_slot = "app1";
    x->ota_pending = true;
    x->ota_previous = "0.4.1-b130";
    x->boot_count = 3;
    x->brownout_count = 1;
    x->frc_status = "done";
    x->frc_correction_ppm = -12;
    x->device_id = "1a2b";
    x->hostname = "aqmon-1a2b";
    x->fan_clean = fan;
    x->link[0].ok = 7;
    x->link[1].crc = 2;
    x->i2c_recoveries = 1;
    x->ze07_bad_frames = 9;
    x->free_heap_min_boot = 9000;
    x->heap_max_block = 11000;
    x->hist_iram_bytes = 69120;
    x->http_ok = 120;
    x->http_fail = 3;
    x->push_ok = 7;
    x->push_fail = 1;
  }
  FanCleanInfo fan;
  ui::TempSource temp_source = ui::TempSource::Sht45;
  const cfg::Config& config() override { return cfg_; }
  void applyConfig(const cfg::Config& c, bool flush) override {
    cfg_ = c;
    ++applied;
    last_flush = flush;
  }
  FrcStart runFrc(int ppm) override {
    frc_ppm = ppm;
    return frc;
  }
  void onStatusPolled(const char* ip) override { strcpy(polled_by, ip); }
  bool want_time = false;  // 시계 밀림 빨리 배우기
  bool wantHubTime(const char* ip) override { return want_time && strcmp(ip, cfg_.hub_host) == 0; }
  bool onHubTime(uint32_t e) override {
    hub_time = e;
    return true;
  }
  uint32_t hub_time = 0;
  bool i2cLog(bool has, uint32_t since, uint32_t now_ms, I2cLogPage* p) override {
    log_has = has;
    log_since = since;
    p->now_ms = now_ms;
    p->cap = 512;
    p->first = 10;
    p->end = 13;
    p->from = 10;
    p->n = 3;
    p->ev[0] = {1000, I2cLogKind::Scan, 7, 3};
    p->ev[1] = {1200, I2cLogKind::Err, 2, 1};
    p->ev[2] = {1500, I2cLogKind::Status, 0, (1ul << 21) | 0x10};
    return true;
  }
  bool log_has = false;
  uint32_t log_since = 0;
  // 원격 제어 (0.4.2): 규칙은 실제 remote::plan·Controller, 하드웨어 대신 busy 흉내
  ControlResult control(const remote::Request& r, uint32_t now_ms, ControlReply* out) override {
    ++control_calls;
    remote::Effect e;
    if (remote::plan(r, rc.activeMask(), &e) != remote::Check::Ok) return ControlResult::BadValue;
    if (control_busy) {
      out->reason = "sensor_action_running";
      return ControlResult::Busy;
    }
    rc.commit(e, now_ms);
    out->active = rc.activeMask();
    out->left_s = rc.leftS(now_ms);
    return ControlResult::Ok;
  }
  remote::Controller rc;
  bool control_busy = false;
  int control_calls = 0;
  bool voltage(bool has, uint32_t since, uint32_t now_ms, VoltagePage* p) override {
    volt_has = has;
    volt_since = since;
    p->boot_count = 71;
    p->now_ms = now_ms;
    p->cap = 160;
    p->first = 10;
    p->from = 10;
    p->end = 12;
    p->n = 2;
    p->pt[0] = {11000, {{4704, 4650, 4720}, {3301, 3298, 3305}}};
    p->pt[1] = {12001, {{4703, 4699, 4710}, {0, 0, 0}}};
    return true;
  }
  bool voltageRaw(uint32_t since, uint32_t now_ms, VoltageRawPage* p) override {
    volt_raw = since;
    p->boot_count = 71;
    p->now_ms = now_ms;
    p->from = since;
    p->end = since + 2;
    p->ms0 = 9000;
    p->n = 2;
    p->pt[0] = {100, {4704, 3301}};
    p->pt[1] = {131, {4650, 0}};
    return true;
  }
  uint32_t volt_raw = 0;
  bool volt_has = false;
  uint32_t volt_since = 0;
  bool evLog(bool has, uint32_t from, EvLogPage* p) override {
    ev_has = has;
    ev_from = from;
    p->state = "paused";
    p->session = 3;
    p->first = 5;
    p->end = 9;
    p->alive_epoch = 1800000000u;
    p->alive_uptime_s = 600;
    p->alive_boot = 42;
    p->n = 2;
    p->rec[0] = {5, 1000, 1800000001u, 3, 2000, 42, 2, 3, 7, "err"};
    p->rec[1] = {6, 3000, 0, 0, 3000, 42, 1, 3, 0, "log_start"};
    return true;
  }
  bool ev_has = false;
  uint32_t ev_from = 0;
  void onPaired(const char* ip) override {
    ++paired;
    strcpy(paired_by, ip);
  }
  int paired = 0;
  char paired_by[16] = "";

  cfg::Config cfg_;
  int applied = 0, frc_ppm = 0;
  bool last_flush = false;
  FrcStart frc = FrcStart::Accepted;
  char polled_by[16] = "";
};

inline Request req(const char* m, const char* p, const char* body = "", const char* tok = nullptr) {
  Request r;
  r.method = m;
  r.path = p;
  r.body = body;
  r.token = tok;
  r.remote_ip = "192.168.0.10";
  return r;
}

}  // namespace

namespace {

// 모든 설정을 기본값과 다르게 (API 범위 안, 소수는 GET 반올림 자릿수 안)
inline cfg::Config changedConfig() {
  cfg::Config c;
  c.ui.screen_flip = true;
  c.ui.always_on = true;
  c.ui.brightness_pct = 80;
  c.ui.screen_timeout_s = 120;
  c.ui.altitude_m = 150;
  c.ui.sleep_enabled = true;
  c.ui.sleep_start_min = 22 * 60 + 30;
  c.ui.sleep_end_min = 6 * 60 + 50;
  c.ui.sleep_brightness_pct = 15;
  c.ui.thr[ui::kTemp] = ui::Threshold{ui::Cond::Out, {19, 27}, {15, 33}};
  c.ui.thr[ui::kRh] = ui::Threshold{ui::Cond::In, {35, 65}, {40, 60}};
  c.ui.thr[ui::kCo2] = ui::Threshold{ui::Cond::Over, {900, 0}, {1500, 0}};
  c.ui.thr[ui::kVoc] = ui::Threshold{ui::Cond::Under, {100, 0}, {50, 0}};
  c.ui.thr[ui::kHcho] = ui::Threshold{ui::Cond::Over, {60.5f, 0}, {100, 0}};
  c.ui.main_layout = ui::kLayoutSelect;
  c.ui.main_rows[0] = ui::kPm1;
  c.ui.main_rows[1] = ui::kCo;
  c.ui.main_rows[2] = ui::kNox;
  c.ui.main_rows[3] = ui::kPm10;
  c.sen68_temp_offset_c = -1.5f;
  strcpy(c.hub_host, "192.168.0.10");
  c.hub_port = 39500;
  strcpy(c.token, kTok);
  strcpy(c.wifi_ssid, "home-2.4G");
  strcpy(c.wifi_pass, "password123");
  c.v5_offset_mv = -72;  // 0.4.2 보정 오프셋 (배율 v5_scale·v33_scale은 API에서 뺌)
  c.v33_offset_mv = 118;
  c.sht45_temp_offset_c = -0.75f;
  c.scd41_temp_offset_c = 1.25f;
  c.sht45_rh_offset = 2.5f;
  c.sen68_rh_offset = -3.0f;
  c.scd41_rh_offset = 19.5f;
  c.co2_offset_ppm = -40;
  c.pm_offset_ugm3 = 1.5f;
  c.hcho_offset_ppb = 12;
  c.co_offset_ppm = -0.5f;
  c.tz_offset_min = -300;
  c.ui.fan_clean_days = 14;
  return c;
}

}  // namespace

namespace {

inline void fill(char* dst, size_t cap, char ch) {  // cap-1 글자 + '\0'
  memset(dst, ch, cap - 1);
  dst[cap - 1] = '\0';
}

inline void reportMargin(const char* name, size_t n) {
  char msg[96];
  snprintf(msg, sizeof msg, "%s worst %u B / buffer %u B, margin %u B", name, static_cast<unsigned>(n),
           static_cast<unsigned>(Service::kBufSize), static_cast<unsigned>(Service::kBufSize - 1 - n));
  TEST_MESSAGE(msg);
}

}  // namespace
