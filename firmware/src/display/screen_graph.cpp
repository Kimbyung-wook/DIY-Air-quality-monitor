// 그래프 화면 (UI_DESIGN.md §3.2, REQ-UI-17~20·40·51): 10분 / 1시간 / 24시간, 평균선 + 최소~최대 띠,
// 가로로 끌면 손가락을 따라 시간 이동 (DEC-UI-43)
// 전압 그래프 (사용자 2026-12-27)도 같은 칸·모양 (Plot): 1분 / 10분 / 1시간, 경고 기준선 (측정 설정 값)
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

constexpr const char* kShortText = "기록이 짧아 이동 없음";
constexpr int px0 = L::kGraphX0, px1 = L::kGraphX1, py0 = L::kGraphY0, py1 = L::kGraphY1;

// 그래프 한 장: 어디서 점을 읽고 어느 구간을 보이는지 (그래프·전압 그래프가 같이 씀)
struct Plot {
  hist::Point (*at)(const void* src, int key, int period, int i);  // i = 0이 가장 오래된 점
  const void* src;
  int key, period;  // 항목 또는 전압 채널, 기록의 기간 번호
  int span;         // 시간 눈금·글자 (lib/ui/graph_scale의 period)
  int view, off, i0, i1;  // 한 화면 점 수, 지금에서 몇 점 전, 보이는 점 [i0, i1] (i1 < i0이면 빈 구간)
  bool at_end, blocked;

  hist::Point get(int i) const { return at(src, key, period, i); }
  // 보이는 구간 (REQ-UI-51): 오른쪽 끝 = 가장 최근 점에서 off개 전, 폭 = 한 화면 점 수
  void window(const ui::Menu& m, int n, int view_points) {
    view = view_points;
    off = m.graphOffset();
    i1 = n - 1 - off;
    i0 = i1 - (view - 1) > 0 ? i1 - (view - 1) : 0;
    at_end = off > 0 && off == m.graphMaxOffset();
    blocked = m.graphDragBlocked();
  }
  // 보이는 점의 최소·최대. 점이 없으면 false
  bool range(float* lo, float* hi) const {
    bool any = false;
    for (int i = i0; i <= i1; ++i) {
      const hist::Point p = get(i);
      if (!p.valid()) continue;
      const float a = isnan(p.min) ? p.avg : p.min, b = isnan(p.max) ? p.avg : p.max;
      if (!any || a < *lo) *lo = a;
      if (!any || b > *hi) *hi = b;
      any = true;
    }
    return any;
  }
};

void drawPeriods(lgfx::LGFX_Sprite& c, const PageContext& ctx, const char* const* names, int sel) {
  for (int i = 0; i < 3; ++i) drawButton(c, L::periodButton(i), names[i], ctx.touch, selectedStyle(i == sel));  // 버튼 16
}

// 가로 기준선. edge: 범위 밖이면 축 끝에 "2000↑"·"4.60↓"
struct Mark {
  float v;
  uint16_t col;
  bool edge;
};

void drawEmpty(lgfx::LGFX_Sprite& c, const Plot& g) {
  c.drawRect(px0, py0, px1 - px0, py1 - py0, kLine);
  text(c, fontSmall(), kDim, middle_center, (px0 + px1) / 2, (py0 + py1) / 2,
       g.off > 0 ? "이 구간은 기록 없음" : ui::graphWaitText(g.span));
  if (g.blocked) text(c, fontLabel(), kAccent, middle_left, px0 + 4, py0 + 10, kShortText);
  if (g.off > 0) {
    char lab[16];
    ui::graphAgoLabel(lab, sizeof lab, g.span, g.off);
    text(c, fontSmall(), kAccent, middle_right, px1, 309, lab);
  }
}

