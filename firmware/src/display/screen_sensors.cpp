// 센서 값 확인 (UI_DESIGN.md §3.5, 스크롤)·I2C ID 스캔 (§3.3, REQ-UI-23·25)
#include "screen_pages.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"  // sensors::kI2cHz
#include "i2c_text.h"
#include "font_text.h"
#include "pins.h"
#include "ui_logic.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

namespace {

// 글자 (DEC-UI-41): 모두 14 (머리줄·이름·값·raw·열 머리, 굵게 없음).
// 열 (사용자 2026-12-05: 값과 단위를 나눠 숫자 끝을 맞춤): 이름 x 8~ (최대 "센서 3.3V" 약 62px),
// raw 오른쪽 끝 x 124 ("0x00000000" 70px → 54~), 값 숫자 오른쪽 끝 x 186 ("1000.0" 약 45px → 141~),
// 단위 왼쪽 x 192 회색 ("ug/m³" 약 40px → 232). 글자 값(변종·상태)은 오른쪽 끝 x 234
constexpr int kSecH = L::kSensorHeadH, kRowH = L::kSensorRowH;
constexpr int kRawRight = 124, kNumRight = 186, kUnitLeft = 192, kStrRight = 234;

struct SensorRow {
  const char* name;
  long raw;      // 센서가 보낸 정수, -1 = 없음
  float v;
  int dec;
  const char* unit;
  const char* str;      // nullptr = 숫자 값. 숫자 대신 글자 값 (SCD41 변종, SEN68 상태)
  bool warn;            // 글자 값을 주황으로 (상태 레지스터에 비트가 켜짐)
  const char* raw_str;  // nullptr = raw 숫자. raw 열 글자 (SEN68 상태 레지스터 16진)
  int8_t warm;          // 예열 묶음 (ui::WarmId), -1 = 없음 (REQ-SEN-17)
};

constexpr const char* kIgnoredText = "무시";  // 센서 값 무시 (사용자 2026-12-27)

constexpr int kMaxRows = 12;  // SEN68: PM 4 + VOC·VOC 기준선·안내·NOx·HCHO + 온도·습도 + 상태
constexpr int kSections = 5;

struct Section {
  const char* head;
  int8_t sensor;  // 값 갱신 점 (ui::SensorId), -1 = 점 없음 (전압)
  ui::SensorState st;
  bool has_state;
  SensorRow rows[kMaxRows];
  int n;
};

// REQ-UI-23, UI_DESIGN §3.5: SEN68 PM1·2.5·4·10·VOC·NOx·HCHO·온도·습도·상태, SCD41 CO2·온도·습도·변종,
// SHT45 온도·습도, ZE07 CO, 전압. 온습도는 센서 자체 값 (대표 온습도 temp_c가 아님, REQ-SEN-03)
int buildSections(const ui::Snapshot& s, Section* out) {
  const bool r0 = s.raw_valid[ui::kSen68], r1 = s.raw_valid[ui::kScd41], r2 = s.raw_valid[ui::kSht45],
             r3 = s.raw_valid[ui::kZe07];
  auto rw = [](bool ok, uint16_t v) { return ok ? static_cast<long>(v) : -1L; };
  // SEN68 상태 레지스터 (32비트, 0 = 이상 없음): raw 열 16진, 값 열 "오류 없음"/"확인 필요". 값을 못 읽었으면 "--"
  static char status_hex[12];
  if (r0) snprintf(status_hex, sizeof status_hex, "0x%08lX", static_cast<unsigned long>(s.sen68_status));
  else snprintf(status_hex, sizeof status_hex, "--");
  // 무시한 센서는 raw_valid가 false라 raw·값·상태가 모두 "--" (bridge::applyIgnore)
  const char* status_text = !r0 ? "--" : (s.sen68_status == 0 ? "오류 없음" : "확인 필요");
  const char* variant = (s.scd41_variant[0] != '\0' && !s.sensorIgnored(ui::kScd41) && s.sensors[ui::kScd41] != ui::SensorState::Missing)
                            ? s.scd41_variant
                            : "--";
  Section& sen = out[0];
  sen = {"SEN68 · I2C 0x6B", ui::kSen68, s.sensors[ui::kSen68], true, {}, 0};
  const SensorRow sen_rows[] = {
      {"PM1", rw(r0, s.raw_sen68[0]), s.pm1, 1, kUnitPm, nullptr, false, nullptr, ui::kWarmPm},
      {"PM2.5", rw(r0, s.raw_sen68[1]), s.pm25, 1, kUnitPm, nullptr, false, nullptr, ui::kWarmPm},
      {"PM4", rw(r0, s.raw_sen68[2]), s.pm4, 1, kUnitPm, nullptr, false, nullptr, ui::kWarmPm},
      {"PM10", rw(r0, s.raw_sen68[3]), s.pm10, 1, kUnitPm, nullptr, false, nullptr, ui::kWarmPm},
      {"VOC", rw(r0, s.raw_sen68[6]), s.voc_index, 0, "", nullptr, false, nullptr, ui::kWarmVoc},
      // VOC 기준선 = VOC 알고리즘이 학습한 원시값 평균 (이름 2026-12-26 사용자 "VOC 기준선으로 바꿔줘"): raw 열 = 지금 원시값(비교용), 값 = 기준선 (원시 ticks, 농도 아님).
      // 형식은 추정 (sensirion_data::vocStateMean). 다음 줄은 읽는 법 안내 (흐리게)
      {"VOC 기준선", s.voc_raw_now, s.voc_raw_mean, 0, "원시", nullptr, false, nullptr, -1},
      {"  낮을수록 VOC 많음", -1L, NAN, 0, "", "", false, "", -1},
      {"NOx", rw(r0, s.raw_sen68[7]), s.nox_index, 0, "", nullptr, false, nullptr, ui::kWarmNox},
      {"HCHO", rw(r0, s.raw_sen68[8]), s.hcho_ppb, 1, "ppb", nullptr, false, nullptr, ui::kWarmHcho},
      {"온도", rw(r0, s.raw_sen68[5]), s.sen68_temp_c, 2, "°C", nullptr, false, nullptr, -1},
      {"습도", rw(r0, s.raw_sen68[4]), s.sen68_rh, 1, "%RH", nullptr, false, nullptr, -1},
      {"상태", -1L, NAN, 0, "", status_text, r0 && s.sen68_status != 0, status_hex, -1},
  };
  for (const SensorRow& r : sen_rows) sen.rows[sen.n++] = r;
  out[1] = {"SCD41 · I2C 0x62", ui::kScd41, s.sensors[ui::kScd41], true,
            {{"CO2", rw(r1, s.raw_scd41[0]), s.co2_ppm, 0, "ppm", nullptr, false, nullptr, ui::kWarmCo2},
             {"온도", rw(r1, s.raw_scd41[1]), s.scd41_temp_c, 2, "°C", nullptr, false, nullptr, -1},
             {"습도", rw(r1, s.raw_scd41[2]), s.scd41_rh, 1, "%RH", nullptr, false, nullptr, -1},
             {"변종", -1L, NAN, 0, "", variant, false, nullptr, -1}},
            4};
  out[2] = {"SHT45 · I2C 0x44", ui::kSht45, s.sensors[ui::kSht45], true,
            {{"온도", rw(r2, s.raw_sht45[0]), s.sht45_temp_c, 2, "°C", nullptr, false, nullptr, -1},
             {"습도", rw(r2, s.raw_sht45[1]), s.sht45_rh, 1, "%RH", nullptr, false, nullptr, -1}},
            2};
  out[3] = {"ZE07-CO · UART1", ui::kZe07, s.sensors[ui::kZe07], true, {{"CO", rw(r3, s.raw_ze07), s.co_ppm, 1, "ppm", nullptr, false, nullptr, ui::kWarmCo}}, 1};
  auto mv = [](float v) { return isnan(v) ? -1L : static_cast<long>(lroundf(v)); };
  // 핀 번호는 보드 핀 표(DES-HW-03)에서. 보드마다 다름 (NodeMCU-32S 34·35)
  static char v5_name[16], v33_name[18];
  if (v5_name[0] == '\0') {
    snprintf(v5_name, sizeof v5_name, "전체 5V");  // 핀 표시는 뺌 (2026-12-05 사용자)
    snprintf(v33_name, sizeof v33_name, "센서 3.3V");
  }
  const char* off5 = (s.ignored & ui::kIgnoreV5) ? kIgnoredText : nullptr;  // 값 자리에 "무시" (전압은 센서 머리줄이 없음)
  const char* off33 = (s.ignored & ui::kIgnoreV33) ? kIgnoredText : nullptr;
  out[4] = {"전압 (raw = 핀 mV)", -1, ui::SensorState::Missing, false,
            {{v5_name, mv(s.v5_pin_mv), s.v5, 2, "V", off5, false, nullptr, -1},
             {v33_name, mv(s.v3v3_pin_mv), s.v3v3_sensor, 2, "V", off33, false, nullptr, -1}},
            2};
  return kSections;
}

// 14px로 칸(max_w)을 넘으면 끝을 "…"로 (센서가 보낸 시리얼처럼 길이를 모르는 글자, DEC-UI-41: 12로 줄이지 않음)
void fitLine(lgfx::LGFX_Sprite& c, Ink col, int x, int y, const char* s, int max_w) {
  char buf[64];
  ui::fitText(buf, sizeof buf, s, 14, max_w);
  text(c, fontLabel(), col, middle_left, x, y, buf);
}

Ink stateColor(ui::SensorState st) {
  switch (st) {
    case ui::SensorState::Ok: return kOk;
    case ui::SensorState::Warmup: return kAccent;  // 예열은 경고 색 아님 (DEC-SEN-10)
    case ui::SensorState::Error: return kDanger;
    default: return kDim;
  }
}

// 값 갱신 점 (사용자 2026-12-25): 센서 이름 알약 앞 (지름 9, 모든 센서 같은 열). 전압은 점 없이 알약 x 4
constexpr int kBeatX = 8, kBeatR = 4, kPillAfterBeat = 16;
void sectionHead(lgfx::LGFX_Sprite& c, const Section& sec, int y, const BeatView& beat, const ui::Snapshot& s) {
  c.fillRect(0, y, kWidth, kSecH, kTile);
  const bool dot = sec.sensor >= 0 && beat.updated_ms != nullptr;
  if (dot) beatDot(c, beat, kBeatX, y + kSecH / 2, kBeatR, kTile, sec.sensor);
  pillText(c, fontLabel(), kText, middle_left, dot ? kPillAfterBeat : 4, y + kSecH / 2, sec.head);  // 센서 이름 알약 (DEC-UI-42)
  if (s.sensorIgnored(sec.sensor)) {
    text(c, fontLabel(), kDim, middle_right, kWidth - 6, y + kSecH / 2, kIgnoredText);
  } else if (sec.sensor >= 0 && beat.remote[sec.sensor]) {
    text(c, fontLabel(), kDim, middle_right, kWidth - 6, y + kSecH / 2, "원격 멈춤");
  } else if (sec.has_state) {
    // 오류면 "오류" 대신 종류 (사용자 2026-12-25 "어떤 오류인지 확인할 수 있게"), 값 멈춤도 여기
    const char* f = sec.sensor >= 0 ? ui::faultText(sec.st, s.fault[sec.sensor], s.sen68_status, beatOf(beat, sec.sensor))
                                    : nullptr;
    if (f) text(c, fontLabel(), kDanger, middle_right, kWidth - 6, y + kSecH / 2, f);
    else text(c, fontLabel(), stateColor(sec.st), middle_right, kWidth - 6, y + kSecH / 2, ui::sensorStateLabel(sec.st));
  }
}

// 한 줄: 이름·raw·값·단위 (y = 줄 위쪽)
void sensorRow(lgfx::LGFX_Sprite& c, const PageContext& ctx, const SensorRow& row, bool link, int y) {
  // link = 전압 두 줄, 누르면 그래프 (사용자 2026-12-27): 누름 색 + 끝에 ">" (L::voltRow와 같은 자리, test_render)
  if (link && ctx.touch.on(ui::Rect{0, y, kWidth, kRowH})) c.fillRect(0, y, kWidth, kRowH - 1, kTilePress);
  if (link) text(c, fontLabel(), kDim, middle_right, kStrRight, y + kRowH / 2, ">");
  char num[16], raw[12];
  if (row.raw_str != nullptr) snprintf(raw, sizeof raw, "%s", row.raw_str);
  else if (row.raw < 0) snprintf(raw, sizeof raw, "--");
  else snprintf(raw, sizeof raw, "%ld", row.raw);
  // 글자 값·raw 글자가 모두 ""인 줄은 안내 줄 (흐리게, 값 없음)
  const bool note = row.str != nullptr && row.str[0] == '\0' && row.raw_str != nullptr && row.raw_str[0] == '\0';
  text(c, fontLabel(), note ? kDim : kText, middle_left, 8, y + kRowH / 2, row.name);
  text(c, fontLabel(), kDim, middle_right, kRawRight, y + kRowH / 2, raw);
  char warm[20] = "";
  if (row.warm >= 0) ui::formatWarmLeft(warm, sizeof warm, ctx.snapshot->warm_left_s[row.warm]);
  if (warm[0] != '\0') {  // 예열 중: 값·단위 자리에 "예열 2:30" (REQ-SEN-17)
    text(c, fontLabel(), kAccent, middle_right, kStrRight, y + kRowH / 2, warm);
  } else if (row.str != nullptr) {
    const Ink col = strcmp(row.str, "--") == 0 ? kFaint
                         : strcmp(row.str, kIgnoredText) == 0 ? kDim
                                                              : (row.warn ? kWarn : kText);
    text(c, fontLabel(), col, middle_right, link ? kStrRight - 14 : kStrRight, y + kRowH / 2, row.str);
  } else {
    ui::formatFixed(num, sizeof num, row.v, row.dec);
    const bool learn = row.warm >= 0 && ctx.snapshot->learning[row.warm];  // 학습 중 값은 흐리게
    text(c, fontLabel(), isnan(row.v) ? kFaint : (learn ? kDim : kText), middle_right, kNumRight, y + kRowH / 2, num);
    if (row.unit[0]) text(c, fontLabel(), kDim, middle_left, kUnitLeft, y + kRowH / 2, row.unit);
  }
  c.drawFastHLine(4, y + kRowH - 1, kWidth - 8, kGrid);
}

}  // namespace

