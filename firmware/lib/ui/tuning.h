// 측정 설정 (개발자 메뉴 › 센서)과 화면 칩 (개발자 메뉴 › 기타), 사용자 2026-12-27 "설정 가능한 것들은 런타임 때에 설정 가능하도록".
// 저장은 cfg::Config 필드 (옮기기: lib/settings/config_tuning.h). 하드웨어 무관, native 시험: test/test_menu
#pragma once

#include <stdint.h>
#include <stdio.h>

namespace ui {

// SCD41 간격은 여기 없음: 센서 기능과 같은 Settings::scd41_fast를 씀
struct Tuning {
  bool scd41_recover = true;     // SCD41 빠른 복구
  int sht45_period_s = 2;
  int volt_sample_ms = 100;
  int i2c_patrol_s = 60;         // I2C 점검, 평소
  int i2c_patrol_fast_ms = 500;  // 문제가 있을 때
  int v5_low_mv = 4600;          // 전압 경고 기준
  int v33_low_mv = 3200;
  int v33_high_mv = 3400;
};

// 줄 순서. 분류 경계는 layout::kTuneGroupFirst (센서 / 전압 / I2C 점검)
enum class TuneRow : uint8_t { Scd41Interval, Scd41Recover, Sht45Period, Sen68Period, Ze07Period,
                               VoltSample, V5Low, V33Low, V33High, Patrol, PatrolFast, kCount };
constexpr int kTuneRows = static_cast<int>(TuneRow::kCount);

inline const char* tuneRowLabel(int i) {
  static const char* const k[kTuneRows] = {"SCD41 간격", "SCD41 빠른 복구", "SHT45 간격", "SEN68 간격", "ZE07-CO 간격",
                                           "전압 간격", "5V 하한", "3.3V 하한", "3.3V 상한", "평소", "문제 때"};
  return i >= 0 && i < kTuneRows ? k[i] : "?";
}
inline const char* tuneGroupLabel(int g) {
  static const char* const k[] = {"센서", "전압", "I2C 점검"};
  return g >= 0 && g < 3 ? k[g] : "?";
}
inline bool tuneFixed(TuneRow r) { return r == TuneRow::Sen68Period || r == TuneRow::Ze07Period; }  // 센서가 정하는 주기
inline bool tuneStepper(TuneRow r) { return r == TuneRow::V5Low || r == TuneRow::V33Low || r == TuneRow::V33High; }

// 전압 경고 기준: −/+ 한 칸 10mV, 길게 누르면 50mV. 3.3V 하한과 상한은 한 칸 넘게 떨어짐
constexpr int kVoltLimitStep = 10, kVoltLimitFast = 5;
struct MvRange { int min, max; };
constexpr MvRange kV5LowRange{4000, 5000}, kV33LowRange{3000, 3300}, kV33HighRange{3300, 3600};

// 줄 번호 → 필드 (SCD41 간격·켬/끔·고정 줄은 nullptr)
inline int Tuning::*tuneField(TuneRow r) {
  switch (r) {
    case TuneRow::Sht45Period: return &Tuning::sht45_period_s;
    case TuneRow::VoltSample: return &Tuning::volt_sample_ms;
    case TuneRow::V5Low: return &Tuning::v5_low_mv;
    case TuneRow::V33Low: return &Tuning::v33_low_mv;
    case TuneRow::V33High: return &Tuning::v33_high_mv;
    case TuneRow::Patrol: return &Tuning::i2c_patrol_s;
    case TuneRow::PatrolFast: return &Tuning::i2c_patrol_fast_ms;
    default: return nullptr;
  }
}

constexpr int kTuneChoicesMax = 5;
// 누를 때마다 다음 값. 개수를 돌려줌 (0 = 고르는 줄이 아님)
inline int tuneChoices(TuneRow r, const int** out) {
  static const int sht45[] = {1, 2, 5, 10, 30}, volt[] = {100, 200, 500, 1000}, patrol[] = {10, 30, 60, 300}, fast[] = {500, 1000, 5000};
  switch (r) {
    case TuneRow::Sht45Period: *out = sht45; return 5;
    case TuneRow::VoltSample: *out = volt; return 4;
    case TuneRow::Patrol: *out = patrol; return 4;
    case TuneRow::PatrolFast: *out = fast; return 3;
    default: *out = nullptr; return 0;
  }
}
// 목록에 없는 값(API로 넣은 값)이면 그보다 큰 첫 값, 끝이면 처음으로
inline int nextChoice(TuneRow r, int now) {
  const int* k = nullptr;
  const int n = tuneChoices(r, &k);
  for (int i = 0; i < n; ++i)
    if (k[i] > now) return k[i];
  return n > 0 ? k[0] : now;
}

// 전압 기준 옮기기. 바뀌었으면 true
inline bool stepVoltLimit(Tuning& t, TuneRow r, int dir, int mult) {
  MvRange lim = r == TuneRow::V5Low ? kV5LowRange : (r == TuneRow::V33Low ? kV33LowRange : kV33HighRange);
  if (r == TuneRow::V33Low && lim.max > t.v33_high_mv - kVoltLimitStep) lim.max = t.v33_high_mv - kVoltLimitStep;
  if (r == TuneRow::V33High && lim.min < t.v33_low_mv + kVoltLimitStep) lim.min = t.v33_low_mv + kVoltLimitStep;
  int& v = t.*tuneField(r);
  int nv = v + dir * kVoltLimitStep * mult;
  nv = nv < lim.min ? lim.min : (nv > lim.max ? lim.max : nv);
  if (nv == v) return false;
  v = nv;
  return true;
}

inline bool tuneChanged(const Tuning& t, bool scd41_fast, TuneRow r) {
  if (r == TuneRow::Scd41Interval) return scd41_fast;  // 기본 30초
  const Tuning d;
  if (r == TuneRow::Scd41Recover) return t.scd41_recover != d.scd41_recover;
  int Tuning::*f = tuneField(r);
  return f != nullptr && t.*f != d.*f;
}
inline int tuneChangedCount(const Tuning& t, bool scd41_fast) {
  int n = 0;
  for (int i = 0; i < kTuneRows; ++i) n += tuneChanged(t, scd41_fast, static_cast<TuneRow>(i)) ? 1 : 0;
  return n;
}

// 줄 오른쪽 글자: "30초", "0.5초", "켬", "4.60V", "1초 · 고정"
inline void formatTuneValue(char* buf, size_t n, const Tuning& t, bool scd41_fast, TuneRow r) {
  const auto ms = [&](int v) {
    if (v % 1000 == 0) snprintf(buf, n, "%d초", v / 1000);
    else if (v % 100 == 0) snprintf(buf, n, "%d.%d초", v / 1000, v % 1000 / 100);
    else snprintf(buf, n, "%d.%03d초", v / 1000, v % 1000);
  };
  switch (r) {
    case TuneRow::Scd41Interval: snprintf(buf, n, "%s", scd41_fast ? "5초" : "30초"); break;
    case TuneRow::Scd41Recover: snprintf(buf, n, "%s", t.scd41_recover ? "켬" : "끔"); break;
    case TuneRow::Sen68Period:
    case TuneRow::Ze07Period: snprintf(buf, n, "1초 · 고정"); break;
    case TuneRow::Sht45Period: ms(t.sht45_period_s * 1000); break;
    case TuneRow::Patrol: ms(t.i2c_patrol_s * 1000); break;
    case TuneRow::VoltSample: ms(t.volt_sample_ms); break;
    case TuneRow::PatrolFast: ms(t.i2c_patrol_fast_ms); break;
    case TuneRow::V5Low:
    case TuneRow::V33Low:
    case TuneRow::V33High: {
      const int mv = t.*tuneField(r);
      snprintf(buf, n, "%d.%02dV", mv / 1000, mv % 1000 / 10);
      break;
    }
    default: snprintf(buf, n, "?"); break;
  }
}

// --- 화면 칩 --------------------------------------------------------------------------------
// 고른 값은 [재부팅해서 적용]에서만 저장. 재부팅 뒤 확인을 안 누르면 이전 값으로 (main·storage 쪽)
struct PanelChoice {
  PanelChoice(uint8_t p = 0, uint8_t i = 0) : panel(p), invert(i) {}
  uint8_t panel;   // 0 자동, 1 ILI9341, 2 ST7789
  uint8_t invert;  // 0 자동, 1 끔, 2 켬
  bool operator==(const PanelChoice& o) const { return panel == o.panel && invert == o.invert; }
};
constexpr int kPanelChoices = 3;
inline const char* panelChoiceLabel(int i) {
  static const char* const k[kPanelChoices] = {"자동", "ILI9341", "ST7789"};
  return i >= 0 && i < kPanelChoices ? k[i] : "?";
}
inline const char* invertChoiceLabel(int i) {
  static const char* const k[kPanelChoices] = {"자동", "끔", "켬"};
  return i >= 0 && i < kPanelChoices ? k[i] : "?";
}

}  // namespace ui
