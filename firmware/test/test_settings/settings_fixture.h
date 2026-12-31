// test_settings 공용 준비: 예시 설정·모두 바꾼 설정·오프셋 기본값 (test_main.cpp에서 옮김, 리팩토링 4단계)
#pragma once

#include <unity.h>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include "config.h"
#include "tft_choice.h"
#include "aq_util.h"  // crc32

using namespace cfg;

namespace {

inline Config sample() {
  Config c;
  c.ui.always_on = true;
  c.ui.brightness_pct = 80;
  c.ui.screen_timeout_s = 120;
  c.ui.altitude_m = 150;
  c.ui.thr[ui::kCo2] = ui::Threshold{ui::Cond::Over, {900, 0}, {1500, 0}};
  c.sen68_temp_offset_c = -1.5f;
  strcpy(c.hub_host, "192.168.0.10");
  c.hub_port = 39500;
  strcpy(c.token, "0123456789abcdef0123456789abcdef");
  strcpy(c.wifi_ssid, "home-2.4G");
  strcpy(c.wifi_pass, "password123");
  c.v5_scale = 1.02f;
  c.ui.sleep_enabled = true;
  c.ui.sleep_start_min = 22 * 60 + 30;
  c.ui.sleep_end_min = 6 * 60 + 50;
  c.ui.sleep_brightness_pct = 15;
  c.tz_offset_min = -300;  // 음수도 저장 (UTC-5)
  c.ui.fan_clean_days = 14;
  c.ui.menu_timeout_s = 120;
  c.ui.main_layout = ui::kLayoutSelect;
  c.ui.main_rows[0] = ui::kPm1;
  c.ui.main_rows[3] = ui::kPm1;  // 같은 항목 두 줄도 허용
  return c;
}

// 모든 필드를 기본값과 다르게 (골든 바이트용, 모두 범위 안이라 sanitize가 고치지 않음)
inline Config allChanged() {
  Config c;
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
  c.ui.thr[ui::kPm1] = ui::Threshold{ui::Cond::Over, {40, 0}, {70, 0}};
  c.ui.thr[ui::kCo2] = ui::Threshold{ui::Cond::Over, {900, 0}, {1500, 0}};
  c.ui.thr[ui::kPm25] = ui::Threshold{ui::Cond::Over, {35, 0}, {76, 0}};
  c.ui.thr[ui::kCo] = ui::Threshold{ui::Cond::Over, {9, 0}, {30, 0}};
  c.ui.thr[ui::kPm10] = ui::Threshold{ui::Cond::Over, {80, 0}, {151, 0}};
  c.ui.thr[ui::kVoc] = ui::Threshold{ui::Cond::Under, {100, 0}, {50, 0}};
  c.ui.thr[ui::kNox] = ui::Threshold{ui::Cond::Over, {25, 0}, {155, 0}};
  c.ui.thr[ui::kHcho] = ui::Threshold{ui::Cond::Over, {60.5f, 0}, {100, 0}};
  c.ui.main_layout = ui::kLayoutSelect;
  c.ui.main_rows[0] = ui::kPm1;
  c.ui.main_rows[1] = ui::kCo;
  c.ui.main_rows[2] = ui::kNox;
  c.ui.main_rows[3] = ui::kPm10;
  c.sen68_temp_offset_c = -1.5f;
  strcpy(c.hub_host, "192.168.0.10");
  c.hub_port = 39500;
  strcpy(c.token, "0123456789abcdef0123456789abcdef");
  strcpy(c.wifi_ssid, "home-2.4G");
  strcpy(c.wifi_pass, "password123");
  c.v5_scale = 1.02f;
  c.v33_scale = 0.97f;
  c.tz_offset_min = -300;
  c.ui.fan_clean_days = 14;
  c.ui.temp_source_mode = ui::kTempSen68;
  c.ui.menu_timeout_s = 120;
  c.ui.wifi_enabled = false;  // B11 (0.4.0)
  c.ui.hub_enabled = false;
  c.ui.scd41_fast = true;
  c.ui.scd41_asc = false;
  c.ui.i2c_khz = 25;  // 0.4.1 (사용자 2026-12-26)
  c.ui.ignore_mask = ui::kIgnoreScd41 | ui::kIgnoreZe07;  // 0.4.1 (사용자 2026-12-27)
  c.v5_offset_mv = -71;  // 0.4.2 보정 오프셋 (사용자 2026-12-27)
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
  c.volt_sample_ms = 500;  // 0.4.2 측정 설정 (사용자 2026-12-27)
  c.v5_low_mv = 4500;
  c.v33_low_mv = 3150;
  c.v33_high_mv = 3450;
  c.sht45_period_s = 30;
  c.i2c_patrol_s = 300;
  c.i2c_patrol_fast_ms = 5000;
  c.scd41_recover = false;
  c.tft_panel = kTftSt7789;
  c.tft_invert = kTftInvertOn;
  c.tft_try = 2;
  c.tft_prev_panel = kTftIli9341;
  c.tft_prev_invert = kTftInvertOff;
  c.remote_mode = kRemoteAllow;
  c.ui.st_mode = ui::kStModeDirect;  // 사용자 2026-12-28
  c.ui.st_direct_enabled = false;
  c.ui.screen_flip = true;  // 사용자 2026-12-29
  return c;
}

// 옛 저장값에 없는 0.4.2 보정 오프셋을 기본 0으로
inline void zeroOffsets(Config* c) {
  const Config d;
  c->volt_sample_ms = d.volt_sample_ms;  // 측정 설정도 0.4.2 (옛 저장값엔 없음 → 기본)
  c->v5_low_mv = d.v5_low_mv;
  c->v33_low_mv = d.v33_low_mv;
  c->v33_high_mv = d.v33_high_mv;
  c->sht45_period_s = d.sht45_period_s;
  c->i2c_patrol_s = d.i2c_patrol_s;
  c->i2c_patrol_fast_ms = d.i2c_patrol_fast_ms;
  c->scd41_recover = d.scd41_recover;
  c->tft_panel = d.tft_panel;
  c->tft_invert = d.tft_invert;
  c->tft_try = d.tft_try;
  c->tft_prev_panel = d.tft_prev_panel;
  c->tft_prev_invert = d.tft_prev_invert;
  c->ui.screen_flip = d.ui.screen_flip;  // 화면 돌리기도 뒤에 생김 (없으면 끔)
  c->remote_mode = d.remote_mode;  // 원격 제어 허용도 0.4.2 (없으면 안 정함)
  c->ui.st_mode = d.ui.st_mode;    // SmartThings 연결 방식 (2026-12-28, 없으면 자동)
  c->ui.st_direct_enabled = d.ui.st_direct_enabled;  // 직결 켬 (2026-12-28, 없으면 켬)
  c->v5_offset_mv = d.v5_offset_mv;
  c->v33_offset_mv = d.v33_offset_mv;
  c->sht45_temp_offset_c = d.sht45_temp_offset_c;
  c->scd41_temp_offset_c = d.scd41_temp_offset_c;
  c->sht45_rh_offset = d.sht45_rh_offset;
  c->sen68_rh_offset = d.sen68_rh_offset;
  c->scd41_rh_offset = d.scd41_rh_offset;
  c->co2_offset_ppm = d.co2_offset_ppm;
  c->pm_offset_ugm3 = d.pm_offset_ugm3;
  c->hcho_offset_ppb = d.hcho_offset_ppb;
  c->co_offset_ppm = d.co_offset_ppm;
}

}  // namespace

