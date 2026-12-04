#include "graph_scale.h"

#include <math.h>
#include <stdio.h>

namespace ui {

namespace {
constexpr int kPeriods = 4;  // 10분 / 1시간 / 24시간 / 30일 (menu.h kPeriodCount, hist::Period)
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

int graphTimeDivs(int period) {
  static const int kXDiv[kPeriods] = {5, 4, 4, 3};
  return kXDiv[periodIndex(period)];
}

void graphTimeLabel(char* buf, size_t n, int period, int j) {
  static const int kXSpan[kPeriods] = {10, 60, 24, 30};
  static const char* const kXUnit[kPeriods] = {"분", "분", "시간", "일"};
  const int p = periodIndex(period);
  const int ndiv = graphTimeDivs(p);
  if (j >= ndiv) snprintf(buf, n, "지금");
  else if (j <= 0) snprintf(buf, n, "-%d%s", kXSpan[p], kXUnit[p]);
  else snprintf(buf, n, "-%d", kXSpan[p] * (ndiv - j) / ndiv);
}

const char* graphWaitText(int period) {
  static const char* const kWait[kPeriods] = {"모으는 중 (10초에 한 점)", "모으는 중 (1분에 한 점)",
                                              "모으는 중 (10분에 한 점)", "모으는 중 (4시간에 한 점)"};
  return kWait[periodIndex(period)];
}

}  // namespace ui
