// 숫자를 고치는 센서 설정: 측정 설정, 보정, 경고 기준
#include <cmath>

#include "config_offsets.h"
#include "config_tuning.h"
#include "font_text.h"
#include "menu_test_util.h"

// --- 측정 설정·화면 칩 (사용자 2026-12-27) ---------------------------------------------------------

Rect tuneShown(Menu& m, Rect r) {  // 내용 좌표 → 끌어서 보이게 한 화면 좌표
  const int y = r.y - m.scroll();
  if (y < layout::kMenuTop) drag(m, layout::kMenuTop - y);
  if (y + r.h > layout::kHeight) drag(m, layout::kHeight - (y + r.h));
  r.y -= m.scroll();
  return r;
}
Action tapTune(Menu& m, TuneRow r) { return tap(m, tuneShown(m, layout::tuneRow(static_cast<int>(r)))); }

void test_tuning_rows_cycle_and_save() {
  Menu m = at(MenuItem::Tuning);
  TEST_ASSERT_EQUAL(0, tuneChangedCount(m.tuning(), m.settings().scd41_fast));
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, tapTune(m, TuneRow::Scd41Interval).type);
  TEST_ASSERT_TRUE(m.settings().scd41_fast);  // 센서 기능과 같은 값
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, tapTune(m, TuneRow::Scd41Recover).type);
  TEST_ASSERT_FALSE(m.tuning().scd41_recover);
  const struct { TuneRow r; std::initializer_list<int> next; } rows[] = {  // 기본값 다음부터 한 바퀴
      {TuneRow::Sht45Period, {5, 10, 30, 1, 2}},
      {TuneRow::VoltSample, {200, 500, 1000, 100}},
      {TuneRow::Patrol, {300, 10, 30, 60}},
      {TuneRow::PatrolFast, {1000, 5000, 500}}};
  for (const auto& t : rows)
    for (int want : t.next) {
      TEST_ASSERT_EQUAL(ActionType::TuningChanged, tapTune(m, t.r).type);
      TEST_ASSERT_EQUAL(want, m.tuning().*tuneField(t.r));
    }
  TEST_ASSERT_EQUAL(2, tuneChangedCount(m.tuning(), m.settings().scd41_fast));
  // 고정 줄은 누름 없음
  TEST_ASSERT_EQUAL(ActionType::None, tapTune(m, TuneRow::Sen68Period).type);
  TEST_ASSERT_EQUAL(ActionType::None, tapTune(m, TuneRow::Ze07Period).type);
  TEST_ASSERT_EQUAL(30, nextChoice(TuneRow::Patrol, 17));  // 목록에 없는 값
}

void test_tuning_voltage_limits() {
  Menu m = at(MenuItem::Tuning);
  const int i5 = static_cast<int>(TuneRow::V5Low), lo = static_cast<int>(TuneRow::V33Low), hi = static_cast<int>(TuneRow::V33High);
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, tap(m, tuneShown(m, layout::tuneMinus(i5))).type);
  TEST_ASSERT_EQUAL(4590, m.tuning().v5_low_mv);
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, rep(m, tuneShown(m, layout::tunePlus(i5)), kRepeatFastAfter + 1).type);
  TEST_ASSERT_EQUAL(4640, m.tuning().v5_low_mv);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, tuneShown(m, Rect{20, layout::tuneRow(i5).y, 60, 28})).type);  // 이름은 안 눌림
  for (int k = 0; k < 100; ++k) rep(m, tuneShown(m, layout::tunePlus(lo)), kRepeatFastAfter + 1);
  for (int k = 0; k < 100; ++k) rep(m, tuneShown(m, layout::tuneMinus(hi)), kRepeatFastAfter + 1);
  TEST_ASSERT_TRUE(m.tuning().v33_low_mv + kVoltLimitStep <= m.tuning().v33_high_mv);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, tuneShown(m, layout::tuneMinus(hi))).type);  // 끝이면 저장 안 함
}

