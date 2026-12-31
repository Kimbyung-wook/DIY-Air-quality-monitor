// 그래프 축·눈금
#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "graph_scale.h"
#include "ui_logic.h"
#include "ui_test_util.h"

// --- 그래프 축 (C4: screens.cpp → ui::graphScale, REQ-UI-20, DEC-UI-31) ---------------------------

static bool isNiceStep(float step) {
  const float mag = powf(10.0f, floorf(log10f(step) + 1e-6f));
  const float f = step / mag;
  return fabsf(f - 1) < 1e-3f || fabsf(f - 2) < 1e-3f || fabsf(f - 2.5f) < 1e-3f || fabsf(f - 5) < 1e-3f ||
         fabsf(f - 10) < 1e-3f;
}

void test_graph_scale_co2_with_warning_line() {
  const float warn[1] = {1000};
  const GraphScale g = graphScale(400, 800, warn, 1, 100, false);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 200, g.lo);   // 370 → 200 (눈금에 맞춤)
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 1200, g.hi);  // 1030 → 1200
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 200, g.step);
  TEST_ASSERT_EQUAL(0, g.decimals);
}

void test_graph_scale_temperature_range_marks_and_2_5_step() {
  const float warn[2] = {18, 28};  // 온도 기본 범위 외 기준
  const GraphScale g = graphScale(21.0f, 21.4f, warn, 2, 1.0f, true);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2.5f, g.step);  // (28.5−17.5)/5 = 2.2 → 2.5
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 17.5f, g.lo);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 30.0f, g.hi);
  TEST_ASSERT_EQUAL(1, g.decimals);               // 2.5는 정수가 아님
}

void test_graph_scale_min_span_centers_flat_data() {
  // 값이 거의 같으면 최소 폭 1을 가운데 기준으로: 20.7~21.7 → 여유 → 20.65~21.75, 간격 0.25
  const GraphScale g = graphScale(21.0f, 21.4f, nullptr, 0, 1.0f, true);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.25f, g.step);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 20.5f, g.lo);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 21.75f, g.hi);
  TEST_ASSERT_EQUAL(1, g.decimals);
  // 완전히 같은 값 하나도 폭이 생김
  const GraphScale one = graphScale(5, 5, nullptr, 0, 10, false);
  TEST_ASSERT_TRUE(one.hi - one.lo >= 10);
  TEST_ASSERT_TRUE(one.lo <= 5 && one.hi >= 5);
}

void test_graph_scale_clamps_at_zero_except_temperature() {
  const GraphScale pm = graphScale(0, 2, nullptr, 0, 10, false);  // −4.5~6.5 → 0~6.5
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0, pm.lo);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2, pm.step);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 8, pm.hi);
  TEST_ASSERT_EQUAL(0, pm.decimals);
  const GraphScale t = graphScale(-5, -3, nullptr, 0, 1, true);  // 영하 온도는 그대로
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.5f, t.step);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, -5.5f, t.lo);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, -2.5f, t.hi);
}

void test_graph_scale_invariants_over_many_ranges() {
  // 데이터·경고선을 포함하고, 끝이 눈금 배수이고, 1·2·2.5·5 × 10^n 간격으로 4~6칸 안팎
  const float los[] = {0, 0.3f, 12, 400, 415, 950, -12, 21.1f, 0.01f, 35000};
  const float spans[] = {0, 0.05f, 1, 3.7f, 55, 600, 4000};
  const float mins[] = {1, 5, 10, 20, 100};
  int cases = 0;
  for (float lo : los)
    for (float sp : spans)
      for (float ms : mins) {
        const float hi = lo + sp;
        const bool neg = lo < 0;
        const float warn[1] = {lo + sp * 0.5f + 7};
        const GraphScale g = graphScale(lo, hi, warn, 1, ms, neg);
        TEST_ASSERT_TRUE(g.step > 0);
        TEST_ASSERT_TRUE(isNiceStep(g.step));
        TEST_ASSERT_TRUE(g.lo <= lo + 1e-3f * fabsf(lo) + 1e-4f);
        TEST_ASSERT_TRUE(g.hi >= hi - 1e-3f * fabsf(hi) - 1e-4f);
        TEST_ASSERT_TRUE(g.hi >= warn[0] - 1e-3f * fabsf(warn[0]));
        TEST_ASSERT_TRUE(g.hi - g.lo >= ms * 0.999f || (!neg && g.lo == 0));  // 0에서 자르면 폭이 줄 수 있음
        if (!neg) TEST_ASSERT_TRUE(g.lo >= 0);
        const float divs = (g.hi - g.lo) / g.step;
        TEST_ASSERT_FLOAT_WITHIN(1e-2f, roundf(divs), divs);  // 끝이 눈금에 맞음
        TEST_ASSERT_TRUE(divs >= 3 - 1e-3f && divs <= 12 + 1e-3f);
        TEST_ASSERT_FLOAT_WITHIN(1e-2f, roundf(g.lo / g.step), g.lo / g.step);
        TEST_ASSERT_EQUAL(fmodf(g.step, 1.0f) != 0 || g.step < 1 ? 1 : 0, g.decimals);
        ++cases;
      }
  TEST_ASSERT_EQUAL(350, cases);
}

