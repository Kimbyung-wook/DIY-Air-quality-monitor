// 메인 외 화면: 그래프, 메뉴와 하위 화면 (UI_DESIGN.md §3.2~3.6). 좌표는 touch_layout.h = 시뮬레이터와 같음
#include "screens.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"  // sensors::kI2cHz
#include "font_text.h"
#include "net_logic.h"
#include "pins.h"
#include "power_monitor.h"
#include "ui_logic.h"

namespace screen {

namespace {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

void hline(lgfx::LGFX_Sprite& c, int x0, int x1, int y, uint16_t col, bool dash) {
  if (!dash) {
    c.drawFastHLine(x0, y, x1 - x0 + 1, col);
    return;
  }
  for (int x = x0; x <= x1; x += 6) c.drawFastHLine(x, y, x + 3 <= x1 ? 3 : x1 - x + 1, col);
}

// --- 그래프 (§3.2): 10분 / 1시간 / 24시간 / 30일, 평균선 + 최소~최대 띠 ---------------------------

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
    ButtonStyle st;
    st.font = fontSmall();
    if (i == period) st.fill = st.stroke = kAccent;
    drawButton(c, L::periodButton(i), kPeriod[i], ctx.touch, st);
  }

  // 세로축 단위는 축 위 왼쪽 (DEC-UI-31). 그래프 영역은 그 아래부터
  const int px0 = 36, px1 = 236, py0 = 62, py1 = 296;
  text(c, fontTiny(), kDim, lgfx::middle_left, 2, 54, info.unit);
  const size_t n = h.size(period), cap = hist::Recorder::capacity(period);
  float lo = 0, hi = 0;
  bool any = false;
  for (size_t i = 0; i < n; ++i) {
    const hist::Point p = h.at(period, k, i);
    if (!p.valid()) continue;
    const float a = isnan(p.min) ? p.avg : p.min, b = isnan(p.max) ? p.avg : p.max;
    if (!any || a < lo) lo = a;
    if (!any || b > hi) hi = b;
    any = true;
  }
  if (!any) {
    c.drawRect(px0, py0, px1 - px0, py1 - py0, kLine);
    static const char* const kWait[ui::kPeriodCount] = {"모으는 중 (10초에 한 점)", "모으는 중 (1분에 한 점)",
                                                        "모으는 중 (10분에 한 점)",
                                                        "모으는 중 (4시간에 한 점)"};
    text(c, fontSmall(), kDim, middle_center, (px0 + px1) / 2, (py0 + py1) / 2, kWait[period]);
    return;
  }
  // 범위: 데이터와 경고선은 항상 포함, 최소 폭 보장, 5% 여유
  for (int i = 0; i < nthr; ++i) {
    lo = fminf(lo, th.warn[i]);
    hi = fmaxf(hi, th.warn[i]);
  }
  if (hi - lo < info.min_span) {
    const float mid = (hi + lo) / 2;
    lo = mid - info.min_span / 2;
    hi = mid + info.min_span / 2;
  }
  const float pad = (hi - lo) * 0.05f;
  lo -= pad;
  hi += pad;
  if (k != ui::kTemp && lo < 0) lo = 0;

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
  lo = floorf(lo / step + 1e-6f) * step;
  hi = ceilf(hi / step - 1e-6f) * step;
  const int tdec = (step < 1 || fmodf(step, 1.0f) != 0) ? 1 : 0;
  auto ym = [&](float v) { return py1 - static_cast<int>(lroundf((v - lo) / (hi - lo) * (py1 - py0))); };
  // 오른쪽 끝이 가장 최근, 그래프 폭 = 기간 전체 (점이 덜 모였으면 왼쪽이 빔)
  const int w = px1 - px0 - 2;
  auto xm = [&](size_t i) { return px1 - 1 - static_cast<int>((n - 1 - i) * w / (cap - 1)); };

  for (float v = lo + step; v < hi - step / 2; v += step) hline(c, px0 + 1, px1 - 1, ym(v), kGrid, false);
  // 시간 눈금 (DEC-UI-31): 10분은 2분, 1시간은 15분, 24시간은 6시간, 30일은 10일 간격. 세로 격자 + 아래 눈금
  static const int kXDiv[ui::kPeriodCount] = {5, 4, 4, 3};
  const int ndiv = kXDiv[period];
  auto xt = [&](int j) { return px1 - 1 - w * (ndiv - j) / ndiv; };  // j = 0 가장 옛날 ~ ndiv 지금
  for (int j = 1; j < ndiv; ++j) c.drawFastVLine(xt(j), py0 + 1, py1 - py0 - 2, kGrid);

