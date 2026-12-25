#include "alert.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui_logic.h"  // formatFixed

namespace ui {

namespace {

bool test(Cond c, const float* t, float v) {
  switch (c) {
    case Cond::Over: return v > t[0];
    case Cond::Under: return v < t[0];
    case Cond::In: return v >= t[0] && v <= t[1];
    case Cond::Out: return v < t[0] || v > t[1];
  }
  return false;
}

// 기준을 2% 느슨하게 했을 때도 아직 걸리는지 (내려갈지 판정)
bool stillIn(Cond c, const float* t, float v) {
  const float m0 = fabsf(t[0]) * kHysteresis, m1 = fabsf(t[1]) * kHysteresis;
  switch (c) {
    case Cond::Over: return v > t[0] - m0;
    case Cond::Under: return v < t[0] + m0;
    case Cond::In: return v >= t[0] - m0 && v <= t[1] + m1;
    case Cond::Out: return v < t[0] + m0 || v > t[1] - m1;
  }
  return false;
}

}  // namespace

const Threshold& defaultThreshold(int item) {
  static const Threshold kDef[kItemCount] = {
      {Cond::Out, {18, 28}, {16, 32}},     // 온도: 교육부 / 제안
      {Cond::Out, {30, 70}, {20, 80}},     // 습도: 교육부·사용자 결정 / 교육부·제안
      {Cond::Over, {50, 0}, {75, 0}},      // PM1: 환경부 PM2.5 준용
      {Cond::Over, {1000, 0}, {2000, 0}},  // CO2: 환경부 / 독일 UBA
      {Cond::Over, {50, 0}, {75, 0}},      // PM2.5: 환경부 실내 유지기준 / 예보 매우나쁨
      {Cond::Over, {10, 0}, {25, 0}},      // CO: 환경부 실내 / 실내주차장
      {Cond::Over, {100, 0}, {150, 0}},    // PM10: 환경부 실내 유지기준 / 예보 매우나쁨
      {Cond::Over, {150, 0}, {250, 0}},    // VOC 지수: 제안
      {Cond::Over, {20, 0}, {150, 0}},     // NOx 지수: Sensirion / 제안
      {Cond::Over, {81, 0}, {171, 0}},     // HCHO ppb: 환경부 실내 / 신축 공동주택 권고
  };
  static const Threshold kNone = {Cond::Over, {3.0e38f, 0}, {3.0e38f, 0}};
  return (item >= 0 && item < kItemCount) ? kDef[item] : kNone;
}

const char* condLabel(Cond c) {
  switch (c) {
    case Cond::Over: return "초과";
    case Cond::Under: return "미만";
    case Cond::In: return "범위 내";
    case Cond::Out: return "범위 외";
  }
  return "?";
}

const char* condKey(Cond c) {
  switch (c) {
    case Cond::Over: return "over";
    case Cond::Under: return "under";
    case Cond::In: return "in";
    case Cond::Out: return "out";
  }
  return "?";
}

bool condFromKey(const char* key, Cond* out) {
  if (key == nullptr) return false;
  for (int i = 0; i < 4; ++i) {
    const Cond c = static_cast<Cond>(i);
    if (strcmp(key, condKey(c)) == 0) {
      *out = c;
      return true;
    }
  }
  return false;
}

const ThresholdSpec& thresholdSpec(int item) {
  static const ThresholdSpec kSpec[kItemCount] = {
      {1, -10, 45},   // 온도
      {1, 0, 100},    // 습도
      {1, 0, 300},    // PM1
      {50, 400, 5000},  // CO2
      {1, 0, 300},    // PM2.5
      {1, 0, 100},    // CO
      {1, 0, 500},    // PM10
      {5, 1, 500},    // VOC
      {5, 1, 500},    // NOx
      {5, 0, 500},    // HCHO
  };
  static const ThresholdSpec kNone = {1, 0, 0};
  return (item >= 0 && item < kItemCount) ? kSpec[item] : kNone;
}

const char* thresholdSource(int item, bool danger) {
  static const char* const kSrc[kItemCount][2] = {
      {"교육부 · 학교보건법 시행규칙", "공식 기준 없음 (제안)"},
      {"하한 교육부 · 상한 70 (사용자)", "상한 교육부 · 하한 20 제안"},  // 14px 220px 안 (DEC-UI-41)
      {"기준 없음 · 환경부 PM2.5 준용", "기준 없음 · 환경부 PM2.5 준용"},
      {"환경부 · 실내공기질 유지기준", "독일 연방환경청(UBA)"},
      {"환경부 · 실내공기질 유지기준", "환경부 · 대기질 예보 매우나쁨"},
      {"환경부 · 실내공기질 유지기준", "환경부 · 실내주차장 유지기준"},
      {"환경부 · 실내공기질 유지기준", "환경부 · 대기질 예보 매우나쁨"},
      {"공식 기준 없음 (제안)", "공식 기준 없음 (제안)"},
      {"Sensirion · NOx 지수 안내", "공식 기준 없음 (제안)"},
      {"환경부 · 실내공기질 유지기준", "환경부 · 신축 공동주택 권고기준"},
  };
  return (item >= 0 && item < kItemCount) ? kSrc[item][danger ? 1 : 0] : "";
}

int thresholdRowItem(int row) {
  static const int kOrder[kThresholdRows] = {kTemp, kRh, kPm1, kPm25, kPm10, kNox, kCo2, kCo, kVoc, kHcho};
  return (row >= 0 && row < kThresholdRows) ? kOrder[row] : -1;
}

const char* thresholdErrorText(ThresholdError e) {
  switch (e) {
    case ThresholdError::LowAboveHigh: return "아래 값이 위 값보다 큼";
    case ThresholdError::DangerLooser: return "위험이 경고보다 느슨함";
    case ThresholdError::OutOfRange: return "허용 범위 밖";
    default: return "";
  }
}

ThresholdError validateThreshold(int item, const Threshold& t) {
  const ThresholdSpec& sp = thresholdSpec(item);
  const int n = condValueCount(t.cond);
  for (int i = 0; i < n; ++i) {
    const float v[2] = {t.warn[i], t.danger[i]};
    for (int k = 0; k < 2; ++k)
      if (!(v[k] >= sp.min && v[k] <= sp.max)) return ThresholdError::OutOfRange;  // NaN도 여기서 걸림
  }
  const float* w = t.warn;
  const float* d = t.danger;
  if (n == 2 && (w[0] > w[1] || d[0] > d[1])) return ThresholdError::LowAboveHigh;
  bool ok = true;
  switch (t.cond) {
    case Cond::Over: ok = d[0] >= w[0]; break;
    case Cond::Under: ok = d[0] <= w[0]; break;
    case Cond::Out: ok = d[0] <= w[0] && d[1] >= w[1]; break;
    case Cond::In: ok = d[0] >= w[0] && d[1] <= w[1]; break;
  }
  return ok ? ThresholdError::None : ThresholdError::DangerLooser;
}

bool sameThreshold(const Threshold& a, const Threshold& b) {
  if (a.cond != b.cond) return false;
  for (int i = 0; i < condValueCount(a.cond); ++i)
    if (a.warn[i] != b.warn[i] || a.danger[i] != b.danger[i]) return false;
  return true;
}

Threshold changeCond(int item, const Threshold& t, Cond to) {
  Threshold r = t;
  if (t.cond == to) return r;
  const Threshold& d = defaultThreshold(item);
  const bool to_range = isRangeCond(to), from_range = isRangeCond(t.cond);
  if (to_range && !from_range) {
    if (isRangeCond(d.cond)) {
      r.warn[0] = d.warn[0]; r.warn[1] = d.warn[1];
      r.danger[0] = d.danger[0]; r.danger[1] = d.danger[1];
    } else {
      r.warn[1] = t.warn[0]; r.warn[0] = thresholdSpec(item).min;
      r.danger[1] = t.danger[0]; r.danger[0] = thresholdSpec(item).min;
    }
  } else if (!to_range && from_range) {
    r.warn[0] = t.warn[1]; r.warn[1] = 0;
    r.danger[0] = t.danger[1]; r.danger[1] = 0;
  }
  r.cond = to;
  return r;
}

Level rawLevel(const Threshold& t, float v) {
  if (isnan(v)) return kLevelNormal;
  if (test(t.cond, t.danger, v)) return kLevelDanger;
  if (test(t.cond, t.warn, v)) return kLevelWarn;
  return kLevelNormal;
}

Level LevelTracker::update(int item, float v, const Threshold& t) {
  if (item < 0 || item >= kItemCount) return kLevelNormal;
  if (isnan(v)) {
    state_[item] = kLevelNormal;
    return kLevelNormal;
  }
  const Level raw = rawLevel(t, v);
  uint8_t cur = state_[item];
  if (raw >= cur) {
    cur = raw;
  } else {
    if (cur == kLevelDanger && !stillIn(t.cond, t.danger, v))
      cur = (raw == kLevelWarn || stillIn(t.cond, t.warn, v)) ? kLevelWarn : kLevelNormal;
    if (cur == kLevelWarn && !stillIn(t.cond, t.warn, v)) cur = raw;
  }
  state_[item] = cur;
  return static_cast<Level>(cur);
}

void formatThresholdValues(char* buf, size_t n, const Threshold& t, bool danger, int dec) {
  const float* v = danger ? t.danger : t.warn;
  char a[12], b[12];
  formatFixed(a, sizeof a, v[0], dec);
  if (condValueCount(t.cond) == 1) {
    snprintf(buf, n, "%s", a);
  } else {
    formatFixed(b, sizeof b, v[1], dec);
    snprintf(buf, n, "%s~%s", a, b);
  }
}

bool sameThresholdValues(const Threshold& a, const Threshold& b, bool danger) {
  if (a.cond != b.cond) return false;
  const float* x = danger ? a.danger : a.warn;
  const float* y = danger ? b.danger : b.warn;
  for (int i = 0; i < condValueCount(a.cond); ++i)
    if (x[i] != y[i]) return false;
  return true;
}

int thresholdDecimals(float v) { return fmodf(fabsf(v), 1.0f) > 0.05f ? 1 : 0; }

const char* indexLevelWord(int item, float v, bool warming, bool learning, Level lv, bool short_form) {
  if ((item != kVoc && item != kNox) || isnan(v) || warming || learning) return nullptr;
  switch (lv) {
    case kLevelDanger: return short_form ? "매우 높음" : "매우 높음 · 환기";
    case kLevelWarn: return short_form ? "높음" : "평소보다 높음";
    default: return short_form ? "평소" : "평소 수준";
  }
}

}  // namespace ui