void test_tuning_matches_config() {
  cfg::Config c;  // 기본값이 양쪽 같음
  TEST_ASSERT_EQUAL(0, tuneChangedCount(cfg::tuningOf(c), c.ui.scd41_fast));
  TEST_ASSERT_TRUE(cfg::panelOf(c) == PanelChoice());
  const struct { TuneRow r; const cfg::IntChoices* k; } lists[] = {
      {TuneRow::Sht45Period, &cfg::kSht45PeriodChoices}, {TuneRow::VoltSample, &cfg::kVoltSampleChoices},
      {TuneRow::Patrol, &cfg::kPatrolChoices}, {TuneRow::PatrolFast, &cfg::kPatrolFastChoices}};
  for (const auto& l : lists) {
    const int* k = nullptr;
    TEST_ASSERT_EQUAL(l.k->n, tuneChoices(l.r, &k));
    for (int i = 0; i < l.k->n; ++i) TEST_ASSERT_EQUAL(l.k->v[i], k[i]);
  }
  Tuning t;
  t.scd41_recover = false;
  t.sht45_period_s = 30;
  t.volt_sample_ms = 500;
  t.i2c_patrol_s = 300;
  t.i2c_patrol_fast_ms = 5000;
  t.v5_low_mv = 4700;
  t.v33_low_mv = 3100;
  t.v33_high_mv = 3500;
  cfg::setTuning(c, t);
  TEST_ASSERT_FALSE(cfg::sanitize(&c));
  const Tuning b = cfg::tuningOf(c);
  TEST_ASSERT_EQUAL(8, tuneChangedCount(b, false));
  TEST_ASSERT_FALSE(b.scd41_recover);
  for (int i = 0; i < kTuneRows; ++i)
    if (int Tuning::*f = tuneField(static_cast<TuneRow>(i))) TEST_ASSERT_EQUAL(t.*f, b.*f);
}

void test_tuning_reset_only_by_hold() {
  Menu m = at(MenuItem::Tuning);
  tapTune(m, TuneRow::Scd41Interval);
  tapTune(m, TuneRow::Sht45Period);
  const Rect r = tuneShown(m, layout::kTuneReset);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, r).type);
  TEST_ASSERT_EQUAL(2, tuneChangedCount(m.tuning(), m.settings().scd41_fast));
  TEST_ASSERT_TRUE(m.isHoldButton(r.x + 5, r.y + 5));
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, hold(m, r).type);
  TEST_ASSERT_EQUAL(0, tuneChangedCount(m.tuning(), m.settings().scd41_fast));
  drag(m, 5000);
  TEST_ASSERT_FALSE(m.isHoldButton(r.x + 5, r.y + 5));  // 스크롤하면 그 자리는 다른 줄
}

void test_tuning_layout() {
  using namespace layout;
  int prev = kMenuTop;
  for (int i = 0; i < kTuneRows; ++i) {
    const Rect r = tuneRow(i);
    TEST_ASSERT_TRUE(r.y >= prev);
    prev = r.y + r.h;
    const TuneRow row = static_cast<TuneRow>(i);
    char v[24];
    formatTuneValue(v, sizeof v, Tuning(), false, row);
    const int left = tuneStepper(row) ? tuneMinus(i).x : kWidth - 12 - textWidthPx(v, 14);
    TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(tuneRowLabel(i), 14) + 6 <= left, tuneRowLabel(i));
    if (tuneStepper(row)) TEST_ASSERT_TRUE(tuneMinus(i).x + tuneMinus(i).w + textWidthPx("4.60V", 14) + 4 <= tunePlus(i).x);
  }
  for (int g = 0; g < kTuneGroupCount; ++g) TEST_ASSERT_EQUAL(tuneHeadY(g) + kMenuHeadH, tuneRow(kTuneGroupFirst[g]).y);
  TEST_ASSERT_TRUE(kTuneReset.y >= prev);
  const Rect chip[] = {kBack, panelButton(0), panelButton(1), panelButton(2), invertButton(0), invertButton(1), invertButton(2), kPanelApply};
  for (const Rect& a : chip) {
    TEST_ASSERT_TRUE(a.x + a.w <= kWidth && a.y + a.h <= kHeight);
    for (const Rect& b : chip)
      if (&a != &b) TEST_ASSERT_TRUE(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
  }
}

// --- 보정 (전압·센서 오프셋, 사용자 2026-12-27) ---------------------------------------------------

Rect offsetRowShown(Menu& m, OffsetItem it) {
  Rect r = layout::offsetRow(static_cast<int>(it));
  const int y = r.y - m.scroll();
  if (y < layout::kMenuTop) drag(m, layout::kMenuTop - y);
  if (y + r.h > layout::kHeight) drag(m, layout::kHeight - (y + r.h));
  r.y -= m.scroll();
  return r;
}
Menu offsetEditor(OffsetItem it) {
  Menu m = at(MenuItem::Offsets);
  tap(m, offsetRowShown(m, it));
  TEST_ASSERT_EQUAL(Page::OffsetEdit, m.page());
  TEST_ASSERT_EQUAL(static_cast<int>(it), m.offsetEditItem());
  return m;
}

