// lib/clock_drift: 시계 밀림 학습 (사용자 2026-12-28 "자동 자체 보정")
// 흉내: 실제 시각 t, 단조 시계는 (1 + ppm) 속도로 감. 허브는 약 1시간마다 정수 초(내림)를 보내고, 기기는 지연(0~600ms) 뒤에 받음
#include <math.h>
#include <stdio.h>
#include <unity.h>

#include "clock_drift.h"

using namespace drift;

void setUp() {}
void tearDown() {}

namespace {
uint32_t g_rng = 12345;
double rnd() {  // 0~1
  g_rng = g_rng * 1103515245u + 12345u;
  return ((g_rng >> 8) & 0xFFFFFF) / 16777216.0;
}

struct Sim {
  Learner L;
  double t = 1.8e9;     // 실제 시각 (UTC 초)
  double mono = 0;      // 단조 시계 (부팅마다 0부터)
  double ppm = -12.8;   // 진동자 오차
  double hub_jump = 0;  // 허브 시계가 갑자기 어긋난 양
  int changes = 0;

  void advance(double dt) {  // 실제 시간 dt 동안
    t += dt;
    mono += dt * (1 + ppm * 1e-6);
  }
  void hubSample(double max_lat = 0.6) {
    const double ref = floor(t + hub_jump);  // 허브 os.time()
    const double lat = rnd() * max_lat;
    advance(lat);
    if (L.add(Source::Hub, mono, ref, kHubPrecisionS)) ++changes;
  }
  // hours 동안 1시간(± 몇 분)마다 표본
  void run(double hours, double max_lat = 0.6) {
    const double end = t + hours * 3600;
    while (t < end) {
      advance(3600 + (rnd() - 0.5) * 120);
      hubSample(max_lat);
    }
  }
  void reboot() {
    advance(30);
    mono = 0.5;
  }
};
}  // namespace

void test_short_span_not_learned() {
  Sim s;
  s.run(5);
  TEST_ASSERT_FALSE(s.L.close());
  TEST_ASSERT_FALSE(s.L.learned().valid);
}

void test_learns_from_one_second_samples() {
  Sim s;
  s.run(49);  // 48시간 지나면 스스로 배움
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(2.0, -12.8, s.L.learned().ppm);
  s.run(24 * 6);
  TEST_ASSERT_FLOAT_WITHIN(1.0, -12.8, s.L.learned().ppm);
  TEST_ASSERT_TRUE(s.L.learned().learned_h > 140);
}

void test_big_latency_jitter_still_converges() {
  Sim s;
  s.ppm = 23.0;
  s.run(24 * 8, 1.5);  // 지연 0~1.5초
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(2.0, 23.0, s.L.learned().ppm);
}

void test_reboot_splits_segments() {
  Sim s;
  for (int i = 0; i < 6; ++i) {  // 20시간마다 재부팅: 구간마다 따로 배움 (불확도 5ppm 안이면)
    s.run(20);
    s.reboot();
  }
  s.run(20);
  s.L.close();
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(3.0, -12.8, s.L.learned().ppm);
}

void test_short_boots_never_learn() {
  Sim s;
  for (int i = 0; i < 20; ++i) {
    s.run(4);
    s.reboot();
  }
  TEST_ASSERT_FALSE(s.L.learned().valid);
}

void test_hub_time_jump_is_cut_out() {
  Sim s;
  s.run(30);
  s.hub_jump = 40;  // 허브 시계가 40초 뜀
  s.run(30);
  s.hub_jump = 20;  // 다시 20초 뒤로
  s.run(60);
  s.L.close();
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(2.5, -12.8, s.L.learned().ppm);
}

void test_out_of_range_rejected() {
  Sim s;
  s.ppm = 180;  // 진동자로 있을 수 없는 값 (출처 문제)
  s.run(24 * 4);
  s.L.close();
  TEST_ASSERT_FALSE(s.L.learned().valid);
}

void test_source_change_starts_new_segment() {
  Sim s;
  s.run(10);
  // 다른 출처 (나중 NTP): 앞 허브 구간은 10시간에서 닫힘 → 불확도가 커서 안 배움, 섞이지 않음
  s.advance(3600);
  s.L.add(Source::Ntp, s.mono, s.t, 0.05);
  TEST_ASSERT_TRUE(s.L.segment().src == Source::Ntp);
  TEST_ASSERT_EQUAL(1, s.L.segment().n);
}