  // 최소~최대 띠
  for (size_t i = 0; i < n; ++i) {
    const hist::Point p = h.at(period, k, i);
    if (!p.valid()) continue;
    const float pmin = isnan(p.min) ? p.avg : p.min, pmax = isnan(p.max) ? p.avg : p.max;
    const int xa = xm(i);
    const hist::Point q = i + 1 < n ? h.at(period, k, i + 1) : hist::Point();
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
  for (size_t i = 1; i < n; ++i) {
    const hist::Point a = h.at(period, k, i - 1), b = h.at(period, k, i);
    if (!a.valid() || !b.valid()) continue;
    c.drawLine(xm(i - 1), ym(a.avg), xm(i), ym(b.avg), kAvg);
  }
  if (n == 1 || (n > 1 && !h.at(period, k, n - 2).valid())) {
    const hist::Point last = h.at(period, k, n - 1);
    if (last.valid()) c.fillCircle(xm(n - 1), ym(last.avg), 1, kAvg);
  }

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

  // 눈금 값 (회색). 기준 값 글자와 10px 안이면 뺌 (기준 값 우선)
  for (float v = lo; v <= hi + step / 2; v += step) {
    int y = ym(v);
    y = y < py0 + 5 ? py0 + 5 : (y > py1 - 5 ? py1 - 5 : y);
    bool near = false;
    for (int i = 0; i < nl; ++i) near |= abs(labels[i].y - y) < 10;
    if (near) continue;
    char num[12];
    ui::formatFixed(num, sizeof num, v, tdec);
    text(c, fontTiny(), kDim, middle_right, px0 - 3, y, num);
    c.drawFastHLine(px0 - 2, ym(v), 2, kDim);
  }
  for (int i = 0; i < nl; ++i) text(c, fontTiny(), labels[i].col, middle_right, px0 - 3, labels[i].y, labels[i].s);

  // 아래 시간 눈금 글자: 맨 왼쪽은 단위 포함, 가운데는 숫자만, 맨 오른쪽 "지금"
  static const int kXSpan[ui::kPeriodCount] = {10, 60, 24, 30};
  static const char* const kXUnit[ui::kPeriodCount] = {"분", "분", "시간", "일"};
  for (int j = 0; j <= ndiv; ++j) {
    const int x = xt(j);
    c.drawFastVLine(x, py1, 3, kDim);
    char lab[16];
    if (j == ndiv) snprintf(lab, sizeof lab, "지금");
    else if (j == 0) snprintf(lab, sizeof lab, "-%d%s", kXSpan[period], kXUnit[period]);
    else snprintf(lab, sizeof lab, "-%d", kXSpan[period] * (ndiv - j) / ndiv);
    text(c, fontTiny(), kDim, j == 0 ? middle_left : (j == ndiv ? middle_right : middle_center),
         j == 0 ? px0 : (j == ndiv ? px1 : x), 309, lab);
  }
}

// --- 메뉴 (§3.3) ------------------------------------------------------------------

void drawMenu(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  drawHeader(c, "메뉴", "메인", ctx.touch);
  for (int i = 0; i < static_cast<int>(ui::MenuItem::kCount); ++i) {
    const auto item = static_cast<ui::MenuItem>(i);
    const ui::Rect r = L::menuRow(i);
    const bool en = ui::menuItemEnabled(item);
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, en && ctx.touch.on(r) ? kTilePress : kTile);
    text(c, fontLabel(), en ? kText : kFaint, middle_left, 12, r.y + 14, ui::menuLabel(item));

    char right[24] = ">";
    uint16_t rc = kDim;
    if (!en) {
      snprintf(right, sizeof right, "준비 중");
      rc = kFaint;
    } else if (item == ui::MenuItem::Wifi) {
      snprintf(right, sizeof right, "%s >", s.wifi_connected ? "연결됨" : "끊김");
      rc = s.wifi_connected ? kOk : kDanger;
    } else if (item == ui::MenuItem::Altitude) {
      snprintf(right, sizeof right, "%d m >", ctx.menu->settings().altitude_m);
    }
    text(c, fontSmall(), rc, middle_right, kWidth - 12, r.y + 14, right);
  }
}

// --- 센서 값 확인 (§3.5, 스크롤): 항목 / raw / 값 ------------------------------------------

constexpr int kSecH = 20, kRowH = 19;

struct SensorRow {
  const char* name;
  long raw;      // 센서가 보낸 정수, -1 = 없음
  float v;
  int dec;
  const char* unit;
};

struct Section {
  const char* head;
  ui::SensorState st;
  bool has_state;
  SensorRow rows[7];
  int n;
};

int buildSections(const ui::Snapshot& s, Section* out) {
  const bool r0 = s.raw_valid[ui::kSen68], r1 = s.raw_valid[ui::kScd41], r2 = s.raw_valid[ui::kSht45],
             r3 = s.raw_valid[ui::kZe07];
  auto rw = [](bool ok, uint16_t v) { return ok ? static_cast<long>(v) : -1L; };
  out[0] = {"SEN68 · I2C 0x6B", s.sensors[ui::kSen68], true,
            {{"PM1", rw(r0, s.raw_sen68[0]), s.pm1, 1, kUnitPm}, {"PM2.5", rw(r0, s.raw_sen68[1]), s.pm25, 1, kUnitPm},
             {"PM4", rw(r0, s.raw_sen68[2]), s.pm4, 1, kUnitPm}, {"PM10", rw(r0, s.raw_sen68[3]), s.pm10, 1, kUnitPm},
             {"VOC", rw(r0, s.raw_sen68[6]), s.voc_index, 0, ""}, {"NOx", rw(r0, s.raw_sen68[7]), s.nox_index, 0, ""},
             {"HCHO", rw(r0, s.raw_sen68[8]), s.hcho_ppb, 1, "ppb"}},
            7};
  out[1] = {"SCD41 · I2C 0x62", s.sensors[ui::kScd41], true, {{"CO2", rw(r1, s.raw_scd41[0]), s.co2_ppm, 0, "ppm"}}, 1};
  out[2] = {"SHT45 · I2C 0x44", s.sensors[ui::kSht45], true,
            {{"온도", rw(r2, s.raw_sht45[0]), s.temp_c, 2, "°C"}, {"습도", rw(r2, s.raw_sht45[1]), s.rh, 1, "%RH"}}, 2};
  out[3] = {"ZE07-CO · UART1 9600", s.sensors[ui::kZe07], true, {{"CO", rw(r3, s.raw_ze07), s.co_ppm, 1, "ppm"}}, 1};
  auto mv = [](float v) { return isnan(v) ? -1L : static_cast<long>(lroundf(v)); };
  // 핀 번호는 보드 핀 표(DES-HW-03)에서. 보드마다 다름 (NodeMCU-32S 34·35)
  static char v5_name[16], v33_name[18];
  if (v5_name[0] == '\0') {
    snprintf(v5_name, sizeof v5_name, "5V (GPIO %d)", PIN_ADC_5V);
    snprintf(v33_name, sizeof v33_name, "3.3V (GPIO %d)", PIN_ADC_3V3_SENSOR);
  }
  out[4] = {"전압 · ADC1 (raw = 핀 mV)", ui::SensorState::Missing, false,
            {{v5_name, mv(s.v5_pin_mv), s.v5, 2, "V"}, {v33_name, mv(s.v3v3_pin_mv), s.v3v3_sensor, 2, "V"}},
            2};
  return 5;
}

uint16_t stateColor(ui::SensorState st) {
  switch (st) {
    case ui::SensorState::Ok: return kOk;
    case ui::SensorState::Warmup: return kWarn;
    case ui::SensorState::Error: return kDanger;
    default: return kDim;
  }
}

void sectionHead(lgfx::LGFX_Sprite& c, const Section& sec, int y) {
  c.fillRect(0, y, kWidth, kSecH, kTile);
  text(c, fontSmallBold(), kText, middle_left, 6, y + kSecH / 2, sec.head);
  if (sec.has_state)
    text(c, fontSmall(), stateColor(sec.st), middle_right, kWidth - 6, y + kSecH / 2, ui::sensorStateLabel(sec.st));
}