// 격자·띠·평균선·기준선(marks, 4개까지)·축 글자
void drawPlot(lgfx::LGFX_Sprite& c, const Plot& g, const ui::GraphScale& gs, const Mark* marks, int n_marks, int mark_dec) {
  const float lo = gs.lo, hi = gs.hi, step = gs.step;
  const int view = g.view, off = g.off, i0 = g.i0, i1 = g.i1;
  auto ym = [&](float v) { return py1 - static_cast<int>(lroundf((v - lo) / (hi - lo) * (py1 - py0))); };
  // 오른쪽 끝이 i1 (off = 0이면 가장 최근), 그래프 폭 = 한 화면 (점이 덜 모였으면 왼쪽이 빔)
  const int w = L::kGraphPlotW;
  auto xm = [&](int i) { return px1 - 1 - (i1 - i) * w / (view - 1); };

  for (float v = lo + step; v < hi - step / 2; v += step) hline(c, px0 + 1, px1 - 1, ym(v), kGrid, false);
  // 시간 눈금 (DEC-UI-31·43): 10분은 2분, 1시간은 15분, 24시간은 6시간 간격.
  // 지금에서 d점 전의 d가 간격의 배수인 곳 → 시각에 붙어 끄는 동안 데이터와 같이 움직임. 세로 격자 + 아래 눈금
  const int tick = ui::graphTickPoints(g.span);
  const int d_first = (off + tick - 1) / tick * tick;            // 보이는 가장 최근 눈금
  const int d_last = off + view - 1;                             // 왼쪽 끝
  auto xd = [&](int d) { return px1 - 1 - (d - off) * w / (view - 1); };
  for (int d = d_first; d <= d_last; d += tick)
    if (d > off) c.drawFastVLine(xd(d), py0 + 1, py1 - py0 - 2, kGrid);

  // 최소~최대 띠
  for (int i = i0; i <= i1; ++i) {
    const hist::Point p = g.get(i);
    if (!p.valid()) continue;
    const float pmin = isnan(p.min) ? p.avg : p.min, pmax = isnan(p.max) ? p.avg : p.max;
    const int xa = xm(i);
    const hist::Point q = i + 1 <= i1 ? g.get(i + 1) : hist::Point();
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
    const hist::Point a = g.get(i - 1), b = g.get(i);
    if (!a.valid() || !b.valid()) continue;
    c.drawLine(xm(i - 1), ym(a.avg), xm(i), ym(b.avg), kAvg);
  }
  if (i1 == i0 || (i1 > i0 && !g.get(i1 - 1).valid())) {
    const hist::Point last = g.get(i1);
    if (last.valid()) c.fillCircle(xm(i1), ym(last.avg), 1, kAvg);
  }
  // 더 옛날 기록이 없으면 그래프 안 왼쪽 위에 표시 (REQ-UI-51)
  if (g.at_end) text(c, fontSmall(), kDim, middle_left, px0 + 4, py0 + 9, "기록 처음");
  // 기록이 한 화면보다 짧아 끌어도 안 움직임: 끄는 동안 알림 (DEC-UI-44)
  if (g.blocked) text(c, fontLabel(), kAccent, middle_left, px0 + 4, py0 + 10, kShortText);

  // 기준선: 축 왼쪽에 값만
  struct Label { int y; char s[16]; uint16_t col; } labels[4];
  int nl = 0;
  for (int m = 0; m < n_marks; ++m) {
    const float v = marks[m].v;
    const uint16_t col = marks[m].col;
    char num[12];
    ui::formatFixed(num, sizeof num, v, mark_dec);
    if (v >= lo && v <= hi) {
      hline(c, px0 + 1, px1 - 1, ym(v), col, true);
      labels[nl].y = ym(v);
      snprintf(labels[nl].s, sizeof labels[nl].s, "%s", num);
    } else if (marks[m].edge && v > hi) {
      labels[nl].y = py0 + 6;
      snprintf(labels[nl].s, sizeof labels[nl].s, "%s↑", num);
    } else if (marks[m].edge && v < lo) {
      labels[nl].y = py1 - 6;
      snprintf(labels[nl].s, sizeof labels[nl].s, "%s↓", num);
    } else {
      continue;
    }
    labels[nl++].col = col;
  }

  // 눈금 값 (회색). 기준 값 글자와 13px 안이면 뺌 (기준 값 우선)
  for (float v = lo; v <= hi + step / 2; v += step) {
    int y = ym(v);
    y = y < py0 + 5 ? py0 + 5 : (y > py1 - 5 ? py1 - 5 : y);
    bool near = false;
    for (int i = 0; i < nl; ++i) near |= abs(labels[i].y - y) < 13;  // 12px 글자 높이 + 1
    if (near) continue;
    char num[12];
    ui::formatFixed(num, sizeof num, v, gs.decimals);
    text(c, fontSmall(), kDim, middle_right, px0 - 3, y, num);
    c.drawFastHLine(px0 - 2, ym(v), 2, kDim);
  }
  for (int i = 0; i < nl; ++i) text(c, fontSmall(), labels[i].col, middle_right, px0 - 3, labels[i].y, labels[i].s);

  // 아래 시간 글자 (12px): 맨 왼쪽 단위 ("분"), 눈금마다 숫자, 오른쪽 끝 "지금".
  // 과거를 보면 오른쪽 끝은 파랑 숫자 ("-5", 점 단위로 멈추면 "-1.2"). 서로 겹치는 눈금 글자는 뺌 (눈금선은 남김)
  char lab[16];
  ui::graphAgoLabel(lab, sizeof lab, g.span, off);
  text(c, fontSmall(), off > 0 ? kAccent : kDim, middle_right, px1, 309, lab);
  const int right_l = px1 - c.textWidth(lab);
  c.drawFastVLine(px1 - 1, py1, 3, kDim);
  const char* unit = ui::graphTimeUnit(g.span);
  text(c, fontSmall(), kDim, middle_left, 2, 309, unit);
  const int unit_r = 2 + c.textWidth(unit);
  for (int d = d_first; d <= d_last; d += tick) {
    if (d == off) continue;  // 오른쪽 끝 글자가 있음
    const int x = xd(d);
    c.drawFastVLine(x, py1, 3, kDim);
    if ((d / tick) % ui::graphTickLabelEvery(g.span) != 0) continue;  // 10분: 글자는 4분마다 (HH:MM 폭)
    ui::graphAgoLabel(lab, sizeof lab, g.span, d);
    const int tw = c.textWidth(lab);
    if (x - tw / 2 < unit_r + 4 || x + tw / 2 > right_l - 4) continue;
    text(c, fontSmall(), kDim, middle_center, x, 309, lab);
  }
}

}  // namespace

