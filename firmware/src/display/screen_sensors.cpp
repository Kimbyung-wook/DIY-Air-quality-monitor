// 센서 값 확인 (UI_DESIGN.md §3.5, 스크롤)·I2C ID 스캔 (§3.3, REQ-UI-23·25)
#include "screen_pages.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"  // sensors::kI2cHz
#include "font_text.h"
#include "pins.h"
#include "ui_logic.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

namespace {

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

}  // namespace

void drawSensors(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  Section secs[5];
  const int ns = buildSections(*ctx.snapshot, secs);
  const int top = L::kListTop, view = kHeight - top, scroll = ctx.menu->scroll();
  drawHeader(c, "센서 값", "메뉴", ctx.touch);
  c.fillRect(0, 21, kWidth, 16, kTableHead);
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

int sensorsContentHeight() {
  ui::Snapshot s;
  Section secs[5];
  const int ns = buildSections(s, secs);
  int h = 0;
  for (int i = 0; i < ns; ++i) h += kSecH + secs[i].n * kRowH;
  return h + 4;
}

}  // namespace screen