void drawSensors(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  Section secs[5];
  const int ns = buildSections(*ctx.snapshot, secs);
  const int top = L::kListTop, view = kHeight - top, scroll = ctx.menu->scroll();
  drawHeader(c, "센서 값", "메뉴", ctx.touch);
  c.fillRect(0, 21, kWidth, 16, 0x0841);
  text(c, fontTiny(), kDim, middle_left, 8, 29, "항목");
  text(c, fontTiny(), kDim, middle_right, 150, 29, "raw");
  text(c, fontTiny(), kDim, middle_right, 234, 29, "값");
  c.setClipRect(0, top, kWidth, view);
  int starts[5];
  int y = 0;
  for (int i = 0; i < ns; ++i) {
    starts[i] = y;
    y += kSecH + secs[i].n * kRowH;
  }
  for (int i = 0; i < ns; ++i) {
    const Section& sec = secs[i];
    int yy = top + starts[i] - scroll;
    sectionHead(c, sec, yy);
    yy += kSecH;
    for (int r = 0; r < sec.n; ++r, yy += kRowH) {
      if (yy < top - kRowH || yy > kHeight) continue;
      const SensorRow& row = sec.rows[r];
      char num[16], buf[32], raw[12];
      ui::formatFixed(num, sizeof num, row.v, row.dec);
      snprintf(buf, sizeof buf, row.unit[0] ? "%s %s" : "%s%s", num, row.unit);
      if (row.raw < 0) snprintf(raw, sizeof raw, "--");
      else snprintf(raw, sizeof raw, "%ld", row.raw);
      text(c, fontSmall(), kText, middle_left, 8, yy + kRowH / 2, row.name);
      text(c, fontSmall(), kDim, middle_right, 150, yy + kRowH / 2, raw);
      text(c, fontSmall(), isnan(row.v) ? kFaint : kText, middle_right, 234, yy + kRowH / 2, buf);
      c.drawFastHLine(4, yy + kRowH - 1, kWidth - 8, kGrid);
    }
  }
  // 지금 보이는 센서의 머리줄은 위에 붙임
  int cur = 0;
  for (int i = 0; i < ns; ++i)
    if (starts[i] <= scroll) cur = i;
  if (scroll > starts[cur]) sectionHead(c, secs[cur], top);
  c.clearClipRect();
  const int total = sensorsContentHeight();
  if (total > view) {
    const int bh = view * view / total < 20 ? 20 : view * view / total;
    const int max = total - view;
    c.fillRect(kWidth - 3, top + (view - bh) * scroll / max, 3, bh, kFaint);
  }
}

// --- I2C ID 스캔 (§3.3, REQ-UI-25) ------------------------------------------------------------

void drawI2c(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "I2C ID 스캔", "메뉴", ctx.touch);
  char pins[48];
  snprintf(pins, sizeof pins, "SDA GPIO %d · SCL GPIO %d · %lukHz", PIN_I2C_SDA, PIN_I2C_SCL,
           static_cast<unsigned long>(sensors::kI2cHz / 1000));
  text(c, fontTiny(), kDim, middle_left, 8, 34, pins);
  const I2cView* v = ctx.i2c;
  if (v == nullptr || !v->driver) {
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 150, "센서 드라이버가 연결되지 않음");
  } else if (!v->done) {
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 150, "스캔 중…");
  } else {
    char buf[48];
    snprintf(buf, sizeof buf, "버스 복구 %lu회", static_cast<unsigned long>(v->recoveries));
    text(c, fontTiny(), v->recoveries ? kWarn : kOk, middle_left, 8, 52, buf);
    int ok = 0;
    for (int i = 0; i < 3; ++i) {
      const I2cView::Dev& d = v->dev[i];
      const int y = 64 + i * 50;
      c.fillRoundRect(4, y, kWidth - 8, 46, 4, kTile);
      snprintf(buf, sizeof buf, "0x%02X", d.addr);
      text(c, fontMidBold(), d.found ? kText : kFaint, middle_left, 12, y + 14, buf);
      text(c, fontSmallBold(), kText, middle_left, 64, y + 14, d.name);
      text(c, fontSmall(), d.found ? kOk : kDanger, middle_right, kWidth - 12, y + 14, d.found ? "응답" : "응답 없음");
      char id[sizeof d.id];  // 센서가 보낸 이름·시리얼 포함 → 글꼴 밖 바이트는 '?'
      ui::fontSafeText(id, sizeof id, d.id);
      text(c, fontTiny(), kDim, middle_left, 64, y + 33, d.found ? id : "배선·전원 확인");
      ok += d.found ? 1 : 0;
    }
    snprintf(buf, sizeof buf, "장치 %d개 / 예상 3개", ok);
    text(c, fontSmall(), ok == 3 ? kOk : kWarn, middle_left, 8, 222, buf);
    if (v->n_extra > 0) {
      char ex[48] = "예상 밖:";
      for (int i = 0; i < v->n_extra && i < 6; ++i) {
        char a[8];
        snprintf(a, sizeof a, " 0x%02X", v->extra[i]);
        strncat(ex, a, sizeof ex - strlen(ex) - 1);
      }
      text(c, fontTiny(), kWarn, middle_left, 8, 242, ex);
    }
  }
  drawButton(c, L::kRescan, "다시 스캔", ctx.touch);
}

// --- 경고 기준 (§3.4, REQ-UI-10·12·11·08) -------------------------------------------------

void thrText(char* buf, size_t n, const ui::Threshold& t, bool danger, int dec) {
  const float* v = danger ? t.danger : t.warn;
  char a[12], b[12];
  ui::formatFixed(a, sizeof a, v[0], dec);
  if (ui::condValueCount(t.cond) == 1) {
    snprintf(buf, n, "%s", a);
  } else {
    ui::formatFixed(b, sizeof b, v[1], dec);
    snprintf(buf, n, "%s~%s", a, b);
  }
}

bool sameValues(const ui::Threshold& a, const ui::Threshold& b, bool danger) {
  if (a.cond != b.cond) return false;
  const float* x = danger ? a.danger : a.warn;
  const float* y = danger ? b.danger : b.warn;
  for (int i = 0; i < ui::condValueCount(a.cond); ++i)
    if (x[i] != y[i]) return false;
  return true;
}

int thrDecimals(float v) { return fmodf(fabsf(v), 1.0f) > 0.05f ? 1 : 0; }