void test_offset_rows_layout_and_open() {
  int prev = layout::kMenuTop;
  for (int i = 0; i < kOffsetItems; ++i) {
    const int g = layout::offsetGroupOfRow(i);
    const Rect r = layout::offsetRow(i);
    TEST_ASSERT_TRUE(r.y >= prev);
    if (i == layout::kOffsetGroupFirst[g]) TEST_ASSERT_EQUAL(r.y, layout::offsetHeadY(g) + layout::kMenuHeadH);
    prev = r.y + r.h;
    offsetEditor(static_cast<OffsetItem>(i));  // 모든 줄이 끌어서 보이고 눌림
  }
  TEST_ASSERT_EQUAL(prev + 4 - layout::kMenuTop, layout::kOffsetContentH);
  // 머리줄은 안 눌림, 스크롤은 끝에서 멈춤
  Menu m = at(MenuItem::Offsets);
  tap(m, Rect{4, layout::offsetHeadY(1), 200, layout::kMenuHeadH});
  TEST_ASSERT_EQUAL(Page::Offsets, m.page());
  drag(m, -5000);
  TEST_ASSERT_EQUAL(layout::kOffsetContentH - (layout::kHeight - layout::kMenuTop), m.scroll());
  drag(m, 5000);
  TEST_ASSERT_EQUAL(0, m.scroll());
}

void test_offset_edit_saves_only_on_save() {
  Menu m = offsetEditor(OffsetItem::Co);
  const int scroll = [&] { tap(m, layout::kBack); return m.scroll(); }();
  TEST_ASSERT_TRUE(scroll > 0);  // 취소하면 보던 자리로
  TEST_ASSERT_EQUAL(Page::Offsets, m.page());
  tap(m, offsetRowShown(m, OffsetItem::Co));
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kOffsetMinus).type);
  TEST_ASSERT_EQUAL_FLOAT(-0.1f, m.offsetEdit());
  TEST_ASSERT_EQUAL(0, offsetCount(m.offsets()));  // 아직 저장 안 됨
  m.replaceOffsets(Offsets());                      // 바깥에서 설정이 바뀌어도 편집 값은 그대로
  TEST_ASSERT_EQUAL_FLOAT(-0.1f, m.offsetEdit());
  TEST_ASSERT_EQUAL(ActionType::OffsetsChanged, tap(m, layout::kThrSave).type);
  TEST_ASSERT_EQUAL(Page::Offsets, m.page());
  TEST_ASSERT_EQUAL(scroll, m.scroll());
  TEST_ASSERT_EQUAL_FLOAT(-0.1f, m.offsets().v[static_cast<int>(OffsetItem::Co)]);
  TEST_ASSERT_EQUAL(1, offsetCount(m.offsets()));
  // [0으로]도 [저장]해야 적용
  tap(m, offsetRowShown(m, OffsetItem::Co));
  tap(m, layout::kThrDefault);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, m.offsetEdit());
  TEST_ASSERT_EQUAL(1, offsetCount(m.offsets()));
  tap(m, layout::kThrSave);
  TEST_ASSERT_EQUAL(0, offsetCount(m.offsets()));
  // 화면 꺼짐·메인 복귀 시간: 버림
  for (int how = 0; how < 2; ++how) {
    Menu n = offsetEditor(OffsetItem::V5);
    tap(n, layout::kOffsetPlus);
    if (how == 0) n.onScreenOff();
    else n.tick(3600000u, false);
    TEST_ASSERT_EQUAL(Page::Main, n.page());
    TEST_ASSERT_EQUAL(0, offsetCount(n.offsets()));
  }
}