void drawSensors(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  Section secs[kSections];
  const int ns = buildSections(*ctx.snapshot, secs);
  const int top = L::kListTop, view = kHeight - top, scroll = ctx.menu->scroll();
  drawHeader(c, "센서 값", "메뉴", ctx.touch);
  c.fillRect(0, 21, kWidth, 16, kTableHead);
  text(c, fontLabel(), kDim, middle_left, 8, 29, "항목");
  text(c, fontLabel(), kDim, middle_right, kRawRight, 29, "raw");
  text(c, fontLabel(), kDim, middle_right, kNumRight, 29, "값");
  text(c, fontLabel(), kDim, middle_left, kUnitLeft, 29, "단위");
  c.setClipRect(0, top, kWidth, view);
  beatClip(top, kHeight);  // 스크롤 영역 밖 점은 다시 그리지 않음
  int starts[kSections];
  int y = 0;
  for (int i = 0; i < ns; ++i) {
    starts[i] = y;
    y += kSecH + secs[i].n * kRowH;
  }
  for (int i = 0; i < ns; ++i) {
    const Section& sec = secs[i];
    int yy = top + starts[i] - scroll;
    sectionHead(c, sec, yy, ctx.beat, *ctx.snapshot);
    yy += kSecH;
    for (int r = 0; r < sec.n; ++r, yy += kRowH) {
      if (yy < top - kRowH || yy > kHeight) continue;
      sensorRow(c, ctx, sec.rows[r], sec.sensor < 0, yy);
    }
  }
  // 지금 보이는 센서의 머리줄은 위에 붙임
  int cur = 0;
  for (int i = 0; i < ns; ++i)
    if (starts[i] <= scroll) cur = i;
  // 다음 센서 머리줄이 올라오면 붙은 머리줄을 위로 밀어 겹치지 않게 (겹치면 다음 센서 줄 위에 앞 센서 이름이 보임)
  if (scroll > starts[cur]) {
    int hy = top;
    if (cur + 1 < ns) {
      const int next_y = top + starts[cur + 1] - scroll;
      if (next_y - kSecH < hy) hy = next_y - kSecH;
    }
    beatForgetRows(hy, hy + kSecH);  // 붙은 머리줄이 덮은 점은 버림
    sectionHead(c, secs[cur], hy, ctx.beat, *ctx.snapshot);
  }
  c.clearClipRect();
  const int total = sensorsContentHeight();
  if (total > view) {
    const int bh = view * view / total < 20 ? 20 : view * view / total;
    const int max = total - view;
    c.fillRect(kWidth - 3, top + (view - bh) * scroll / max, 3, bh, kFaint);
  }
}