void drawThresholds(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "경고 기준", "메뉴", ctx.touch);
  const int cx[5] = {6, 70, 116, 164, 212};
  c.fillRect(0, 21, kWidth, 20, 0x0841);
  text(c, fontTiny(), kDim, middle_left, cx[0], 31, "항목");
  text(c, fontTiny(), kDim, middle_center, cx[1], 31, "단위");
  text(c, fontTiny(), kWarn, middle_center, cx[2], 31, "경고");
  text(c, fontTiny(), kDanger, middle_center, cx[3], 31, "위험");
  text(c, fontTiny(), kDim, middle_center, cx[4], 31, "조건");
  for (int r = 0; r < ui::kThresholdRows; ++r) {
    const int k = ui::thresholdRowItem(r);
    const ui::Rect row = L::thresholdRow(r);
    const ui::Threshold& t = ctx.menu->settings().thr[k];
    const ui::Threshold& d = ui::defaultThreshold(k);
    if (ctx.touch.on(row)) c.fillRect(row.x, row.y, row.w, row.h, kTilePress);
    const int y = row.y + row.h / 2;
    char w[24], dd[24];
    const int dec = thrDecimals(t.warn[0]) | thrDecimals(t.warn[1]) | thrDecimals(t.danger[0]) | thrDecimals(t.danger[1]);
    thrText(w, sizeof w - 1, t, false, dec);
    thrText(dd, sizeof dd - 1, t, true, dec);
    if (!sameValues(t, d, false)) strcat(w, "*");
    if (!sameValues(t, d, true)) strcat(dd, "*");
    text(c, fontSmall(), kText, middle_left, cx[0], y, ui::itemInfo(k).label);
    text(c, fontTiny(), kDim, middle_center, cx[1], y, ui::itemInfo(k).unit);
    text(c, fontSmall(), kWarn, middle_center, cx[2], y, w);
    text(c, fontSmall(), kDanger, middle_center, cx[3], y, dd);
    text(c, fontTiny(), kText, middle_center, cx[4], y, ui::condLabel(t.cond));
    c.drawFastHLine(0, row.y + row.h - 1, kWidth, kGrid);
  }
  text(c, fontTiny(), kFaint, middle_center, kWidth / 2, 308, "* = 기본값에서 바꿈 · 줄을 눌러 편집");
}

void drawThrEdit(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Menu& m = *ctx.menu;
  const int k = m.thresholdEditItem();
  const ui::Threshold& e = m.thresholdEdit();
  const ui::Threshold& d = ui::defaultThreshold(k);
  const bool range = ui::isRangeCond(e.cond);
  char title[40];
  snprintf(title, sizeof title, "%s 기준 (%s)", ui::itemInfo(k).label, ui::itemInfo(k).unit);
  drawHeader(c, title, "취소", ctx.touch);
  for (int i = 0; i < 4; ++i) {
    ButtonStyle st;
    st.font = fontTiny();
    if (static_cast<int>(e.cond) == i) st.fill = st.stroke = kAccent;
    drawButton(c, L::condButton(i), ui::condLabel(static_cast<ui::Cond>(i)), ctx.touch, st);
  }
  const ui::ThresholdSpec& sp = ui::thresholdSpec(k);
  const int dec = (sp.step < 1.0f) ? 1 : 0;
  for (int blk = 0; blk < 2; ++blk) {
    const bool danger = blk == 1;
    const int y = danger ? L::kThrDangerY : L::kThrWarnY;
    const uint16_t col = danger ? kDanger : kWarn;
    text(c, fontMidBold(), col, middle_left, 10, y + 15, danger ? "위험" : "경고");
    if (range) text(c, fontMid(), kDim, middle_center, 138, y + 15, "~");
    for (int j = 0; j < (range ? 2 : 1); ++j) {
      const int box = blk * 2 + j;
      const ui::Rect r = L::thresholdBox(box, range);
      const bool sel = m.thresholdEditBox() == box;
      c.fillRoundRect(r.x, r.y, r.w, r.h, 4, sel ? 0x19EE : kTile);
      c.drawRoundRect(r.x, r.y, r.w, r.h, 4, sel ? kAccent : kLine);
      char num[12];
      const float v = danger ? e.danger[j] : e.warn[j];
      ui::formatFixed(num, sizeof num, v, (dec || thrDecimals(v)) ? 1 : 0);
      text(c, &fonts::FreeSansBold12pt7b, col, middle_center, r.x + r.w / 2, r.y + r.h / 2 + 1, num);
    }
    char src[64];
    if (sameValues(e, d, danger)) {
      snprintf(src, sizeof src, "%s", ui::thresholdSource(k, danger));
    } else {
      char dv[24];
      thrText(dv, sizeof dv, d, danger, 0);
      snprintf(src, sizeof src, "사용자 설정 (기본 %s %s)", dv, ui::condLabel(d.cond));
    }
    text(c, fontTiny(), kFaint, middle_left, 10, y + 42, src);
  }
  const int box = m.thresholdEditBox();
  char sel[48], stepb[12];
  ui::formatFixed(stepb, sizeof stepb, sp.step, dec);
  snprintf(sel, sizeof sel, "선택: %s%s · 한 칸 %s", box < 2 ? "경고" : "위험",
           range ? (box % 2 == 0 ? " 아래" : " 위") : "", stepb);
  text(c, fontTiny(), kDim, middle_center, kWidth / 2, 196, sel);
  ButtonStyle big;
  big.font = &fonts::FreeSansBold18pt7b;  // "-" "+"만 (efontKR_24는 플래시를 많이 씀)
  drawButton(c, L::kThrMinus, "-", ctx.touch, big);
  drawButton(c, L::kThrPlus, "+", ctx.touch, big);
  if (m.thresholdEditError() != ui::ThresholdError::None)
    text(c, fontSmall(), kDanger, middle_center, kWidth / 2, 256, ui::thresholdErrorText(m.thresholdEditError()));
  drawButton(c, L::kThrDefault, "기본값으로", ctx.touch);
  ButtonStyle save;
  save.fill = save.stroke = kAccent;
  drawButton(c, L::kThrSave, "저장", ctx.touch, save);
}

// --- Wi-Fi (§3.6) ------------------------------------------------------------------