// 시간 눈금은 시각에 붙음 (DEC-UI-43): 간격(점)·단위·'몇 전' 글자. 점 단위로 멈추면 소수 한 자리
void test_graph_time_axis_labels() {
  TEST_ASSERT_EQUAL(12, graphTickPoints(0));  // 10초 점 × 12 = 2분
  TEST_ASSERT_EQUAL(15, graphTickPoints(1));  // 15분
  TEST_ASSERT_EQUAL(36, graphTickPoints(2));  // 10분 점 × 36 = 6시간
  TEST_ASSERT_EQUAL(12, graphTickPoints(4));  // 범위 밖
  TEST_ASSERT_EQUAL(12, graphTickPoints(9));  // 범위 밖은 10분
  TEST_ASSERT_EQUAL_STRING("", graphTimeUnit(0));  // HH:MM (사용자 2026-12-06)
  TEST_ASSERT_EQUAL_STRING("", graphTimeUnit(1));
  TEST_ASSERT_EQUAL(2, graphTickLabelEvery(0));  // 10분: 글자 4분마다
  TEST_ASSERT_EQUAL(1, graphTickLabelEvery(1));
  TEST_ASSERT_EQUAL_STRING("시간", graphTimeUnit(2));
  TEST_ASSERT_EQUAL_STRING("", graphTimeUnit(4));  // 범위 밖 = 10분
  char b[16];
  const struct { int p, d; const char* s; } cases[] = {
      // 10분·1시간 그래프는 "-HH:MM" 두 자리, 분은 반올림 (사용자 2026-12-06). 0은 "지금"
      {0, 0, "지금"}, {0, 12, "-00:02"}, {0, 48, "-00:08"}, {0, 30, "-00:05"}, {0, 7, "-00:01"}, {1, 15, "-00:15"},
      {1, 7, "-00:07"}, {1, 180, "-03:00"}, {1, 45, "-00:45"}, {1, 60, "-01:00"}, {1, 345, "-05:45"},
      {1, 359, "-05:59"}, {0, 354, "-00:59"}, {0, 359, "-01:00"}, {0, 360, "-01:00"}, {0, 370, "-01:02"},
      // 24시간("시간")은 그대로. 범위 밖(4)은 10분 그래프로
      {2, 36, "-6"}, {2, 7, "-1.2"}, {2, 288, "-48"}, {2, -3, "지금"}, {4, 12, "-00:02"},
  };
  for (const auto& c : cases) {
    graphAgoLabel(b, sizeof b, c.p, c.d);
    TEST_ASSERT_EQUAL_STRING(c.s, b);
  }
  TEST_ASSERT_EQUAL_STRING("모으는 중 (10초에 한 점)", graphWaitText(0));
  TEST_ASSERT_EQUAL_STRING("모으는 중 (10분에 한 점)", graphWaitText(2));
  TEST_ASSERT_EQUAL_STRING("모으는 중 (10초에 한 점)", graphWaitText(4));
  TEST_ASSERT_EQUAL_STRING("모으는 중 (10초에 한 점)", graphWaitText(-1));
  // 전압 그래프 1분 (점 1초)·10분·1시간
  TEST_ASSERT_EQUAL(kSpan1m, voltSpan(0));
  TEST_ASSERT_EQUAL(0, voltSpan(1));
  TEST_ASSERT_EQUAL(1, voltSpan(2));
  TEST_ASSERT_EQUAL(10, graphTickPoints(kSpan1m));
  TEST_ASSERT_EQUAL_STRING("초", graphTimeUnit(kSpan1m));
  TEST_ASSERT_EQUAL_STRING("모으는 중 (1초에 한 점)", graphWaitText(kSpan1m));
  graphAgoLabel(b, sizeof b, kSpan1m, 37);
  TEST_ASSERT_EQUAL_STRING("-37", b);
}

// 전압 세로축: 데이터를 담고 최소 폭 0.1V, 눈금은 소수 2자리로 딱 떨어짐, 7칸 안쪽
void test_volt_scale() {
  GraphScale g = voltScale(4.690f, 4.715f);  // 25mV 변화가 축의 1/6 넘게 보임
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.02f, g.step);
  TEST_ASSERT_TRUE(g.hi - g.lo <= 0.15f);
  for (float lo = 0.0f; lo < 6.5f; lo += 0.137f)
    for (float sp : {0.0f, 0.005f, 0.05f, 0.099f, 0.12f, 0.3f, 0.8f, 2.0f, 4.0f}) {
      g = voltScale(lo, lo + sp);
      TEST_ASSERT_EQUAL(2, g.decimals);
      TEST_ASSERT_TRUE(g.lo >= 0 && g.lo <= lo + 1e-3f && g.hi >= lo + sp - 1e-3f);
      TEST_ASSERT_TRUE(g.hi - g.lo >= 0.0999f || g.lo == 0);
      const float n = (g.hi - g.lo) / g.step, cent = g.step * 100;
      TEST_ASSERT_FLOAT_WITHIN(0.02f, roundf(n), n);
      TEST_ASSERT_FLOAT_WITHIN(1e-3f, roundf(cent), cent);
      TEST_ASSERT_TRUE(n <= 7.02f);
    }
}

void runGraphScaleTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_graph_scale_co2_with_warning_line);
  RUN_TEST(test_graph_scale_temperature_range_marks_and_2_5_step);
  RUN_TEST(test_graph_scale_min_span_centers_flat_data);
  RUN_TEST(test_graph_scale_clamps_at_zero_except_temperature);
  RUN_TEST(test_graph_scale_invariants_over_many_ranges);
  RUN_TEST(test_graph_time_axis_labels);
  RUN_TEST(test_volt_scale);
}