// --- I2C 상태/설정 (§3.3, REQ-UI-25, 옛 I2C ID 스캔) ------------------------------------------------------------

constexpr int kI2cBeatR = 3;  // 메인 칸 점과 같은 크기
constexpr int kI2cBeatX = 14, kI2cNameX = kI2cBeatX + kI2cBeatR + 6;  // 점·이름 시작 (세 줄 같게)
constexpr int kI2cRowX = 4;  // 장치 연결·복구 줄 양쪽 여백
constexpr int kI2cExpected = static_cast<int>(sizeof(I2cView::dev) / sizeof(I2cView::dev[0]));  // 0x44·0x62·0x6B
static int i2cSensor(uint8_t addr) {
  switch (addr) {
    case 0x44: return ui::kSht45;  // DES-HW-04
    case 0x62: return ui::kScd41;
    case 0x6B: return ui::kSen68;
    default: return -1;
  }
}

namespace {

// 장치 연결 수·버스 복구 횟수 (y 51)
void i2cCountLine(lgfx::LGFX_Sprite& c, const I2cView& v) {
  int ok = 0;
  for (const I2cView::Dev& d : v.dev) ok += d.found ? 1 : 0;
  // 한 줄 (사용자 2026-12-26 "장치 연결과 버스 복구는 같은 행으로 합쳐줘."): 왼쪽 장치 연결 수, 오른쪽 복구 횟수.
  // 겹침은 test_render (0·12·123·999·1000회)
  char cnt[40], rec[24];
  ui::formatI2cRecover(rec, sizeof rec, v.recoveries);
  c.setFont(fontLabel());
  // 양쪽 여백 4 (장치 칸과 같은 선, PM 2026-12-26). 글자 사이 8px 넘는 가장 긴 꼴 (원문 빈칸 우선)
  for (int form = 0; form < ui::kI2cCountForms; ++form) {
    ui::formatI2cCount(cnt, sizeof cnt, ok, kI2cExpected, form);
    if (kI2cRowX + c.textWidth(cnt) + 8 <= kWidth - kI2cRowX - c.textWidth(rec)) break;
  }
  text(c, fontLabel(), ok == kI2cExpected ? kOk : kWarn, middle_left, kI2cRowX, 51, cnt);
  text(c, fontLabel(), v.recoveries ? kWarn : kOk, middle_right, kWidth - kI2cRowX, 51, rec);
}

// 선 상태 (스캔 직전 점검): 정상 = 외부 풀업 있음, 끊김 = 떠 있음, GND = 풀업에도 LOW
void i2cLineState(lgfx::LGFX_Sprite& c, const I2cView& v) {
  auto lineWord = [](sensors::LineState st) {
    switch (st) {
      case sensors::LineState::PulledUp: return "정상";
      case sensors::LineState::Floating: return "끊김";
      case sensors::LineState::Stuck: return "GND";
      default: return "?";
    }
  };
  auto worst = [](sensors::LineState a, sensors::LineState b) {
    return static_cast<int>(a) > static_cast<int>(b) ? a : b;
  };
  const sensors::LineState w = worst(v.sda, v.scl);
  const Ink col = w == sensors::LineState::Stuck ? kDanger : (w == sensors::LineState::PulledUp ? kOk : kWarn);
  char ln[40];
  snprintf(ln, sizeof ln, "SDA %s · SCL %s", lineWord(v.sda), lineWord(v.scl));
  text(c, fontLabel(), col, middle_left, 8, 69, ln);  // 장치 연결 줄 아래 따로, 왼쪽 x 8
}

// 장치 한 칸 (i = 0~2)
void i2cDeviceRow(lgfx::LGFX_Sprite& c, const PageContext& ctx, const I2cView::Dev& d, int i) {
  // 칸 y 80 + 48i, 높이 44 (칸 사이 4): 마지막 칸 끝 220, 알 수 없는 주소 232, 속도 글자 261·버튼 272~와 안 겹침.
  // 칸 안 둘째 줄 y+33 (글자 y+26~40)
  const int y = 80 + i * 48;
  c.fillRoundRect(4, y, kWidth - 8, 44, 4, kTile);
  // [갱신 신호] SHT45 (ID 0x44) (사용자 2026-12-26 "장비 ID 가 앞에 나올 필요는 없어 보여"): 점 x 14, 이름 x 23 (세 줄 같게).
  // 갱신 신호는 스캔 결과가 아니라 실제 값 읽기를 따라감 (센서 값 화면과 같은 판정)
  const int sid = i2cSensor(d.addr);
  beatDot(c, ctx.beat, kI2cBeatX, y + 14, kI2cBeatR, kTile, sid);
  char nm[32];
  ui::formatI2cName(nm, sizeof nm, d.name, d.addr);
  text(c, fontLabel(), d.found ? kText : kDim, middle_left, kI2cNameX, y + 14, nm);
  // 오른쪽: 오류 중이면 종류 (사용자 2026-12-25), 아니면 스캔 응답. 가장 긴 오류 글자와 이름이 안 겹침 (test_render)
  // 값을 무시하거나 원격으로 멈춘 센서는 오류 종류 없이 스캔 응답만
  const char* f = sid >= 0 && !ctx.beat.remote[sid] && !ctx.snapshot->sensorIgnored(sid) ? ui::faultText(ctx.snapshot->sensors[sid], ctx.snapshot->fault[sid],
                                           ctx.snapshot->sen68_status, beatOf(ctx.beat, sid))
                           : nullptr;
  if (f && d.found) text(c, fontLabel(), kDanger, middle_right, kWidth - 12, y + 14, f);
  else text(c, fontLabel(), d.found ? kOk : kDanger, middle_right, kWidth - 12, y + 14, d.found ? "응답" : "응답 없음");
  // 둘째 줄: 세 센서 같게 "시리얼 …" (사용자 2026-12-26). 센서가 알려 준 이름이 기대와 다르면 붉게 "SCD40 감지, 시리얼 …"
  if (d.found) {
    char line2[80], safe[80];
    const bool odd = ui::formatI2cSerial(line2, sizeof line2, d.name, d.model, d.serial);
    ui::fontSafeText(safe, sizeof safe, line2);  // 센서가 보낸 글자 → 글꼴 밖 바이트는 '?'
    // 14로 넘치면 12 (시리얼이 잘리지 않게, 시뮬레이터와 같게), 12로도 넘치면 "…"
    c.setFont(fontLabel());
    if (c.textWidth(safe) <= kWidth - 24) {
      text(c, fontLabel(), odd ? kDanger : kDim, middle_left, 12, y + 33, safe);
    } else {
      char cut[80];
      ui::fitText(cut, sizeof cut, safe, 12, kWidth - 24);
      text(c, fontSmall(), odd ? kDanger : kDim, middle_left, 12, y + 33, cut);
    }
  } else {
    fitLine(c, kDim, 12, y + 33, "배선·전원 확인", kWidth - 24);
  }
}

// 속도 버튼과 [다시 스캔]
void i2cButtons(lgfx::LGFX_Sprite& c, const PageContext& ctx, unsigned khz) {
  // [다시 스캔]: 눌린 동안 파랑, 아래에 몇 번째·언제 (사용자 2026-12-05: 눌렀는지 모르겠음)
  ButtonStyle rescan;
  rescan.press_fill = kAccent;
  rescan.font = fontLabel();  // 14: 속도 버튼 옆 70px 칸
  // 속도 (사용자 2026-12-26 "I2C 통신 속도 설정"): 고른 것 파랑, 누르면 바로 적용·저장
  text(c, fontLabel(), kDim, middle_left, 8, 261, "통신 속도 (kHz)");
  for (int i = 0; i < ui::kI2cKhzCount; ++i) {
    char k[8];
    snprintf(k, sizeof k, "%u", static_cast<unsigned>(ui::kI2cKhzChoices[i]));
    drawButton(c, L::i2cSpeedButton(i), k, ctx.touch, selectedStyle(ui::kI2cKhzChoices[i] == khz));
  }
  drawButton(c, L::kRescan, "다시 스캔", ctx.touch, rescan);
}

// 몇 번째·언제 스캔했는지 ([다시 스캔] 아래)
void i2cScanAge(lgfx::LGFX_Sprite& c, const I2cView& v) {
  const uint32_t ago_s = (millis() - v.scan_ms) / 1000;
  char when[40];
  if (ago_s < 3) snprintf(when, sizeof when, "%lu번째 스캔 · 방금", static_cast<unsigned long>(v.scans));
  else if (ago_s < 60)
    snprintf(when, sizeof when, "%lu번째 스캔 · %lu초 전", static_cast<unsigned long>(v.scans),
             static_cast<unsigned long>(ago_s));
  else
    snprintf(when, sizeof when, "%lu번째 스캔 · %lu분 전", static_cast<unsigned long>(v.scans),
             static_cast<unsigned long>(ago_s / 60));
  text(c, fontLabel(), ago_s < 3 ? kAccent : kDim, middle_right, L::kRescan.x + L::kRescan.w, 313, when);
}

}  // namespace