void drawWifi(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  char buf[48];
  if (s.ap_active) {
    // DEC-SEC-01: WPA2 + 무작위 숫자 8자리. 비밀번호·QR은 1분만 보이고, 화면을 탭하면 다시 1분
    drawHeader(c, "Wi-Fi 설정 모드", ctx.menu->backToMain() ? "메인" : "메뉴", ctx.touch);
    text(c, fontTiny(), kDim, middle_center, kWidth / 2, 34, "QR을 찍거나 아래 Wi-Fi에 접속");
    constexpr int kQr = 116, kQrX = (kWidth - kQr) / 2, kQrY = 44;
    if (s.ap_secret_visible && s.ap_pass[0]) {
      char qr[80];
      if (net::wifiQrString(s.ap_name, s.ap_pass, qr, sizeof qr) > 0) c.qrcode(qr, kQrX, kQrY, kQr);
    } else {
      c.fillRoundRect(kQrX, kQrY, kQr, kQr, 6, kTile);
      c.drawRoundRect(kQrX, kQrY, kQr, kQr, 6, kLine);
      text(c, fontSmall(), kDim, middle_center, kWidth / 2, kQrY + kQr / 2 - 10, "가려짐");
      text(c, fontTiny(), kAccent, middle_center, kWidth / 2, kQrY + kQr / 2 + 12, "탭하면 1분 표시");
    }
    text(c, fontTiny(), kDim, middle_left, 14, 180, "Wi-Fi");
    text(c, &fonts::FreeSansBold12pt7b, kText, middle_left, 70, 180, s.ap_name);
    text(c, fontTiny(), kDim, middle_left, 14, 206, "비밀번호");
    if (s.ap_secret_visible && s.ap_pass[0]) {
      text(c, &fonts::FreeSansBold12pt7b, kAccent, middle_left, 70, 206, s.ap_pass);
      snprintf(buf, sizeof buf, "%d초", s.ap_secret_seconds);
      text(c, fontTiny(), kDim, middle_right, kWidth - 12, 206, buf);
    } else {
      text(c, &fonts::FreeSansBold12pt7b, kDim, middle_left, 70, 206, "********");
    }
    if (s.ap_seconds_left >= 0) {
      snprintf(buf, sizeof buf, "192.168.4.1 / %d:%02d 뒤 닫힘", s.ap_seconds_left / 60,
               s.ap_seconds_left % 60);
    } else {
      snprintf(buf, sizeof buf, "192.168.4.1 / 계속 열어 둠");
    }
    text(c, fontTiny(), kDim, middle_center, kWidth / 2, 234, buf);
    drawButton(c, L::kApStop, "설정 모드 끝내기", ctx.touch);
    return;
  }
  drawHeader(c, "Wi-Fi", ctx.menu->backToMain() ? "메인" : "메뉴", ctx.touch);
  char ssid[sizeof s.ssid];  // 공유기 이름은 아무 UTF-8 → 글꼴에 없는 글자는 '?' (DEC-UI-34)
  ui::fontSafeText(ssid, sizeof ssid, s.ssid);
  const struct { const char* k; const char* v; uint16_t col; } rows[] = {
      {"상태", s.wifi_connected ? "연결됨" : (s.ssid[0] ? "끊김 (다시 시도 중)" : "설정 없음"), s.wifi_connected ? kOk : kDanger},
      {"SSID", ssid[0] ? ssid : "--", kText},
      {"IP", s.ip, kText},
  };
  for (int i = 0; i < 3; ++i) {
    text(c, fontSmall(), kDim, middle_left, 12, 38 + i * 22, rows[i].k);
    text(c, fontSmall(), rows[i].col, middle_left, 70, 38 + i * 22, rows[i].v);
  }
  if (s.wifi_connected) snprintf(buf, sizeof buf, "%d dBm", s.wifi_rssi);
  else snprintf(buf, sizeof buf, "--");
  text(c, fontSmall(), kDim, middle_left, 12, 104, "신호");
  text(c, fontSmall(), kText, middle_left, 70, 104, buf);
  text(c, fontSmall(), kDim, middle_left, 12, 126, "MAC");  // STA MAC (REQ-UI-43)
  text(c, fontSmall(), kText, middle_left, 70, 126, s.mac);
  c.drawRoundRect(12, 144, kWidth - 24, 66, 5, kLine);
  snprintf(buf, sizeof buf, "%s 에 접속해", s.ap_name);
  text(c, fontSmall(), kText, middle_left, 22, 160, "설정 모드를 켜면 폰으로");
  text(c, fontSmall(), kText, middle_left, 22, 177, buf);
  text(c, fontSmall(), kText, middle_left, 22, 194, "공유기를 고르고 비밀번호 입력");
  text(c, fontTiny(), kDim, middle_center, kWidth / 2, 232, "설정 모드는 2초 누르기");
  drawButton(c, L::kWifiReconnect, "다시 연결", ctx.touch);
  ButtonStyle hold;
  hold.stroke = kWarn;
  hold.color = kWarn;
  hold.hold = true;
  hold.hold_color = 0x6A02;  // 어두운 주황
  drawButton(c, L::kWifiSetupMode, "설정 모드", ctx.touch, hold);
}

// --- 화면 설정 -------------------------------------------------------------------------

// 분(0~1439) → "HH:MM"
void hhmm(char out[6], int minutes) {
  snprintf(out, 6, "%02d:%02d", (minutes / 60) % 24, minutes % 60);
}

void stepperText(lgfx::LGFX_Sprite& c, const ui::Rect& minus, const ui::Rect& plus, const char* value,
                 const TouchView& t) {
  ButtonStyle st;
  st.font = fontMid();
  drawButton(c, minus, "-", t, st);
  drawButton(c, plus, "+", t, st);
  text(c, fontMidBold(), kText, middle_center, (minus.x + minus.w + plus.x) / 2, minus.y + minus.h / 2, value);
}

void stepper(lgfx::LGFX_Sprite& c, const ui::Rect& minus, const ui::Rect& plus, int value, const TouchView& t) {
  ButtonStyle st;
  st.font = fontMid();
  drawButton(c, minus, "-", t, st);
  drawButton(c, plus, "+", t, st);
  char buf[12];
  snprintf(buf, sizeof buf, "%d", value);
  text(c, fontMidBold(), kText, middle_center, (minus.x + minus.w + plus.x) / 2, minus.y + minus.h / 2, buf);
}

