// 그래프 화면 (UI_DESIGN.md §3.2, REQ-UI-17~20·40·51): 10분 / 1시간 / 24시간, 평균선 + 최소~최대 띠,
// 가로로 끌면 손가락을 따라 시간 이동 (DEC-UI-43)
#include "screen_pages.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "graph_scale.h"
#include "ui_logic.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

namespace {

void hline(lgfx::LGFX_Sprite& c, int x0, int x1, int y, uint16_t col, bool dash) {
  if (!dash) {
    c.drawFastHLine(x0, y, x1 - x0 + 1, col);
    return;
  }
  for (int x = x0; x <= x1; x += 6) c.drawFastHLine(x, y, x + 3 <= x1 ? 3 : x1 - x + 1, col);
}

}  // namespace

constexpr const char* kShortText = "기록이 짧아 이동 없음";

void drawGraph(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const int k = ctx.menu->graphItem();
  const int period = ctx.menu->graphPeriod();
  const ui::ItemInfo& info = ui::itemInfo(k);
  const ui::Threshold& th = ctx.menu->settings().thr[k];
  const hist::Recorder& h = *ctx.history;
  const int nthr = ui::condValueCount(th.cond);

  char title[32];
  snprintf(title, sizeof title, "%s · %s", info.label, info.unit);
  drawHeader(c, title, "뒤로", ctx.touch);
  static const char* const kPeriod[ui::kPeriodCount] = {"10분", "1시간", "24시간"};
  for (int i = 0; i < ui::kPeriodCount; ++i) {
    drawButton(c, L::periodButton(i), kPeriod[i], ctx.touch, selectedStyle(i == period));  // 버튼 16
  }

  // 세로축 단위는 축 위 왼쪽 (DEC-UI-31). 그래프 영역은 그 아래부터
  const int px0 = L::kGraphX0, px1 = L::kGraphX1, py0 = L::kGraphY0, py1 = L::kGraphY1;
  text(c, fontSmall(), kDim, lgfx::middle_left, 2, 54, info.unit);
  // VOC·NOx 지금 단계 말 (길게, 사용자 2026-12-25): 축 단위와 같은 줄 오른쪽. 등급은 메인 숫자 색과 같은 값
  const float now_v = ui::itemValue(*ctx.snapshot, k);
  if (const char* w = ui::indexLevelWord(k, now_v, ui::itemWarmLeft(*ctx.snapshot, k) > 0,
                                         ui::itemLearning(*ctx.snapshot, k), ctx.levels->level(k), false)) {
    const ui::Level lv = ctx.levels->level(k);
    char buf[40];
    snprintf(buf, sizeof buf, "지금 %s", w);
    text(c, fontSmall(), lv == ui::kLevelDanger ? kDanger : lv == ui::kLevelWarn ? kWarn : kOk, lgfx::middle_right, px1, 54, buf);
  }
  // 보이는 구간 (REQ-UI-51): 오른쪽 끝 = 가장 최근 점에서 off개 전, 폭 = 한 화면 점 수
  const int n = static_cast<int>(h.size(period)), view = hist::periodInfo(period).points;
  const int off = ctx.menu->graphOffset();
  const int i1 = n - 1 - off, i0 = i1 - (view - 1) > 0 ? i1 - (view - 1) : 0;  // i1 < i0이면 빈 구간
  const bool at_end = off > 0 && off == ctx.menu->graphMaxOffset();
  float lo = 0, hi = 0;
  bool any = false;
  for (int i = i0; i <= i1; ++i) {
    const hist::Point p = h.at(period, k, i);
    if (!p.valid()) continue;
    const float a = isnan(p.min) ? p.avg : p.min, b = isnan(p.max) ? p.avg : p.max;
    if (!any || a < lo) lo = a;
    if (!any || b > hi) hi = b;
    any = true;
  }
  if (!any) {
    c.drawRect(px0, py0, px1 - px0, py1 - py0, kLine);
    text(c, fontSmall(), kDim, middle_center, (px0 + px1) / 2, (py0 + py1) / 2,
         off > 0 ? "이 구간은 기록 없음" : ui::graphWaitText(period));
    if (ctx.menu->graphDragBlocked()) text(c, fontLabel(), kAccent, middle_left, px0 + 4, py0 + 10, kShortText);
    if (off > 0) {
      char lab[16];
      ui::graphAgoLabel(lab, sizeof lab, period, off);
      text(c, fontSmall(), kAccent, middle_right, px1, 309, lab);
    }
    return;
  }
  // 세로축 (lib/ui/graph_scale): 데이터·경고선 포함, 최소 폭, 5% 여유, 1·2·2.5·5 눈금 (REQ-UI-20)
  const ui::GraphScale gs = ui::graphScale(lo, hi, th.warn, nthr, info.min_span, k == ui::kTemp);
  lo = gs.lo;
  hi = gs.hi;
  const float step = gs.step;
  const int tdec = gs.decimals;
  auto ym = [&](float v) { return py1 - static_cast<int>(lroundf((v - lo) / (hi - lo) * (py1 - py0))); };
  // 오른쪽 끝이 i1 (off = 0이면 가장 최근), 그래프 폭 = 한 화면 (점이 덜 모였으면 왼쪽이 빔)
  const int w = L::kGraphPlotW;
  auto xm = [&](int i) { return px1 - 1 - (i1 - i) * w / (view - 1); };

  for (float v = lo + step; v < hi - step / 2; v += step) hline(c, px0 + 1, px1 - 1, ym(v), kGrid, false);
  // 시간 눈금 (DEC-UI-31·43): 10분은 2분, 1시간은 15분, 24시간은 6시간 간격.
  // 지금에서 d점 전의 d가 간격의 배수인 곳 → 시각에 붙어 끄는 동안 데이터와 같이 움직임. 세로 격자 + 아래 눈금
  const int tick = ui::graphTickPoints(period);
  const int d_first = (off + tick - 1) / tick * tick;            // 보이는 가장 최근 눈금
  const int d_last = off + view - 1;                             // 왼쪽 끝
  auto xd = [&](int d) { return px1 - 1 - (d - off) * w / (view - 1); };
  for (int d = d_first; d <= d_last; d += tick)
    if (d > off) c.drawFastVLine(xd(d), py0 + 1, py1 - py0 - 2, kGrid);

  // 최소~최대 띠
  for (int i = i0; i <= i1; ++i) {
    const hist::Point p = h.at(period, k, i);
    if (!p.valid()) continue;
    const float pmin = isnan(p.min) ? p.avg : p.min, pmax = isnan(p.max) ? p.avg : p.max;
    const int xa = xm(i);
    const hist::Point q = i + 1 <= i1 ? h.at(period, k, i + 1) : hist::Point();
    if (q.valid()) {
      const float qmin = isnan(q.min) ? q.avg : q.min, qmax = isnan(q.max) ? q.avg : q.max;
      const int xb = xm(i + 1);
      c.fillTriangle(xa, ym(pmax), xb, ym(qmax), xb, ym(qmin), kBand);
      c.fillTriangle(xa, ym(pmax), xa, ym(pmin), xb, ym(qmin), kBand);
    } else {
      c.drawFastVLine(xa, ym(pmax), ym(pmin) - ym(pmax) + 1, kBand);
    }
  }
  c.drawRect(px0, py0, px1 - px0, py1 - py0, kLine);

  // 평균선 (빈 점에서 끊김)
  for (int i = i0 + 1; i <= i1; ++i) {
    const hist::Point a = h.at(period, k, i - 1), b = h.at(period, k, i);
    if (!a.valid() || !b.valid()) continue;
    c.drawLine(xm(i - 1), ym(a.avg), xm(i), ym(b.avg), kAvg);
  }
  if (i1 == i0 || (i1 > i0 && !h.at(period, k, i1 - 1).valid())) {
    const hist::Point last = h.at(period, k, i1);
    if (last.valid()) c.fillCircle(xm(i1), ym(last.avg), 1, kAvg);
  }
  // 더 옛날 기록이 없으면 그래프 안 왼쪽 위에 표시 (REQ-UI-51)
  if (at_end) text(c, fontSmall(), kDim, middle_left, px0 + 4, py0 + 9, "기록 처음");
  // 기록이 한 화면보다 짧아 끌어도 안 움직임: 끄는 동안 알림 (DEC-UI-44)
  if (ctx.menu->graphDragBlocked()) text(c, fontLabel(), kAccent, middle_left, px0 + 4, py0 + 10, kShortText);

  // 기준선: 축 왼쪽에 값만 (글자 '경고'·'위험' 없음, REQ-UI-19). 위험선이 범위 밖이면 "2000↑"
  struct Label { int y; char s[16]; uint16_t col; } labels[4];
  int nl = 0;
  auto put = [&](float v, uint16_t col, bool danger) {
    char num[12];
    ui::formatFixed(num, sizeof num, v, 0);
    if (v >= lo && v <= hi) {
      hline(c, px0 + 1, px1 - 1, ym(v), col, true);
      labels[nl].y = ym(v);
      snprintf(labels[nl].s, sizeof labels[nl].s, "%s", num);
    } else if (danger && v > hi) {
      labels[nl].y = py0 + 6;
      snprintf(labels[nl].s, sizeof labels[nl].s, "%s↑", num);
    } else if (danger && v < lo) {
      labels[nl].y = py1 - 6;
      snprintf(labels[nl].s, sizeof labels[nl].s, "%s↓", num);
    } else {
      return;
    }
    labels[nl++].col = col;
  };
  for (int i = 0; i < nthr; ++i) put(th.danger[i], kDanger, true);
  for (int i = 0; i < nthr; ++i) put(th.warn[i], kWarn, false);

  // 눈금 값 (회색). 기준 값 글자와 13px 안이면 뺌 (기준 값 우선)
  for (float v = lo; v <= hi + step / 2; v += step) {
    int y = ym(v);
    y = y < py0 + 5 ? py0 + 5 : (y > py1 - 5 ? py1 - 5 : y);
    bool near = false;
    for (int i = 0; i < nl; ++i) near |= abs(labels[i].y - y) < 13;  // 12px 글자 높이 + 1
    if (near) continue;
    char num[12];
    ui::formatFixed(num, sizeof num, v, tdec);
    text(c, fontSmall(), kDim, middle_right, px0 - 3, y, num);
    c.drawFastHLine(px0 - 2, ym(v), 2, kDim);
  }
  for (int i = 0; i < nl; ++i) text(c, fontSmall(), labels[i].col, middle_right, px0 - 3, labels[i].y, labels[i].s);

  // 아래 시간 글자 (12px): 맨 왼쪽 단위 ("분"), 눈금마다 숫자, 오른쪽 끝 "지금".
  // 과거를 보면 오른쪽 끝은 파랑 숫자 ("-5", 점 단위로 멈추면 "-1.2"). 서로 겹치는 눈금 글자는 뺌 (눈금선은 남김)
  char lab[16];
  ui::graphAgoLabel(lab, sizeof lab, period, off);
  text(c, fontSmall(), off > 0 ? kAccent : kDim, middle_right, px1, 309, lab);
  const int right_l = px1 - c.textWidth(lab);
  c.drawFastVLine(px1 - 1, py1, 3, kDim);
  const char* unit = ui::graphTimeUnit(period);
  text(c, fontSmall(), kDim, middle_left, 2, 309, unit);
  const int unit_r = 2 + c.textWidth(unit);
  for (int d = d_first; d <= d_last; d += tick) {
    if (d == off) continue;  // 오른쪽 끝 글자가 있음
    const int x = xd(d);
    c.drawFastVLine(x, py1, 3, kDim);
    if ((d / tick) % ui::graphTickLabelEvery(period) != 0) continue;  // 10분: 글자는 4분마다 (HH:MM 폭)
    ui::graphAgoLabel(lab, sizeof lab, period, d);
    const int tw = c.textWidth(lab);
    if (x - tw / 2 < unit_r + 4 || x + tw / 2 > right_l - 4) continue;
    text(c, fontSmall(), kDim, middle_center, x, 309, lab);
  }
}

}  // namespace screen
