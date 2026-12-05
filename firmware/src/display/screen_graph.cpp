// 그래프 화면 (UI_DESIGN.md §3.2, REQ-UI-17~20·40·45): 10분 / 1시간 / 24시간 / 30일, 평균선 + 최소~최대 띠, 좌우로 밀어 시간 이동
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
  static const char* const kPeriod[ui::kPeriodCount] = {"10분", "1시간", "24시간", "30일"};
  for (int i = 0; i < ui::kPeriodCount; ++i) {
    drawButton(c, L::periodButton(i), kPeriod[i], ctx.touch, selectedStyle(i == period));  // 버튼 16
  }

  // 세로축 단위는 축 위 왼쪽 (DEC-UI-31). 그래프 영역은 그 아래부터
  const int px0 = 36, px1 = 236, py0 = 62, py1 = 296;
  text(c, fontSmall(), kDim, lgfx::middle_left, 2, 54, info.unit);
  // 보이는 구간 (REQ-UI-45): 오른쪽 끝 = 가장 최근 점에서 off개 전, 폭 = 한 화면 점 수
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
    if (off > 0) {
      char lab[16];
      ui::graphTimeLabel(lab, sizeof lab, period, ui::graphTimeDivs(period), off);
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
  const int w = px1 - px0 - 2;
  auto xm = [&](int i) { return px1 - 1 - (i1 - i) * w / (view - 1); };

  for (float v = lo + step; v < hi - step / 2; v += step) hline(c, px0 + 1, px1 - 1, ym(v), kGrid, false);
  // 시간 눈금 (DEC-UI-31): 10분은 2분, 1시간은 15분, 24시간은 6시간, 30일은 10일 간격. 세로 격자 + 아래 눈금
  const int ndiv = ui::graphTimeDivs(period);
  auto xt = [&](int j) { return px1 - 1 - w * (ndiv - j) / ndiv; };  // j = 0 가장 옛날 ~ ndiv 지금
  for (int j = 1; j < ndiv; ++j) c.drawFastVLine(xt(j), py0 + 1, py1 - py0 - 2, kGrid);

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
  // 더 옛날 기록이 없으면 그래프 안 왼쪽 위에 표시 (REQ-UI-45)
  if (at_end) text(c, fontSmall(), kDim, middle_left, px0 + 4, py0 + 9, "기록 처음");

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

  // 아래 시간 눈금 글자 (12px): 맨 왼쪽은 단위 포함, 가운데는 숫자만, 맨 오른쪽 "지금"
  // (과거로 옮겼으면 오른쪽 끝은 "-30"처럼 숫자, 파랑으로 '지금이 아님'을 표시)
  for (int j = 0; j <= ndiv; ++j) {
    const int x = xt(j);
    c.drawFastVLine(x, py1, 3, kDim);
    char lab[16];
    ui::graphTimeLabel(lab, sizeof lab, period, j, off);
    text(c, fontSmall(), (j == ndiv && off > 0) ? kAccent : kDim, j == 0 ? middle_left : (j == ndiv ? middle_right : middle_center),
         j == 0 ? 2 : (j == ndiv ? px1 : x), 309, lab);  // 맨 왼쪽은 축 왼쪽 빈 곳부터 (12px "-24시간"이 다음 눈금과 안 겹치게)
  }
}

}  // namespace screen