void drawDisplay(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Settings& st = ctx.menu->settings();
  drawHeader(c, "화면", "메뉴", ctx.touch);
  text(c, fontLabel(), kText, middle_left, 12, 44, "화면 상시 켜기");
  ButtonStyle tog;
  if (st.always_on) {
    tog.fill = kAccent;
    tog.stroke = kAccent;
  }
  drawButton(c, L::kAlwaysOnToggle, st.always_on ? "켬" : "끔", ctx.touch, tog);
  if (ctx.menu->brightnessAdjustable()) {
    text(c, fontLabel(), kText, middle_left, 12, 90, "밝기 (%)");
    stepper(c, L::kBrightMinus, L::kBrightPlus, st.brightness_pct, ctx.touch);
  } else {
    text(c, fontLabel(), kFaint, middle_left, 12, 90, "밝기: 고정 배선 (조절 불가)");
  }
  text(c, fontLabel(), kText, middle_left, 12, 136, "유지 (초)");  // [-](x 100)와 겹치지 않게 짧게
  stepper(c, L::kTimeoutMinus, L::kTimeoutPlus, st.screen_timeout_s, ctx.touch);
  // 취침 모드 줄 (REQ-UI-38·39) → 누르면 취침 모드 화면
  const ui::Rect& e = L::kSleepEntry;
  c.fillRoundRect(e.x + 4, e.y + 2, e.w - 8, e.h - 4, 4, ctx.touch.on(e) ? kTilePress : kTile);
  text(c, fontLabel(), kText, middle_left, 12, e.y + e.h / 2, "취침 모드");
  char buf[24];
  if (st.sleep_enabled) {
    char a[6], b[6];
    hhmm(a, st.sleep_start_min);
    hhmm(b, st.sleep_end_min);
    snprintf(buf, sizeof buf, "%s~%s  >", a, b);
  } else {
    snprintf(buf, sizeof buf, "끔  >");
  }
  text(c, fontSmall(), st.sleep_enabled ? kAccent : kDim, middle_right, kWidth - 10, e.y + e.h / 2, buf);
  // 메인 화면 구성 줄 (REQ-UI-41, DEC-UI-32) → 누르면 구성 화면
  const ui::Rect& m = L::kMainLayoutEntry;
  c.fillRoundRect(m.x + 4, m.y + 2, m.w - 8, m.h - 4, 4, ctx.touch.on(m) ? kTilePress : kTile);
  text(c, fontLabel(), kText, middle_left, 12, m.y + m.h / 2, "메인 화면 구성");
  const bool sel = st.main_layout == ui::kLayoutSelect;
  text(c, fontSmall(), sel ? kAccent : kDim, middle_right, kWidth - 10, m.y + m.h / 2, sel ? "선택  >" : "전체  >");
  text(c, fontSmall(), kDim, middle_left, 12, 254, "밝기는 고정값 (조도 센서 없음)");
  text(c, fontSmall(), kDim, middle_left, 12, 272, "바로 적용, 몇 초 뒤 저장");
}

// 메인 화면 구성 (REQ-UI-41, DEC-UI-32): [전체]/[선택], 선택 구성의 1줄~4줄 항목 </> (전체면 흐리게)
void drawMainLayout(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Settings& st = ctx.menu->settings();
  const bool sel = st.main_layout == ui::kLayoutSelect;
  drawHeader(c, "메인 화면 구성", "화면", ctx.touch);
  text(c, fontLabel(), kText, middle_left, 12, 44, "구성");
  ButtonStyle on, off;
  on.fill = kAccent;
  on.stroke = kAccent;
  drawButton(c, L::kLayoutAllBtn, "전체", ctx.touch, sel ? off : on);
  drawButton(c, L::kLayoutSelBtn, "선택", ctx.touch, sel ? on : off);
  ButtonStyle arrow;
  arrow.font = fontMid();
  if (!sel) {
    arrow.stroke = kGrid;
    arrow.color = kFaint;
  }
  const TouchView none;  // 흐린 줄은 눌린 색도 없음
  for (int k = 0; k < ui::kMainRows; ++k) {
    const ui::Rect p = L::layoutRowPrev(k), n = L::layoutRowNext(k);
    char lbl[8];
    snprintf(lbl, sizeof lbl, "%d줄", k + 1);
    text(c, fontLabel(), sel ? kText : kFaint, middle_left, 12, p.y + p.h / 2, lbl);
    drawButton(c, p, "<", sel ? ctx.touch : none, arrow);
    drawButton(c, n, ">", sel ? ctx.touch : none, arrow);
    text(c, fontMidBold(), sel ? kText : kFaint, middle_center, (p.x + p.w + n.x) / 2, p.y + p.h / 2,
         ui::itemInfo(st.main_rows[k]).label);
  }
  text(c, fontSmall(), kDim, middle_left, 12, 254, "전체: 2열 5행 타일 10개");
  text(c, fontSmall(), kDim, middle_left, 12, 272, "선택: 온도·습도 + 고른 4줄 (크게)");
  text(c, fontSmall(), kDim, middle_left, 12, 290, "바로 적용, 몇 초 뒤 저장");
}

// 취침 모드 (REQ-UI-38·39, DES-UI-06): 켜기·시작·끝(10분 단위, 자정 넘김 가능)·취침 밝기
void drawSleep(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Settings& st = ctx.menu->settings();
  drawHeader(c, "취침 모드", "화면", ctx.touch);
  text(c, fontLabel(), kText, middle_left, 12, 44, "취침 모드");
  ButtonStyle tog;
  if (st.sleep_enabled) {
    tog.fill = kAccent;
    tog.stroke = kAccent;
  }
  drawButton(c, L::kSleepToggle, st.sleep_enabled ? "켬" : "끔", ctx.touch, tog);
  char a[6], b[6];
  hhmm(a, st.sleep_start_min);
  hhmm(b, st.sleep_end_min);
  text(c, fontLabel(), kText, middle_left, 12, 90, "시작");
  stepperText(c, L::kSleepStartMinus, L::kSleepStartPlus, a, ctx.touch);
  text(c, fontLabel(), kText, middle_left, 12, 136, "끝");
  stepperText(c, L::kSleepEndMinus, L::kSleepEndPlus, b, ctx.touch);
  if (ctx.menu->brightnessAdjustable()) {
    text(c, fontLabel(), kText, middle_left, 12, 182, "취침 밝기 (%)");
    stepper(c, L::kSleepBrMinus, L::kSleepBrPlus, st.sleep_brightness_pct, ctx.touch);
  }
  text(c, fontSmall(), kDim, middle_left, 12, 216, "현지 시각 기준, 허브 시각 전에는 적용 안 함");
  text(c, fontSmall(), kDim, middle_left, 12, 234, "취침 중에는 상시 켜기 무시");
  text(c, fontSmall(), kDim, middle_left, 12, 252, "오래 누르면 1시간씩");
}

// --- CO2 보정 · 설치 고도 ------------------------------------------------------------

