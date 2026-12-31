// 등급, 경고·위험 판정, 경고 기준 글자
#include <cmath>
#include <initializer_list>

#include "alert.h"
#include "settings_model.h"
#include "ui_logic.h"
#include "ui_test_util.h"

// --- 등급 ------------------------------------------------------------------

void test_pm25_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(0.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(15.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(15.4f));      // 반올림 15
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm25(15.5f));  // 반올림 16
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm25(35.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm25(36.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm25(75.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradePm25(76.0f));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradePm25(NAN));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradePm25(-1.0f));
}

void test_pm10_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradePm10(30.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm10(31.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm10(80.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm10(150.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradePm10(151.0f));
}

void test_co2_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradeCo2(420.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradeCo2(1000.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradeCo2(1001.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradeCo2(2001.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradeCo2(5001.0f));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradeCo2(NAN));
}

void test_grade_labels_and_colors_distinct() {
  TEST_ASSERT_EQUAL_STRING("좋음", gradeLabel(Grade::Good));
  TEST_ASSERT_EQUAL_STRING("매우나쁨", gradeLabel(Grade::VeryBad));
  TEST_ASSERT_EQUAL_STRING("--", gradeLabel(Grade::Unknown));
  const Grade all[] = {Grade::Unknown, Grade::Good, Grade::Moderate, Grade::Bad, Grade::VeryBad};
  for (int i = 0; i < 5; ++i)
    for (int j = i + 1; j < 5; ++j) TEST_ASSERT_NOT_EQUAL(gradeColor565(all[i]), gradeColor565(all[j]));
}

// --- 경고·위험 (UI_DESIGN §4, 히스테리시스 2%) -------------------------------

void test_alert_over_levels_and_hysteresis() {
  LevelTracker t;
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 1000));  // 1000 '초과'가 경고
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 1001));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 990));     // 980 넘으면 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 980));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kCo2, 2500));  // 오를 때는 바로
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kCo2, 1980));  // 위험 2000 - 40 = 1960 넘으면 유지
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 1500));
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 500));   // 한 번에 정상까지
}

void test_alert_danger_drops_straight_to_normal() {
  LevelTracker t;
  t.update(kPm25, 90);
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kPm25, 10));
  t.update(kPm25, 90);
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kPm25, 49.5f));  // 경고 50의 2% 안 → 경고에 머묾
}

void test_alert_range_out_both_sides() {
  LevelTracker t;
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kTemp, 23));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 17.9f));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 18.2f));    // 18 + 0.36 미만이면 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kTemp, 18.5f));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kTemp, 33));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 30));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kRh, 15));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kRh, 20.2f));    // 20 + 0.4 미만
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kRh, 25));
}

void test_alert_under_and_in_conditions() {
  const Threshold under = {Cond::Under, {10, 0}, {5, 0}};
  TEST_ASSERT_EQUAL(kLevelNormal, rawLevel(under, 10));
  TEST_ASSERT_EQUAL(kLevelWarn, rawLevel(under, 9));
  TEST_ASSERT_EQUAL(kLevelDanger, rawLevel(under, 4));
  const Threshold in = {Cond::In, {40, 60}, {45, 55}};
  TEST_ASSERT_EQUAL(kLevelNormal, rawLevel(in, 30));
  TEST_ASSERT_EQUAL(kLevelWarn, rawLevel(in, 42));
  TEST_ASSERT_EQUAL(kLevelDanger, rawLevel(in, 50));
  LevelTracker t;
  t.update(0, 9, under);
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(0, 10.1f, under));  // 10 + 0.2 미만 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(0, 10.3f, under));
}

void test_alert_nan_resets_and_defaults_sane() {
  LevelTracker t;
  t.update(kCo, 30);
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo, NAN));
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo, 9.9f));
  for (int i = 0; i < kItemCount; ++i) {
    const Threshold& th = defaultThreshold(i);
    if (th.cond == Cond::Over) TEST_ASSERT_TRUE(th.danger[0] >= th.warn[0]);
    if (th.cond == Cond::Out) TEST_ASSERT_TRUE(th.danger[0] <= th.warn[0] && th.danger[1] >= th.warn[1]);
    TEST_ASSERT_NOT_NULL(itemInfo(i).label);
  }
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kItemCount, 1e9f));  // 범위 밖 항목
}

// --- 경고 기준 글자 (C4: screens.cpp → alert) -------------------------------------------------

void test_threshold_text_and_same_values() {
  char b[24];
  formatThresholdValues(b, sizeof b, defaultThreshold(kCo2), false, 0);
  TEST_ASSERT_EQUAL_STRING("1000", b);
  formatThresholdValues(b, sizeof b, defaultThreshold(kTemp), false, 0);
  TEST_ASSERT_EQUAL_STRING("18~28", b);
  formatThresholdValues(b, sizeof b, defaultThreshold(kTemp), true, 1);
  TEST_ASSERT_EQUAL_STRING("16.0~32.0", b);

  Threshold t = defaultThreshold(kCo2);
  TEST_ASSERT_TRUE(sameThresholdValues(t, defaultThreshold(kCo2), false));
  t.warn[1] = 123;  // 초과 조건은 [1]을 안 씀
  TEST_ASSERT_TRUE(sameThresholdValues(t, defaultThreshold(kCo2), false));
  t.danger[0] = 2500;
  TEST_ASSERT_TRUE(sameThresholdValues(t, defaultThreshold(kCo2), false));
  TEST_ASSERT_FALSE(sameThresholdValues(t, defaultThreshold(kCo2), true));
  t = defaultThreshold(kCo2);
  t.cond = Cond::Under;
  TEST_ASSERT_FALSE(sameThresholdValues(t, defaultThreshold(kCo2), false));

  TEST_ASSERT_EQUAL(0, thresholdDecimals(18));
  TEST_ASSERT_EQUAL(1, thresholdDecimals(18.5f));
  TEST_ASSERT_EQUAL(1, thresholdDecimals(-2.5f));
  TEST_ASSERT_EQUAL(0, thresholdDecimals(0.04f));  // 0.05 이하는 정수로
  TEST_ASSERT_EQUAL(1, thresholdDecimals(0.06f));
}

// 경고 기준 편집 화면의 근거 기관 줄: 14px로 x 10~230 (220px) 안 (DEC-UI-41, 12px로 줄이지 않음)
void test_threshold_source_fits_14px() {
  for (int k = 0; k < kItemCount; ++k)
    for (int d = 0; d < 2; ++d) {
      const char* src = thresholdSource(k, d == 1);
      if (textWidthPx(src, 14) > 220) TEST_FAIL_MESSAGE(src);
    }
}

void runAlertTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_pm25_grade_boundaries);
  RUN_TEST(test_pm10_grade_boundaries);
  RUN_TEST(test_co2_grade_boundaries);
  RUN_TEST(test_grade_labels_and_colors_distinct);
  RUN_TEST(test_alert_over_levels_and_hysteresis);
  RUN_TEST(test_alert_danger_drops_straight_to_normal);
  RUN_TEST(test_alert_range_out_both_sides);
  RUN_TEST(test_alert_under_and_in_conditions);
  RUN_TEST(test_alert_nan_resets_and_defaults_sane);
  RUN_TEST(test_threshold_text_and_same_values);
  RUN_TEST(test_threshold_source_fits_14px);
}
