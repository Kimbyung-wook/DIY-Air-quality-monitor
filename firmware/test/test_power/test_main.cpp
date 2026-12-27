// 전압 측정 평균·최저최고·보정·경고 (native): pio test -e native -f test_power
#include <unity.h>

#include <cmath>
#include <initializer_list>

#include "power_monitor.h"
#include "voltage_history.h"
#include "voltage_raw.h"

using namespace power;

void setUp() {}
void tearDown() {}

void test_one_second_average_times_divider() {
  Channel c(kV5Channel);
  c.update(0);
  c.addPinMv(2480);
  c.addPinMv(2500);
  c.addPinMv(2520);
  TEST_ASSERT_FALSE(c.update(999));
  TEST_ASSERT_TRUE(c.update(1000));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, c.value());
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 2500.0f, c.pinMv());
}

void test_no_divider_reads_nan_and_keeps_minmax() {
  Channel c(kV5Channel);
  c.update(0);
  c.addPinMv(2400);
  c.update(1000);
  c.addPinMv(40);  // 분압기 없음 (핀이 거의 0V)
  c.update(2000);
  TEST_ASSERT_TRUE(std::isnan(c.value()));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 4.8f, c.min());
  c.update(3000);  // 샘플 없음
  TEST_ASSERT_TRUE(std::isnan(c.value()));
  TEST_ASSERT_TRUE(std::isnan(c.pinMv()));
}

void test_min_max_since_boot() {
  Channel c(kV33Channel);
  c.update(0);
  const int mv[] = {1650, 1600, 1700, 1640};
  uint32_t t = 0;
  for (int v : mv) {
    c.addPinMv(v);
    c.update(t += 1000);
  }
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.28f, c.value());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.2f, c.min());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.4f, c.max());
}

// 무시를 풀 때: 떠 있던 동안의 최저·최고를 버리고 그때부터
void test_reset_min_max() {
  Channel c(kV5Channel);
  c.update(0);
  c.addPinMv(1300);  // 떠 있는 핀이 우연히 유효 범위
  c.update(1000);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2.6f, c.min());
  c.resetMinMax();
  TEST_ASSERT_TRUE(std::isnan(c.min()) && std::isnan(c.max()));
  c.addPinMv(2500);
  c.update(2000);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, c.min());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, c.max());
}

// 보정 오프셋 (0.4.2): 잰 값 − 보정 전 값 (mV 반올림), ±500 밖은 거부
void test_calibration_offset() {
  Channel c(kV5Channel);
  c.update(0);
  c.addPinMv(2450);  // 4.90V로 보임
  c.update(1000);
  TEST_ASSERT_TRUE(c.calibrateTo(5.0004f));  // 멀티미터 5.00V
  TEST_ASSERT_EQUAL(100, c.offsetMv());
  c.addPinMv(2450);
  c.update(2000);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, c.value());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 4.9f, c.rawValue());
  TEST_ASSERT_TRUE(c.calibrateTo(4.8996f));  // 다시 맞추면 보정 전 값 기준 (두 번 더하지 않음)
  TEST_ASSERT_EQUAL(0, c.offsetMv());
  TEST_ASSERT_TRUE(c.calibrateTo(4.40f));
  TEST_ASSERT_EQUAL(-500, c.offsetMv());
  TEST_ASSERT_FALSE(c.calibrateTo(4.39f));  // 500mV 넘게 다르면 거부
  TEST_ASSERT_FALSE(c.calibrateTo(9.0f));
  TEST_ASSERT_EQUAL(-500, c.offsetMv());
  c.setOffsetMv(501);
  TEST_ASSERT_EQUAL(0, c.offsetMv());
  c.setOffsetMv(-120);
  TEST_ASSERT_EQUAL(-120, c.offsetMv());
}