void test_offset_steps_and_limits() {
  const float step[kOffsetItems] = {1, 1, 0.1f, 0.5f, 1, 0.1f, 0.5f, 1, 10, 0.1f, 0.5f, 0.1f};
  const float limit[kOffsetItems] = {500, 500, 10, 20, 50, 10, 20, 100, 500, 10, 20, 10};
  for (int i = 0; i < kOffsetItems; ++i) {
    Menu m = offsetEditor(static_cast<OffsetItem>(i));
    tap(m, layout::kOffsetPlus);
    TEST_ASSERT_EQUAL_FLOAT(step[i], m.offsetEdit());
    rep(m, layout::kOffsetPlus, kRepeatFastAfter + 1);  // 누르고 있으면 10칸씩 (전압 10mV)
    TEST_ASSERT_EQUAL_FLOAT(11 * step[i], m.offsetEdit());
    for (int k = 0; k < 200; ++k) rep(m, layout::kOffsetPlus, kRepeatFastAfter + 1);
    TEST_ASSERT_EQUAL_FLOAT(limit[i], m.offsetEdit());
    for (int k = 0; k < 200; ++k) rep(m, layout::kOffsetMinus, kRepeatFastAfter + 1);
    TEST_ASSERT_EQUAL_FLOAT(-limit[i], m.offsetEdit());
  }
  // 0.1씩 오가도 정확히 0으로 돌아옴 (개수에 안 남음)
  float v = 0;
  for (int k = 0; k < 37; ++k) v = stepOffset(static_cast<int>(OffsetItem::Sht45Temp), v, 1, 1);
  for (int k = 0; k < 37; ++k) v = stepOffset(static_cast<int>(OffsetItem::Sht45Temp), v, -1, 1);
  TEST_ASSERT_TRUE(v == 0.0f && !std::signbit(v));
}

void test_offset_applied_value() {
  const auto f = [](OffsetItem it, float raw, float off) { return offsetApplied(static_cast<int>(it), raw, off); };
  TEST_ASSERT_FLOAT_WITHIN(0.0005f, 3.191f, f(OffsetItem::V33, 3.310f, -119));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -1.5f, f(OffsetItem::Sht45Temp, 0.5f, -2.0f));
  TEST_ASSERT_EQUAL_FLOAT(100.0f, f(OffsetItem::Scd41Rh, 95.0f, 20.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, f(OffsetItem::Pm, 3.0f, -5.0f));
  TEST_ASSERT_TRUE(std::isnan(f(OffsetItem::Co2, NAN, 50)));
}

// 저장 필드와 짝: 화면의 범위 끝 값이 저장 범위 안이고(sanitize가 안 고침) 다시 읽으면 같음
void test_offset_config_round_trip() {
  for (int i = 0; i < kOffsetItems; ++i)
    for (float v : {offsetInfo(i).limit, -offsetInfo(i).limit, offsetInfo(i).step}) {
      Offsets o;
      o.v[i] = v;
      cfg::Config c;
      cfg::setOffsets(c, o);
      TEST_ASSERT_FALSE(cfg::sanitize(&c));
      const Offsets back = cfg::offsetsOf(c);
      for (int k = 0; k < kOffsetItems; ++k) TEST_ASSERT_EQUAL_FLOAT_MESSAGE(k == i ? v : 0.0f, back.v[k], offsetInfo(i).title);
    }
}

void test_offset_layout_fits() {
  using namespace layout;
  const Rect all[] = {kBack, kOffsetValues, kOffsetMinus, kOffsetPlus, kThrDefault, kThrSave};
  for (const Rect& a : all) {
    TEST_ASSERT_TRUE(a.x >= 0 && a.x + a.w <= kWidth && a.y + a.h <= kHeight);
    for (const Rect& b : all)
      if (&a != &b) TEST_ASSERT_TRUE(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
  }
  for (int i = 0; i < kOffsetItems; ++i) {
    const OffsetInfo& o = offsetInfo(i);
    // 제목(16, 가운데)이 [< 취소](14, x 5~)와 안 겹침, 안내는 화면 안, 목록 이름과 가장 긴 값이 안 겹침
    TEST_ASSERT_TRUE_MESSAGE(kWidth / 2 - textWidthPx(o.title, 16) / 2 >= 5 + textWidthPx("< 취소", 14) + 4, o.title);
    for (const char* n : o.note)
      if (n != nullptr) TEST_ASSERT_TRUE_MESSAGE(textWidthPx(n, 14) <= kWidth - 8, n);
    TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(o.label, 14) + 8 <= kWidth - 12 - textWidthPx("+10.0 ug/m³ >", 14), o.label);
  }
}

// --- 경고 기준 표·편집 (REQ-UI-10·12·11·08) -----------------------------------------------

Menu editRow(int row_index) {
  Menu m = at(MenuItem::Thresholds);
  tap(m, layout::thresholdRow(row_index));
  return m;
}