void drawI2c(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "I2C 상태/설정", "메뉴", ctx.touch);
  const I2cView* v = ctx.i2c;
  const unsigned khz = v != nullptr && v->khz ? v->khz : static_cast<unsigned>(sensors::kI2cHz / 1000);
  char pins[48];
  snprintf(pins, sizeof pins, "GPIO SDA %d · SCL %d · %ukHz", PIN_I2C_SDA, PIN_I2C_SCL, khz);
  text(c, fontLabel(), kDim, middle_left, 8, 33, pins);
  if (v == nullptr || !v->driver) {
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 150, "센서 드라이버가 연결되지 않음");
  } else if (!v->done) {
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 150, "스캔 중…");
  } else {
    i2cCountLine(c, *v);
    i2cLineState(c, *v);
    for (int i = 0; i < 3; ++i) i2cDeviceRow(c, ctx, v->dev[i], i);
    if (v->n_extra > 0) {  // 이름 없는 주소도 같은 꼴 "알 수 없음 (ID 0x3C)"
      char ex[64];
      ui::formatI2cUnknown(ex, sizeof ex, v->extra, v->n_extra < 6 ? v->n_extra : 6);
      fitLine(c, kWarn, 8, 232, ex, kWidth - 16);
    }
  }
  i2cButtons(c, ctx, khz);
  if (v != nullptr && v->driver && v->scans > 0) i2cScanAge(c, *v);
}

int sensorsContentHeight() {
  ui::Snapshot s;
  Section secs[kSections];
  const int ns = buildSections(s, secs);
  int h = 0;
  for (int i = 0; i < ns; ++i) h += kSecH + secs[i].n * kRowH;
  return h + L::kSensorsPad;
}

}  // namespace screen