// 값 없는 채널(분압기 없음·0V·표본 없음)에는 오프셋을 더하지 않음: 보정 전 값으로 범위 검사
void test_offset_not_added_to_missing() {
  Channel c(kV5Channel);
  c.setOffsetMv(500);
  c.update(0);
  c.addPinMv(1200);  // 2.4V: 오프셋을 더하면 2.9V로 범위 안이 되지만 값 없음
  c.update(1000);
  TEST_ASSERT_TRUE(std::isnan(c.value()));
  TEST_ASSERT_TRUE(std::isnan(c.rawValue()));
  TEST_ASSERT_FALSE(c.second().valid());
  TEST_ASSERT_EQUAL(0, c.railMv(1200));
  c.addPinMv(0);
  c.update(2000);
  TEST_ASSERT_TRUE(std::isnan(c.value()));
  TEST_ASSERT_EQUAL(0, c.railMv(0));
  c.update(3000);  // 표본 없음
  TEST_ASSERT_TRUE(std::isnan(c.value()));
  c.setOffsetMv(-500);
  c.addPinMv(3240);  // 6.48V → 5.98V
  c.update(4000);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.98f, c.value());
  TEST_ASSERT_EQUAL(5980, c.second().avg);
  TEST_ASSERT_TRUE(power::v5Low(4.5f));
  Channel d(kV5Channel);
  d.setOffsetMv(-200);
  d.update(0);
  d.addPinMv(2350);  // 4.70V → 보정 4.50V: 경고는 보정된 값
  d.update(1000);
  TEST_ASSERT_TRUE(power::v5Low(d.value()));
  TEST_ASSERT_FALSE(power::v5Low(d.rawValue()));
}

// --- 전압 그래프 기록 (사용자 2026-12-27) ---
void assertPt(int avg, int lo, int hi, const VoltPoint& p) {
  TEST_ASSERT_EQUAL(avg, p.avg);
  TEST_ASSERT_EQUAL(lo, p.min);
  TEST_ASSERT_EQUAL(hi, p.max);
}

void test_second_point_keeps_sample_extremes() {
  Channel c(kV5Channel);
  TEST_ASSERT_FALSE(c.second().valid());
  c.update(0);
  const int mv[] = {2340, 2350, 2300, 2370};
  for (int v : mv) c.addPinMv(v);  // 0.1초 표본
  c.update(1000);
  assertPt(4680, 4600, 4740, c.second());
  c.addPinMv(2350);
  c.update(2000);
  assertPt(4700, 4700, 4700, c.second());  // 최저·최고는 1초마다 다시
  c.setOffsetMv(-300);
  c.addPinMv(2000);
  c.addPinMv(2100);
  c.update(3000);
  assertPt(3800, 3700, 3900, c.second());  // 보정 오프셋: 평균·최저·최고 모두
  c.addPinMv(140);  // 분압기 없음 (범위 밖)
  c.update(4000);
  TEST_ASSERT_FALSE(c.second().valid());
  c.update(5000);  // 표본 없음
  TEST_ASSERT_FALSE(c.second().valid());
}

void test_history_aggregates() {
  static VoltageHistory h;
  h = VoltageHistory();
  TEST_ASSERT_TRUE(sizeof(VoltageHistory) <= 4200);
  for (int p = -1; p <= 3; ++p) TEST_ASSERT_EQUAL(0, h.size(p));
  for (int i = 0; i < 120; ++i) {
    const uint16_t v = static_cast<uint16_t>(4700 + i % 10);
    // 3.3V 채널: 앞 30초는 값 없음
    h.addSecond(1000u + i * 1000u, {v, static_cast<uint16_t>(v - 5 - (i == 13 ? 90 : 0)), static_cast<uint16_t>(v + 5)},
                i < 30 ? VoltPoint() : VoltPoint(3300, 3290, 3310));
  }
  TEST_ASSERT_EQUAL(120, h.size(0));
  TEST_ASSERT_EQUAL(12, h.size(1));
  TEST_ASSERT_EQUAL(2, h.size(2));
  assertPt(4700, 4695, 4705, h.at(0, 0, 0));
  assertPt(4705, 4695, 4714, h.at(1, 0, 0));  // 평균 4704.5 반올림
  assertPt(4705, 4608, 4714, h.at(1, 0, 1));  // 13초의 0.1초 최저가 남음
  assertPt(4705, 4608, 4714, h.at(2, 0, 0));
  TEST_ASSERT_FALSE(h.at(1, 1, 2).valid());   // 모두 값 없음 → 값 없음
  assertPt(3300, 3290, 3310, h.at(1, 1, 3));
  assertPt(3300, 3290, 3310, h.at(2, 1, 0));  // 섞이면 있는 값만
  TEST_ASSERT_FALSE(h.at(0, 0, 120).valid());
  TEST_ASSERT_FALSE(h.at(0, 0, -1).valid());
  TEST_ASSERT_FALSE(h.at(0, 2, 0).valid());
}