void bigNumber(lgfx::LGFX_Sprite& c, int value, int y, const TouchView& t) {
  ButtonStyle st;
  st.font = &fonts::FreeSansBold18pt7b;  // "-" "+"만 (efontKR_24는 플래시를 많이 씀)
  drawButton(c, L::kBigMinus, "-", t, st);
  drawButton(c, L::kBigPlus, "+", t, st);
  char buf[12];
  snprintf(buf, sizeof buf, "%d", value);
  text(c, fontBigNum(), kText, middle_center, kWidth / 2, y, buf);
}

void footer(lgfx::LGFX_Sprite& c, const char* right, const TouchView& t) {
  drawButton(c, L::kFooterLeft, "취소", t);
  ButtonStyle st;
  st.fill = kAccent;
  st.stroke = kAccent;
  drawButton(c, L::kFooterRight, right, t, st);
}

void drawCo2Set(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "CO2 보정 (1/2)", "취소", ctx.touch);
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 44, "기준 농도를 맞추세요");
  text(c, fontSmall(), kDim, middle_center, kWidth / 2, 64, "실외 공기는 약 420 ppm");
  bigNumber(c, ctx.menu->frcPpm(), 134, ctx.touch);
  text(c, fontSmall(), kDim, middle_center, kWidth / 2, 168, "ppm");
  text(c, fontSmall(), kWarn, middle_center, kWidth / 2, 214, "창밖 공기에 5분 이상 둔 뒤 실행");
  footer(c, "다음", ctx.touch);
}

void drawCo2Confirm(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "CO2 보정 (2/2)", nullptr, ctx.touch);
  char buf[32];
  text(c, fontMidBold(), kText, middle_center, kWidth / 2, 70, "CO2 보정을 실행할까요?");
  snprintf(buf, sizeof buf, "기준 %d ppm", ctx.menu->frcPpm());
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 98, buf);
  text(c, fontSmall(), kWarn, middle_center, kWidth / 2, 126, "센서 보정값이 바뀌며 되돌릴 수 없습니다");
  text(c, fontSmall(), kDim, middle_center, kWidth / 2, 172, "실행은 2초 누르기");
  ButtonStyle cancel;
  cancel.font = fontMid();
  drawButton(c, L::kConfirmCancel, "취소", ctx.touch, cancel);
  ButtonStyle run;
  run.font = fontMid();
  run.stroke = kDanger;
  run.color = kDanger;
  run.hold = true;
  drawButton(c, L::kConfirmRun, "실행", ctx.touch, run);
}

void drawAltitude(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "설치 고도 (m)", "취소", ctx.touch);
  text(c, fontSmall(), kDim, middle_center, kWidth / 2, 44, "SCD41 압력 보정에 씀");
  bigNumber(c, ctx.menu->altitudeEdit(), 136, ctx.touch);
  char buf[32];
  snprintf(buf, sizeof buf, "%d ~ %d (한 칸 %d)", ui::kAltitudeRange.min, ui::kAltitudeRange.max, ui::kAltitudeRange.step);
  text(c, fontSmall(), kDim, middle_center, kWidth / 2, 190, buf);
  footer(c, "저장", ctx.touch);
}

// --- API 토큰 · 기기 정보 ---------------------------------------------------------------

void drawToken(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "API 토큰", ctx.menu->backToMain() ? "메인" : "메뉴", ctx.touch);
  const char* token = ctx.token;
  const bool has = token != nullptr && token[0] != '\0';
  if (!has) {
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 74, "Wi-Fi 설정 후 생성됩니다");
  } else {
    char line[17];
    const size_t len = strlen(token);
    for (size_t i = 0, r = 0; i < len && r < 2; i += 16, ++r) {
      const size_t k = len - i < 16 ? len - i : 16;
      memcpy(line, token + i, k);
      line[k] = '\0';
      text(c, fontMid(), kText, middle_center, kWidth / 2, 62 + static_cast<int>(r) * 24, line);
    }
  }
  // 허브 연결 상태 (REQ-SEC-11·12, DEC-SEC-06): 대기 중 남은 시간 또는 "허브에 연결됨" (30초)
  const ui::Rect box{8, 106, kWidth - 16, 32};
  if (ctx.pair_seconds > 0) {
    char t[8], buf[40];
    net::formatMinSec(t, sizeof t, ctx.pair_seconds);
    snprintf(buf, sizeof buf, "허브 연결 대기 중 %s", t);
    c.drawRoundRect(box.x, box.y, box.w, box.h, 5, kAccent);
    text(c, fontLabel(), kAccent, middle_center, kWidth / 2, box.y + box.h / 2, buf);
  } else if (ctx.pair_done) {
    c.drawRoundRect(box.x, box.y, box.w, box.h, 5, kOk);
    text(c, fontLabel(), kOk, middle_center, kWidth / 2, box.y + box.h / 2, "허브에 연결됨");
  }
  text(c, fontSmall(), kDim, middle_left, 12, 156, "1. SmartThings 앱에서 기기 추가");
  text(c, fontSmall(), kDim, middle_left, 12, 174, "2. [허브 연결] 2초, 2분 안에 연결");
  text(c, fontSmall(), kDim, middle_left, 12, 192, "안 되면 드라이버 설정에 토큰 입력");
  text(c, fontSmall(), kWarn, middle_left, 12, 232, "재생성하면 허브 연결을 다시 해야 함");
  // [허브 연결] 2초 (왼쪽, 파랑) · [재생성] 2초 (오른쪽, 주황). 대기 중이면 [허브 연결]을 채움
  ButtonStyle pair;
  pair.stroke = kAccent;
  pair.color = has ? kText : kFaint;
  pair.hold = has;
  pair.hold_color = 0x1A6F;  // 진한 파랑
  if (ctx.pair_seconds > 0) pair.fill = 0x1A6F;
  drawButton(c, L::kTokenPair, "허브 연결 (2초)", ctx.touch, pair);
  ButtonStyle st;
  st.stroke = kWarn;
  st.color = kWarn;
  st.font = fontSmall();
  st.hold = true;
  st.hold_color = 0x6A02;
  drawButton(c, L::kTokenRegen, "재생성 (2초)", ctx.touch, st);
}