// 저장 형식 골든 바이트 (정의와 설명은 settings_golden_bytes.cpp·settings_golden_bytes_old.cpp)
extern const uint8_t kGoldenDefaultV1[278];
extern const uint8_t kGoldenDefaultV2[281];
extern const uint8_t kGoldenDefaultV3[285];
extern const uint8_t kGoldenDefaultV5[297];
extern const uint8_t kGoldenChangedV1[342];
extern const uint8_t kGoldenChangedV2[345];
extern const uint8_t kGoldenChangedV3[349];
extern const uint8_t kGoldenChangedV5[361];
extern const uint8_t kGoldenDefaultV8[416];
extern const uint8_t kGoldenDefaultV9[419];
extern const uint8_t kGoldenDefaultV10[422];
extern const uint8_t kGoldenChangedV8[480];
extern const uint8_t kGoldenChangedV9[483];
extern const uint8_t kGoldenChangedV10[486];
extern const uint8_t kGoldenDefault[425];
extern const uint8_t kGoldenChanged[489];
extern const uint8_t kGoldenDefaultV7[303];
extern const uint8_t kGoldenChangedV7[367];
extern const uint8_t kGoldenDefaultV6[300];
extern const uint8_t kGoldenChangedV6[364];
extern const uint8_t kGoldenChangedV4[355];