void test_history_ring_wraps_and_keeps_ms() {
  static VoltageHistory h;
  h = VoltageHistory();
  // 가동 ms가 32비트를 넘어 돌아가는 때 + 간격이 고르지 않음
  uint32_t ms = 0xFFFFFFFFu - 100000u;
  static uint32_t want[5000];
  for (int i = 0; i < 5000; ++i) {
    ms += 1000 + (i * 7) % 40 + (i % 97 == 0 ? 4000 : 0);
    want[i] = ms;
    h.addSecond(ms, {static_cast<uint16_t>(i + 1), 1, 60000}, VoltPoint());
  }
  TEST_ASSERT_EQUAL(VoltageHistory::kSecCap, h.size(0));
  TEST_ASSERT_EQUAL(VoltageHistory::kTenCap, h.size(1));
  TEST_ASSERT_EQUAL(VoltageHistory::kMinCap, h.size(2));
  TEST_ASSERT_EQUAL_UINT32(5000, h.end());
  TEST_ASSERT_EQUAL_UINT32(5000 - VoltageHistory::kSecCap, h.first());
  for (uint32_t s = h.first(); s < h.end(); ++s) {
    TEST_ASSERT_EQUAL_UINT32(want[s], h.msOf(s));
    TEST_ASSERT_EQUAL(static_cast<int>(s) + 1, h.at(0, 0, static_cast<int>(s - h.first())).avg);
  }
  // 1분 넘게 멈춤 (터치 보정 등): 1초 점은 새로 시작, 번호는 이어짐
  h.addSecond(ms + 90000, {9, 9, 9}, VoltPoint());
  TEST_ASSERT_EQUAL(1, h.size(0));
  TEST_ASSERT_EQUAL_UINT32(5000, h.first());
  TEST_ASSERT_EQUAL_UINT32(ms + 90000, h.msOf(5000));
  TEST_ASSERT_EQUAL(VoltageHistory::kTenCap, h.size(1));
}

// --- 0.1초 표본 (사용자 2026-12-27) ---
void test_sample_clock_no_burst() {
  SampleClock c;
  uint32_t t = 0xFFFFFFFFu - 5000u;  // 32비트를 넘어 돌아가는 때도
  TEST_ASSERT_TRUE(c.due(t));
  uint32_t last = t, n = 0;
  for (int i = 0; i < 1000; ++i) {  // loop 한 바퀴 7ms: 평균 간격이 100ms 그대로 (밀림이 쌓이지 않음)
    t += 7;
    if (!c.due(t)) continue;
    TEST_ASSERT_TRUE(t - last >= 93 && t - last <= 107);
    last = t;
    ++n;
  }
  TEST_ASSERT_EQUAL(70, n);
  for (uint32_t block : {30u, 60u, 199u, 250u, 5000u}) {  // 오래 막힌 뒤 한 번만 재고 다음은 50ms 넘게 뒤
    t = last + 100 + block;
    TEST_ASSERT_TRUE(c.due(t));
    last = t;
    TEST_ASSERT_FALSE(c.due(t));
    TEST_ASSERT_FALSE(c.due(t + 50));
    TEST_ASSERT_TRUE(c.due(t + 100));
    last = t + 100;
    while (!c.due(++t)) {}
    last = t;
  }
}