void drawGraph(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const int k = ctx.menu->graphItem();
  const int period = ctx.menu->graphPeriod();
  const ui::ItemInfo& info = ui::itemInfo(k);
  const ui::Threshold& th = ctx.menu->settings().thr[k];
  const int nthr = ui::condValueCount(th.cond);

  char title[32];
  snprintf(title, sizeof title, "%s · %s", info.label, info.unit);
  drawHeader(c, title, "뒤로", ctx.touch);
  static const char* const kPeriod[ui::kPeriodCount] = {"10분", "1시간", "24시간"};
  drawPeriods(c, ctx, kPeriod, period);

  // 세로축 단위는 축 위 왼쪽 (DEC-UI-31). 그래프 영역은 그 아래부터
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
  Plot g{[](const void* src, int key, int per, int i) { return static_cast<const hist::Recorder*>(src)->at(per, key, i); },
         ctx.history, k, period, period, 0, 0, 0, 0, false, false};
  g.window(*ctx.menu, static_cast<int>(ctx.history->size(period)), hist::periodInfo(period).points);
  float lo = 0, hi = 0;
  if (!g.range(&lo, &hi)) {
    drawEmpty(c, g);
    return;
  }
  // 세로축 (lib/ui/graph_scale): 데이터·경고선 포함, 최소 폭, 5% 여유, 1·2·2.5·5 눈금 (REQ-UI-20)
  const ui::GraphScale gs = ui::graphScale(lo, hi, th.warn, nthr, info.min_span, k == ui::kTemp);
  // 기준선: 축 왼쪽에 값만 (글자 '경고'·'위험' 없음, REQ-UI-19). 위험선이 범위 밖이면 "2000↑"
  Mark marks[4];
  int nm = 0;
  for (int i = 0; i < nthr; ++i) marks[nm++] = {th.danger[i], kDanger, true};
  for (int i = 0; i < nthr; ++i) marks[nm++] = {th.warn[i], kWarn, false};
  drawPlot(c, g, gs, marks, nm, 0);
}