void drawInfo(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  drawHeader(c, "기기 정보", "메뉴", ctx.touch);
  text(c, fontSmallBold(), kText, middle_left, 10, 34, "전압");
  text(c, fontTiny(), kDim, middle_right, 120, 34, "현재");
  text(c, fontTiny(), kDim, middle_right, 175, 34, "최저");
  text(c, fontTiny(), kDim, middle_right, 230, 34, "최고");
  const struct { const char* n; float v, lo, hi; bool bad; } rows[] = {
      {"5V", s.v5, s.v5_min, s.v5_max, power::v5Low(s.v5)},
      {"센서 3.3V", s.v3v3_sensor, s.v3v3_min, s.v3v3_max, power::v33OutOfRange(s.v3v3_sensor)},
  };
  for (int i = 0; i < 2; ++i) {
    const int y = 54 + i * 20;
    char a[12], b[12], d[12];
    ui::formatFixed(a, sizeof a, rows[i].v, 2);
    ui::formatFixed(b, sizeof b, rows[i].lo, 2);
    ui::formatFixed(d, sizeof d, rows[i].hi, 2);
    text(c, fontSmall(), kText, middle_left, 10, y, rows[i].n);
    text(c, fontSmall(), rows[i].bad ? kWarn : kText, middle_right, 120, y, a);
    text(c, fontSmall(), kDim, middle_right, 175, y, b);
    text(c, fontSmall(), kDim, middle_right, 230, y, d);
  }
  char up[16], mem[40];
  ui::formatUptime(up, sizeof up, s.uptime_s);
  snprintf(mem, sizeof mem, "RAM %lu KB · PSRAM %lu KB", static_cast<unsigned long>(s.free_heap / 1024),
           static_cast<unsigned long>(s.free_psram / 1024));
  char boot[48] = "?", clock[32] = "모름 (허브 시각 전)", fan[40] = "-";
  const int tz = ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin;
  if (ctx.info != nullptr) {
    snprintf(boot, sizeof boot, "%s · %lu번째 · 저전압 %lu", ctx.info->reset_reason,
             static_cast<unsigned long>(ctx.info->boot_count), static_cast<unsigned long>(ctx.info->brownout_count));
    // 팬 세정 (REQ-UI-26): 세정 뒤 누적 가동시간 기준 (꺼져 있던 시간은 안 셈)
    const InfoView& f = *ctx.info;
    if (!f.fan_known) {
      snprintf(fan, sizeof fan, "-");
    } else if (f.fan_running) {
      snprintf(fan, sizeof fan, "세정 중 · %d일 주기", f.fan_days);
    } else if (!f.fan_ever) {
      snprintf(fan, sizeof fan, "기록 없음 · %d일 주기", f.fan_days);
    } else {
      snprintf(fan, sizeof fan, "가동 %lu일 %lu시간 전 · %d일 주기", static_cast<unsigned long>(f.fan_since_s / 86400),
               static_cast<unsigned long>((f.fan_since_s / 3600) % 24), f.fan_days);
    }
  }
  const int lm = ui::localMinuteOfDay(s.time_synced ? s.epoch : 0, tz);
  if (lm >= 0) {
    const int a = tz < 0 ? -tz : tz;
    if (a % 60 == 0)
      snprintf(clock, sizeof clock, "%02d:%02d (UTC%c%d)", lm / 60, lm % 60, tz < 0 ? '-' : '+', a / 60);
    else
      snprintf(clock, sizeof clock, "%02d:%02d (UTC%c%d:%02d)", lm / 60, lm % 60, tz < 0 ? '-' : '+', a / 60, a % 60);
  }
  const char* rows2[][2] = {{"펌웨어", s.fw_version}, {"가동", up},   {"화면", s.panel},  {"여유 메모리", mem},
                            {"IP", s.ip},             {"리셋", boot}, {"시각", clock},    {"팬 세정", fan}};
  for (int i = 0; i < 8; ++i) {
    text(c, fontSmall(), kDim, middle_left, 10, 108 + i * 19, rows2[i][0]);
    text(c, fontSmall(), kText, middle_left, 90, 108 + i * 19, rows2[i][1]);
  }
  // 공장 초기화 (REQ-UI-37, DEC-UI-24): 2초 누름
  ButtonStyle st;
  st.stroke = kDanger;
  st.color = kDanger;
  st.hold = true;
  drawButton(c, L::kFactoryReset, "공장 초기화 (2초)", ctx.touch, st);
}

void drawTouchCal(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "터치 보정", "메뉴", ctx.touch);
  const char* lines[] = {"[시작]을 누르면 네 모서리에", "차례로 화살표가 나옵니다.", "화살표 끝을 펜이나 손톱으로",
                         "정확히 눌러 주세요.", "", "보정값은 바로 저장됩니다.",
                         "터치가 어긋나 메뉴를 못 쓰면", "보드의 BOOT 버튼을 2초 누르세요."};
  for (int i = 0; i < 8; ++i)
    text(c, fontSmall(), i >= 6 ? kWarn : kText, middle_center, kWidth / 2, 50 + i * 20, lines[i]);
  ButtonStyle st;
  st.fill = st.stroke = kAccent;
  drawButton(c, L::kTouchCalStart, "시작", ctx.touch, st);
}

}  // namespace

int sensorsContentHeight() {
  ui::Snapshot s;
  Section secs[5];
  const int ns = buildSections(s, secs);
  int h = 0;
  for (int i = 0; i < ns; ++i) h += kSecH + secs[i].n * kRowH;
  return h + 4;
}

void drawPage(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  if (ctx.menu->page() != ui::Page::Main) c.fillScreen(kBg);
  switch (ctx.menu->page()) {
    case ui::Page::Main: drawMain(c, ctx); break;
    case ui::Page::Graph: drawGraph(c, ctx); break;
    case ui::Page::Menu: drawMenu(c, ctx); break;
    case ui::Page::Sensors: drawSensors(c, ctx); break;
    case ui::Page::I2cScan: drawI2c(c, ctx); break;
    case ui::Page::Thresholds: drawThresholds(c, ctx); break;
    case ui::Page::ThrEdit: drawThrEdit(c, ctx); break;
    case ui::Page::TouchCal: drawTouchCal(c, ctx); break;
    case ui::Page::Wifi: drawWifi(c, ctx); break;
    case ui::Page::Display: drawDisplay(c, ctx); break;
    case ui::Page::Sleep: drawSleep(c, ctx); break;
    case ui::Page::MainLayout: drawMainLayout(c, ctx); break;
    case ui::Page::Co2Set: drawCo2Set(c, ctx); break;
    case ui::Page::Co2Confirm: drawCo2Confirm(c, ctx); break;
    case ui::Page::Altitude: drawAltitude(c, ctx); break;
    case ui::Page::Token: drawToken(c, ctx); break;
    case ui::Page::Info: drawInfo(c, ctx); break;
  }
}

}  // namespace screen