void test_rail_mv() {
  Channel c(kV5Channel);
  TEST_ASSERT_EQUAL(4704, c.railMv(2352));
  c.setOffsetMv(47);
  TEST_ASSERT_EQUAL(4751, c.railMv(2352));
  TEST_ASSERT_EQUAL(0, c.railMv(140));   // 분압기 없음
  TEST_ASSERT_EQUAL(0, c.railMv(3300));  // 범위 위
  TEST_ASSERT_EQUAL(0, c.railMv(-1));
}

void test_raw_ring_keeps_real_ms() {
  static VoltageRaw h;
  h = VoltageRaw();
  TEST_ASSERT_TRUE(sizeof(VoltageRaw) <= 4000 && VoltageRaw::kCap >= 600);
  TEST_ASSERT_EQUAL_UINT32(0, h.end() - h.first());
  uint32_t ms = 0xFFFFFFFFu - 100000u, late = 0;
  static uint32_t want[3000];
  for (int i = 0; i < 3000; ++i) {
    const uint32_t gap = i % 211 == 210 ? 900 : i % 50 == 49 ? 150 : 95 + i % 10;
    if (i > 0) { ms += gap; late += gap >= 150; }
    want[i] = ms;
    h.add(ms, static_cast<uint16_t>(i + 1), i % 2 ? 3300 : 0);
  }
  TEST_ASSERT_EQUAL_UINT32(3000, h.end());
  TEST_ASSERT_EQUAL_UINT32(3000 - VoltageRaw::kCap, h.first());
  for (uint32_t s = h.first(); s < h.end(); ++s) {
    TEST_ASSERT_EQUAL_UINT32(want[s], h.msOf(s));
    TEST_ASSERT_EQUAL(s + 1, h.mv(s, 0));
    TEST_ASSERT_EQUAL(s % 2 ? 3300 : 0, h.mv(s, 1));
  }
  TEST_ASSERT_EQUAL_UINT32(900, h.maxGapMs());
  TEST_ASSERT_EQUAL_UINT32(late, h.late());
  h.add(ms + 70000, 5000, 3300);  // 16비트를 넘게 멈춤: 번호는 이어지고 앞 표본은 버림
  TEST_ASSERT_EQUAL_UINT32(3000, h.first());
  TEST_ASSERT_EQUAL_UINT32(3001, h.end());
  TEST_ASSERT_EQUAL_UINT32(ms + 70000, h.msOf(3000));
  TEST_ASSERT_EQUAL_UINT32(70000, h.maxGapMs());
}