void test_threshold_rows_follow_table_order() {
  TEST_ASSERT_EQUAL(kTemp, thresholdRowItem(0));
  TEST_ASSERT_EQUAL(kPm25, thresholdRowItem(3));
  TEST_ASSERT_EQUAL(kCo2, thresholdRowItem(6));
  TEST_ASSERT_EQUAL(kHcho, thresholdRowItem(9));
  Menu m = editRow(6);
  TEST_ASSERT_EQUAL(Page::ThrEdit, m.page());
  TEST_ASSERT_EQUAL(kCo2, m.thresholdEditItem());
  const Rect last = layout::thresholdRow(kThresholdRows - 1);
  TEST_ASSERT_TRUE(last.y + last.h <= layout::kHeight);
}

// 경고 기준 표 (DEC-UI-38): 머리줄 아래부터 줄, 값 열 두 개가 화면 안, 범위 값 최대 10글자(14px 글꼴 70px)가 들어감
void test_threshold_table_columns_fit() {
  TEST_ASSERT_TRUE(layout::thresholdRow(0).y >= layout::kThrHeadY + layout::kThrHeadH);
  TEST_ASSERT_TRUE(layout::kThrColWarnX + layout::kThrValueColW / 2 <= layout::kThrColDangerX - layout::kThrValueColW / 2);
  TEST_ASSERT_TRUE(layout::kThrColDangerX + layout::kThrValueColW / 2 <= layout::kWidth);
  TEST_ASSERT_TRUE(layout::kThrColWarnX - layout::kThrValueColW / 2 >= layout::kThrColUnitX + 35);  // 단위 "ug/m³" 35px
  TEST_ASSERT_TRUE(layout::kThrValueColW >= 10 * 7);  // "4950~5000*"
}

void test_threshold_edit_adjust_and_save() {
  Menu m = editRow(6);  // CO2 초과 1000 / 2000, 한 칸 50
  tap(m, layout::kThrPlus);
  TEST_ASSERT_EQUAL_FLOAT(1050, m.thresholdEdit().warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(1000, m.settings().thr[kCo2].warn[0]);  // 저장 전에는 그대로
  tap(m, layout::thresholdBox(2, false));  // 위험 상자 선택
  rep(m, layout::kThrMinus, 16);           // 10칸씩: 2000 → 1500
  TEST_ASSERT_EQUAL_FLOAT(1500, m.thresholdEdit().danger[0]);
  Action a = tap(m, layout::kThrSave);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, a.type);
  TEST_ASSERT_EQUAL(Page::Thresholds, m.page());
  TEST_ASSERT_EQUAL_FLOAT(1050, m.settings().thr[kCo2].warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(1500, m.settings().thr[kCo2].danger[0]);
}

void test_threshold_save_rejects_looser_danger() {
  Menu m = editRow(6);
  tap(m, layout::thresholdBox(2, false));
  for (int i = 0; i < 25; ++i) tap(m, layout::kThrMinus);  // 위험 2000 → 750 (경고 1000보다 낮음)
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kThrSave).type);
  TEST_ASSERT_EQUAL(Page::ThrEdit, m.page());
  TEST_ASSERT_EQUAL(ThresholdError::DangerLooser, m.thresholdEditError());
  tap(m, layout::kThrPlus);  // 값을 바꾸면 오류 표시 지움
  TEST_ASSERT_EQUAL(ThresholdError::None, m.thresholdEditError());
  tap(m, layout::kThrDefault);
  TEST_ASSERT_TRUE(sameThreshold(defaultThreshold(kCo2), m.thresholdEdit()));
  tap(m, layout::kBack);  // 취소 → 표로, 저장 안 됨
  TEST_ASSERT_EQUAL(Page::Thresholds, m.page());
  TEST_ASSERT_TRUE(sameThreshold(defaultThreshold(kCo2), m.settings().thr[kCo2]));
}