// 전압 그래프 (센서 값 확인 › 전압 줄). 기록에서 바로 읽음: '센서 값 무시'여도 값·선이 보이고 경고 색만 없음.
// 지금 = 마지막 1초 평균, 최저·최고 = 보이는 구간의 0.1초 표본. 값이 없으면 "--"
void drawVoltageGraph(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  static const char* const kPeriod[ui::kVoltPeriodCount] = {"1분", "10분", "1시간"};
  const int ch = ctx.menu->voltChannel(), period = ctx.menu->voltPeriod();
  const bool ignored = ctx.menu->settings().ignore_mask & (ch == 0 ? ui::kIgnoreV5 : ui::kIgnoreV33);
  char title[32];
  snprintf(title, sizeof title, "%s · %s", ch == 0 ? "전체 5V" : "센서 3.3V", ignored ? "무시" : "V");
  drawHeader(c, title, "뒤로", ctx.touch);
  drawPeriods(c, ctx, kPeriod, period);
  text(c, fontSmall(), kDim, middle_left, 2, 54, "V");

  Plot g{[](const void* src, int key, int per, int i) {
           const power::VoltPoint p = static_cast<const power::VoltageHistory*>(src)->at(per, key, i);
           return p.valid() ? hist::Point{p.avg / 1000.0f, p.min / 1000.0f, p.max / 1000.0f} : hist::Point();
         },
         ctx.voltage, ch, period, ui::voltSpan(period), 0, 0, 0, 0, false, false};
  const int n = ctx.voltage != nullptr ? ctx.voltage->size(period) : 0;
  g.window(*ctx.menu, n, ui::kVoltView);
  float lo = NAN, hi = NAN;
  const bool any = n > 0 && g.range(&lo, &hi);

  // 숫자 세 개 (12px): 단위와 같은 줄 오른쪽부터 최고·최저·지금
  const int ns = ctx.voltage != nullptr ? ctx.voltage->size(0) : 0;
  const power::VoltPoint last = ns > 0 ? ctx.voltage->at(0, ch, ns - 1) : power::VoltPoint();
  const float now_v = last.valid() ? last.avg / 1000.0f : NAN;
  const bool warn = !ignored && (ch == 0 ? power::v5Low(now_v) : power::v33OutOfRange(now_v));
  const struct { const char* name; float v; uint16_t col; } nums[3] = {
      {"최고 ", hi, kText}, {"최저 ", lo, kText}, {"지금 ", now_v, warn ? kWarn : kText}};
  int x = px1;
  for (const auto& m : nums) {
    char num[12];
    ui::formatFixed(num, sizeof num, m.v, 3);
    text(c, fontSmall(), isnan(m.v) ? kFaint : m.col, middle_right, x, 54, num);
    x -= c.textWidth(num);
    text(c, fontSmall(), kDim, middle_right, x, 54, m.name);
    x -= c.textWidth(m.name) + 8;
  }
  if (!any) {
    drawEmpty(c, g);
    if (n > 0 && g.off == 0) {  // 점은 모이는데 값이 없음 = 분압기 없음·범위 밖
      c.fillRect(px0 + 1, (py0 + py1) / 2 - 10, px1 - px0 - 2, 20, kBg);
      text(c, fontLabel(), kFaint, middle_center, (px0 + px1) / 2, (py0 + py1) / 2, "--");
    }
    return;
  }
  // 기준선 = 측정 설정의 전압 경고 (사용자 2026-12-27): 5V 하한 / 3.3V 하한·상한. 범위 밖이면 축 끝에 "3.20↓"
  const Mark marks[2] = {{ch == 0 ? power::v5LowV() : power::v33LowV(), kWarn, true}, {power::v33HighV(), kWarn, true}};
  drawPlot(c, g, ui::voltScale(lo, hi), marks, ch == 0 ? 1 : 2, 2);
}

}  // namespace screen