void test_slow_temperature_change_is_followed() {
  Sim s;
  s.ppm = -10;
  s.run(24 * 6);
  TEST_ASSERT_FLOAT_WITHIN(1.5, -10, s.L.learned().ppm);
  // 계절이 바뀌어 천천히 −16ppm으로 (20일)
  for (int d = 0; d < 20; ++d) {
    s.ppm = -10 - 6.0 * (d + 1) / 20;
    s.run(24);
  }
  s.run(24 * 10);
  TEST_ASSERT_FLOAT_WITHIN(1.5, -16, s.L.learned().ppm);
}

void test_saved_value_mixes_slowly() {
  Learner L;
  Learned old;
  old.valid = true;
  old.ppm = -5;
  old.weight = static_cast<float>(kMaxWeight);
  L.begin(old);
  Sim s;
  s.L = L;
  s.run(49);  // 한 구간 (σ 약 1ppm) → 옛 값 쪽으로 많이 남음
  const float p = s.L.learned().ppm;
  TEST_ASSERT_TRUE(p < -5.5f && p > -10.0f);
}

void test_save_rules() {
  Learner L;
  L.saved(0);  // 부팅 때 불러온 값 없음
  TEST_ASSERT_FALSE(L.saveDue(10));
  Learned a;
  a.valid = true;
  a.ppm = -12;
  a.weight = 4;
  L.begin(a);
  TEST_ASSERT_TRUE(L.saveDue(10));  // 처음 배운 값은 바로
  L.saved(10);
  TEST_ASSERT_FALSE(L.saveDue(10 + kSaveGapS));  // 안 바뀜
  Sim s;
  s.L = L;
  s.ppm = -20;
  s.run(24 * 3);
  TEST_ASSERT_TRUE(fabs(s.L.learned().ppm - (-12)) >= kSaveChangePpm);
  TEST_ASSERT_FALSE(s.L.saveDue(10 + kSaveGapS - 1));  // 하루 안은 안 씀
  TEST_ASSERT_TRUE(s.L.saveDue(10 + kSaveGapS));
}

// 배운 값의 오차: 씨앗 30개 × (지연 0~0.6초, 1시간 표본) — 2일·4일·7일 뒤 최대 오차
void test_error_over_seeds() {
  double worst[3] = {0, 0, 0};
  for (uint32_t seed = 1; seed <= 30; ++seed) {
    g_rng = seed * 7919u;
    Sim s;
    s.ppm = -40 + 80 * rnd();
    const double days[3] = {2.05, 4.05, 7.05};
    double done = 0;
    for (int k = 0; k < 3; ++k) {
      s.run((days[k] - done) * 24);
      done = days[k];
      TEST_ASSERT_TRUE(s.L.learned().valid);
      const double e = fabs(s.L.learned().ppm - s.ppm);
      if (e > worst[k]) worst[k] = e;
    }
  }
  char msg[96];
  snprintf(msg, sizeof msg, "최대 오차 ppm: 2일 %.2f, 4일 %.2f, 7일 %.2f", worst[0], worst[1], worst[2]);
  TEST_MESSAGE(msg);
  TEST_ASSERT_TRUE(worst[0] < 3.0);
  TEST_ASSERT_TRUE(worst[2] < 1.5);
}

void test_correction_sign() {
  // 단조 시계가 −12.8ppm (느림) → 하루에 약 +1.106초 더해야 함
  TEST_ASSERT_FLOAT_WITHIN(0.001, 1.106, correctionS(-12.8, 86400));
  TEST_ASSERT_FLOAT_WITHIN(0.001, -0.864, correctionS(10, 86400));
  TEST_ASSERT_EQUAL_FLOAT(0, correctionS(0, 1000));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_short_span_not_learned);
  RUN_TEST(test_learns_from_one_second_samples);
  RUN_TEST(test_big_latency_jitter_still_converges);
  RUN_TEST(test_reboot_splits_segments);
  RUN_TEST(test_short_boots_never_learn);
  RUN_TEST(test_hub_time_jump_is_cut_out);
  RUN_TEST(test_out_of_range_rejected);
  RUN_TEST(test_source_change_starts_new_segment);
  RUN_TEST(test_slow_temperature_change_is_followed);
  RUN_TEST(test_saved_value_mixes_slowly);
  RUN_TEST(test_save_rules);
  RUN_TEST(test_error_over_seeds);
  RUN_TEST(test_correction_sign);
  return UNITY_END();
}