// 표본 간격 설정 (0.4.2): 100·200·500·1000ms 모두 1초 점이 비지 않고, 평균·최저·최고·링 간격·늦은 표본이 맞음
// (loop 한 바퀴 7~23ms로 흔들림)
void test_sample_period_settings() {
  for (uint32_t period : {100u, 200u, 500u, 1000u}) {
    SampleClock clk;
    Channel ch(kV5Channel);
    static VoltageRaw raw;
    raw = VoltageRaw();
    clk.setPeriodMs(period, 0);
    ch.setSampleMs(period);
    raw.setSampleMs(period);
    TEST_ASSERT_EQUAL_UINT32(period, raw.sampleMs());
    uint32_t t = 1000, seconds = 0, empty = 0, samples = 0, last = 0;
    ch.update(t);
    for (int i = 0; i < 20000; ++i) {
      t += 7 + (i * 13) % 17;
      if (clk.due(t)) {
        const int pin = 2400 + static_cast<int>(samples % 3) * 10;  // 4.80·4.82·4.84V
        ch.addPinMv(pin);
        raw.add(t, ch.railMv(pin), 0);
        if (samples > 0) TEST_ASSERT_TRUE(t - last >= period / 2);
        last = t;
        ++samples;
      }
      if (ch.update(t)) {
        ++seconds;
        if (!ch.second().valid()) ++empty;
        else {
          TEST_ASSERT_TRUE(ch.second().min >= 4800 && ch.second().max <= 4840);
          TEST_ASSERT_TRUE(ch.second().avg >= ch.second().min && ch.second().avg <= ch.second().max);
        }
      }
    }
    const uint32_t span = t - 1000;
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, empty, "1초 점이 비면 안 됨");
    TEST_ASSERT_TRUE(seconds >= span / 1000 * 9 / 10);           // 1초 점은 대략 1초마다
    TEST_ASSERT_TRUE(samples >= span / period * 9 / 10 && samples <= span / period + 2);  // 평균 간격 = 설정값
    TEST_ASSERT_EQUAL_UINT32(0, raw.late());                      // 늦은 표본 기준도 간격에 맞춤
    TEST_ASSERT_TRUE(raw.maxGapMs() < lateMsFor(period));
    // 링의 간격(gap)은 실제 ms → 시각을 그대로 되살림
    const uint32_t e = raw.end() - 1;
    TEST_ASSERT_EQUAL_UINT32(last, raw.msOf(e));
  }
  // 간격을 실행 중에 바꿈: 다음 표본은 바꾼 때 + 새 간격 안에
  SampleClock c;
  TEST_ASSERT_TRUE(c.due(0));
  c.setPeriodMs(1000, 10);
  TEST_ASSERT_FALSE(c.due(50));
  TEST_ASSERT_TRUE(c.due(100));  // 예전 100ms 눈금이 더 빠름 → 그대로
  TEST_ASSERT_FALSE(c.due(900));
  TEST_ASSERT_TRUE(c.due(1100));
  c.setPeriodMs(100, 1150);
  TEST_ASSERT_TRUE(c.due(1250));  // 1000ms 눈금(2100) 대신 바꾼 때 + 100
}

// 경고 기준 설정 (0.4.2): 아래 < 위가 아니면 무시, 기본으로 되돌리면 예전과 같음
void test_limits_from_settings() {
  setLimits(4400, 3100, 3500);
  TEST_ASSERT_FALSE(v5Low(4.45f));
  TEST_ASSERT_TRUE(v5Low(4.39f));
  TEST_ASSERT_FALSE(v33OutOfRange(3.15f));
  TEST_ASSERT_TRUE(v33OutOfRange(3.51f));
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 4.4f, v5LowV());
  setLimits(4600, 3400, 3400);  // 아래 = 위 → 무시
  TEST_ASSERT_EQUAL(4400, limits().v5_low_mv);
  TEST_ASSERT_EQUAL(3100, limits().v33_low_mv);
  setLimits(4600, 3200, 3400);
}

void test_warnings() {
  TEST_ASSERT_TRUE(v5Low(4.59f));
  TEST_ASSERT_FALSE(v5Low(4.60f));
  TEST_ASSERT_FALSE(v5Low(NAN));
  TEST_ASSERT_TRUE(v33OutOfRange(3.19f));
  TEST_ASSERT_TRUE(v33OutOfRange(3.41f));
  TEST_ASSERT_FALSE(v33OutOfRange(3.30f));
  TEST_ASSERT_FALSE(v33OutOfRange(NAN));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_one_second_average_times_divider);
  RUN_TEST(test_no_divider_reads_nan_and_keeps_minmax);
  RUN_TEST(test_min_max_since_boot);
  RUN_TEST(test_calibration_offset);
  RUN_TEST(test_offset_not_added_to_missing);
  RUN_TEST(test_reset_min_max);
  RUN_TEST(test_second_point_keeps_sample_extremes);
  RUN_TEST(test_history_aggregates);
  RUN_TEST(test_history_ring_wraps_and_keeps_ms);
  RUN_TEST(test_sample_clock_no_burst);
  RUN_TEST(test_sample_period_settings);
  RUN_TEST(test_limits_from_settings);
  RUN_TEST(test_rail_mv);
  RUN_TEST(test_raw_ring_keeps_real_ms);
  RUN_TEST(test_warnings);
  return UNITY_END();
}