void test_threshold_condition_change_moves_values() {
  Menu m = editRow(0);  // 온도 범위 외 18~28 / 16~32
  TEST_ASSERT_EQUAL(Cond::Out, m.thresholdEdit().cond);
  tap(m, layout::thresholdBox(1, true));  // 경고 위
  tap(m, layout::kThrMinus);
  TEST_ASSERT_EQUAL_FLOAT(27, m.thresholdEdit().warn[1]);
  tap(m, layout::condButton(static_cast<int>(Cond::Over)));  // 범위 → 하나: 위 값을 씀
  TEST_ASSERT_EQUAL(Cond::Over, m.thresholdEdit().cond);
  TEST_ASSERT_EQUAL_FLOAT(27, m.thresholdEdit().warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(32, m.thresholdEdit().danger[0]);
  TEST_ASSERT_EQUAL(0, m.thresholdEditBox());
  tap(m, layout::condButton(static_cast<int>(Cond::In)));  // 하나 → 범위: 기본값이 범위면 기본값
  TEST_ASSERT_EQUAL_FLOAT(18, m.thresholdEdit().warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(28, m.thresholdEdit().warn[1]);
  // 범위 내: 위험(16~32)이 경고(18~28) 안에 있지 않음 → 저장 안 됨
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kThrSave).type);
  TEST_ASSERT_EQUAL(ThresholdError::DangerLooser, m.thresholdEditError());
}

void test_threshold_value_clamps_to_spec() {
  Menu m = editRow(1);  // 습도 0~100
  tap(m, layout::thresholdBox(3, true));  // 위험 위 80
  rep(m, layout::kThrPlus, 20);           // +10씩
  rep(m, layout::kThrPlus, 20);
  rep(m, layout::kThrPlus, 20);
  TEST_ASSERT_EQUAL_FLOAT(100, m.thresholdEdit().danger[1]);
}

void test_validate_threshold_rules() {
  TEST_ASSERT_EQUAL(ThresholdError::None, validateThreshold(kCo2, defaultThreshold(kCo2)));
  for (int i = 0; i < kItemCount; ++i)
    TEST_ASSERT_EQUAL(ThresholdError::None, validateThreshold(i, defaultThreshold(i)));
  TEST_ASSERT_EQUAL(ThresholdError::DangerLooser,
                    validateThreshold(kCo2, Threshold{Cond::Over, {1000, 0}, {900, 0}}));
  TEST_ASSERT_EQUAL(ThresholdError::None, validateThreshold(kCo, Threshold{Cond::Under, {10, 0}, {5, 0}}));
  TEST_ASSERT_EQUAL(ThresholdError::LowAboveHigh, validateThreshold(kRh, Threshold{Cond::Out, {70, 30}, {20, 80}}));
  TEST_ASSERT_EQUAL(ThresholdError::OutOfRange, validateThreshold(kCo2, Threshold{Cond::Over, {100, 0}, {2000, 0}}));
  TEST_ASSERT_EQUAL(ThresholdError::OutOfRange, validateThreshold(kCo2, Threshold{Cond::Over, {NAN, 0}, {2000, 0}}));
  TEST_ASSERT_EQUAL(ThresholdError::None, validateThreshold(kTemp, Threshold{Cond::In, {18, 28}, {20, 26}}));
  Cond c;
  TEST_ASSERT_TRUE(condFromKey("in", &c));
  TEST_ASSERT_EQUAL(Cond::In, c);
  TEST_ASSERT_FALSE(condFromKey("between", &c));
  TEST_ASSERT_EQUAL_STRING("범위 외", condLabel(Cond::Out));
  TEST_ASSERT_EQUAL_STRING("독일 연방환경청(UBA)", thresholdSource(kCo2, true));
}

void runAdjustPageTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_tuning_rows_cycle_and_save);
  RUN_TEST(test_tuning_voltage_limits);
  RUN_TEST(test_tuning_matches_config);
  RUN_TEST(test_tuning_reset_only_by_hold);
  RUN_TEST(test_tuning_layout);
  RUN_TEST(test_offset_rows_layout_and_open);
  RUN_TEST(test_offset_edit_saves_only_on_save);
  RUN_TEST(test_offset_steps_and_limits);
  RUN_TEST(test_offset_applied_value);
  RUN_TEST(test_offset_config_round_trip);
  RUN_TEST(test_offset_layout_fits);
  RUN_TEST(test_threshold_rows_follow_table_order);
  RUN_TEST(test_threshold_table_columns_fit);
  RUN_TEST(test_threshold_edit_adjust_and_save);
  RUN_TEST(test_threshold_save_rejects_looser_danger);
  RUN_TEST(test_threshold_condition_change_moves_values);
  RUN_TEST(test_threshold_value_clamps_to_spec);
  RUN_TEST(test_validate_threshold_rules);
}
