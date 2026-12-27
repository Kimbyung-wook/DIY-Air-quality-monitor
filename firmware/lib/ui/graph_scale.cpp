#include "graph_scale.h"

#include <math.h>
#include <stdio.h>

namespace ui {

namespace {
constexpr int kPeriods = 4;  // 10분 / 1시간 / 24시간 (menu.h kPeriodCount, hist::Period) + 1분 (kSpan1m, 전압만)
int periodIndex(int p) { return (p >= 0 && p < kPeriods) ? p : 0; }
}  // namespace

GraphScale graphScale(float data_lo, float data_hi, const float* marks, int n_marks, float min_span,
                      bool allow_negative) {
  float lo = data_lo, hi = data_hi;
  // 범위: 데이터와 경고선은 항상 포함, 최소 폭 보장, 5% 여유
  for (int i = 0; i < n_marks; ++i) {
    lo = fminf(lo, marks[i]);
    hi = fmaxf(hi, marks[i]);
  }
  if (hi - lo < min_span) {
    const float mid = (hi + lo) / 2;
    lo = mid - min_span / 2;
    hi = mid + min_span / 2;
  }
  const float pad = (hi - lo) * 0.05f;
  lo -= pad;
  hi += pad;
  if (!allow_negative && lo < 0) lo = 0;

  // 눈금: 1·2·2.5·5 × 10^n 간격으로 4~6칸, 축 끝을 눈금에 맞춤 (REQ-UI-20)
  const float raw = (hi - lo) / 5;
  const float mag = powf(10.0f, floorf(log10f(raw)));
  const float fs[] = {1, 2, 2.5f, 5, 10};
  float step = 10 * mag;
  for (float f : fs) {
    if (f * mag >= raw) {
      step = f * mag;
      break;
    }
  }
  GraphScale g;
  g.lo = floorf(lo / step + 1e-6f) * step;
  g.hi = ceilf(hi / step - 1e-6f) * step;
  g.step = step;
  g.decimals = (step < 1 || fmodf(step, 1.0f) != 0) ? 1 : 0;
  return g;
}

GraphScale voltScale(float lo, float hi) {
  constexpr float kMinSpan = 0.1f, kSteps[] = {0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1.0f};
  if (hi - lo < kMinSpan) {
    const float mid = (hi + lo) / 2;
    lo = mid - kMinSpan / 2;
    hi = mid + kMinSpan / 2;
  }
  const float pad = (hi - lo) * 0.05f;
  lo = lo - pad > 0 ? lo - pad : 0;
  hi += pad;
  float step = kSteps[5];
  for (float s : kSteps)
    if (hi - lo <= 6 * s) {
      step = s;
      break;
    }
  return {floorf(lo / step + 1e-3f) * step, ceilf(hi / step - 1e-3f) * step, step, 2};
}

int graphTickPoints(int period) {
  static const int kTick[kPeriods] = {12, 15, 36, 10};  // 2분 · 15분 · 6시간 (DEC-UI-31) · 10초
  return kTick[periodIndex(period)];
}

int graphTickLabelEvery(int period) { return periodIndex(period) == 0 ? 2 : 1; }

const char* graphTimeUnit(int period) {
  static const char* const kXUnit[kPeriods] = {"", "", "시간", "초"};  // 10분·1시간은 HH:MM이라 단위 글자 없음
  return kXUnit[periodIndex(period)];
}

void graphAgoLabel(char* buf, size_t n, int period, int d_points) {
  static const long kPointS[kPeriods] = {10, 60, 600, 1};  // 한 점 길이 (hist::periodInfo와 같음)
  static const long kUnitS[kPeriods] = {60, 60, 3600, 1};  // 글자 단위 길이
  const int p = periodIndex(period);
  if (d_points <= 0) {
    snprintf(buf, n, "지금");
    return;
  }
  const long tenths = (d_points * kPointS[p] * 10 + kUnitS[p] / 2) / kUnitS[p];  // 단위의 0.1 배수 (반올림)
  // 분 단위(10분·1시간 그래프)는 모두 "-HH:MM" 두 자리 (사용자 2026-12-06): -345 → -05:45, -45 → -00:45.
  // 분은 반올림 (10초 점에서 멈춘 "-1.2분"은 "-00:01")
  if (kUnitS[p] == 60) {
    const long m = (tenths + 5) / 10;
    snprintf(buf, n, "-%02ld:%02ld", m / 60, m % 60);
    return;
  }
  if (tenths % 10 == 0) snprintf(buf, n, "-%ld", tenths / 10);
  else snprintf(buf, n, "-%ld.%ld", tenths / 10, tenths % 10);
}

const char* graphWaitText(int period) {
  static const char* const kWait[kPeriods] = {"모으는 중 (10초에 한 점)", "모으는 중 (1분에 한 점)",
                                              "모으는 중 (10분에 한 점)", "모으는 중 (1초에 한 점)"};
  return kWait[periodIndex(period)];
}

}  // namespace ui
