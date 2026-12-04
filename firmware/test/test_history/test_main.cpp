// 그래프 3단 기록·플래시 기록 형식 (native): pio test -e native -f test_history
#include <unity.h>

#include <cmath>
#include <cstring>

#include "graph_history.h"
#include "items.h"

using namespace hist;

static_assert(kItems == ui::kItemCount, "graph_history 항목 수 = ui::kItemCount (메인 순서)");

void setUp() {}
void tearDown() {}

namespace {

constexpr uint32_t kEpoch0 = 1764000000u;  // 2025-11

// 모든 항목에 같은 값 v를 1초마다 넣는다 (seconds초 동안). 닫힌 비트 OR
uint8_t feed(Recorder& r, uint32_t* t_ms, uint32_t seconds, float v, uint32_t epoch0 = 0) {
  float vals[kItems];
  uint8_t bits = 0;
  for (uint32_t s = 0; s < seconds; ++s) {
    for (float& x : vals) x = v;
    const uint32_t ep = epoch0 ? epoch0 + *t_ms / 1000 : 0;
    bits |= r.add(vals, *t_ms, ep);
    *t_ms += 1000;
  }
  return bits;
}

}  // namespace

void test_minute_point_has_avg_min_max_and_skips_nan() {
  Recorder r;
  float v[kItems];
  for (int s = 0; s < 60; ++s) {
    for (int i = 0; i < kItems; ++i) v[i] = (i == 1) ? NAN : static_cast<float>(s % 3);  // 0,1,2 반복
    r.add(v, s * 1000u, 0);
  }
  TEST_ASSERT_EQUAL(0, r.size(k1h));
  for (int i = 0; i < kItems; ++i) v[i] = 9;
  r.add(v, 60000, 0);  // 다음 구간 시작 → 첫 1분 점 닫힘
  TEST_ASSERT_EQUAL(1, r.size(k1h));
  const Point p = r.at(k1h, 0, 0);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, p.avg);
  TEST_ASSERT_EQUAL_FLOAT(0, p.min);
  TEST_ASSERT_EQUAL_FLOAT(2, p.max);
  TEST_ASSERT_FALSE(r.at(k1h, 1, 0).valid());  // 전부 NaN인 항목은 빈 점
}

void test_ten_second_points_for_10m_graph() {
  Recorder r;
  uint32_t t = 0;
  feed(r, &t, 10, 4);   // 10초 4
  feed(r, &t, 10, 8);   // 10초 8
  TEST_ASSERT_EQUAL(1, r.size(k10m));  // 두 번째 점은 다음 샘플에서 닫힘
  feed(r, &t, 1, 0);
  TEST_ASSERT_EQUAL(2, r.size(k10m));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 4.0f, r.at(k10m, 0, 0).avg);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 8.0f, r.at(k10m, 0, 1).avg);
  feed(r, &t, 15 * 60, 1);
  TEST_ASSERT_EQUAL(60, r.size(k10m));  // 10분(60점)에서 멈춤
  TEST_ASSERT_EQUAL(10, periodInfo(k10m).seconds);
}

void test_ten_minutes_make_one_24h_point_and_record() {
  Recorder r;
  uint32_t t = 0;
  uint8_t bits = feed(r, &t, 300, 10);  // 5분 10
  bits |= feed(r, &t, 300, 20);         // 5분 20
  TEST_ASSERT_EQUAL(0, bits);           // 10분째 점은 다음 샘플에서 닫힘
  bits = feed(r, &t, 1, 0);
  TEST_ASSERT_EQUAL(1u << k24h, bits);
  TEST_ASSERT_EQUAL(10, r.size(k1h));
  TEST_ASSERT_EQUAL(1, r.size(k24h));
  const Point p = r.at(k24h, 3, 0);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 15.0f, p.avg);
  TEST_ASSERT_EQUAL_FLOAT(10, p.min);
  TEST_ASSERT_EQUAL_FLOAT(20, p.max);
  const Record& rec = r.lastRecord(k24h);
  TEST_ASSERT_TRUE(rec.boot_first);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 15.0f, rec.p[3].avg);
}

void test_four_hours_make_one_30d_point() {
  Recorder r;
  uint32_t t = 0;
  uint8_t bits = feed(r, &t, 4 * 3600, 5);
  bits |= feed(r, &t, 1, 5);
  TEST_ASSERT_TRUE(bits & (1u << k30d));
  TEST_ASSERT_EQUAL(1, r.size(k30d));
  TEST_ASSERT_EQUAL(24, r.size(k24h));
  TEST_ASSERT_EQUAL(60, r.size(k1h));  // 1시간 링은 60점에서 멈춤
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, r.at(k30d, 0, 0).avg);
  TEST_ASSERT_FALSE(r.lastRecord(k24h).boot_first);  // 두 번째부터는 부팅 첫 기록 아님
}

void test_stalled_loop_fills_empty_minutes() {
  Recorder r;
  float v[kItems];
  for (float& x : v) x = 1;
  r.add(v, 0, 0);
  r.add(v, 3 * 60000 + 10, 0);  // 3분 동안 add가 없었음
  TEST_ASSERT_EQUAL(3, r.size(k1h));
  TEST_ASSERT_TRUE(r.at(k1h, 0, 0).valid());
  TEST_ASSERT_FALSE(r.at(k1h, 0, 1).valid());
  TEST_ASSERT_FALSE(r.at(k1h, 0, 2).valid());
}

void test_record_encode_decode_and_crc() {
  Record a;
  a.epoch = kEpoch0;
  a.boot_first = true;
  for (int i = 0; i < kItems; ++i) a.p[i] = Point{i * 1.5f, i * 1.0f, i * 2.0f};
  a.p[4] = Point();
  uint8_t buf[kRecordSize];
  encodeRecord(a, buf);
  Record b;
  TEST_ASSERT_TRUE(decodeRecord(buf, &b));
  TEST_ASSERT_EQUAL_UINT32(kEpoch0, b.epoch);
  TEST_ASSERT_TRUE(b.boot_first);
  TEST_ASSERT_EQUAL_FLOAT(13.5f, b.p[9].avg);
  TEST_ASSERT_EQUAL_FLOAT(18.0f, b.p[9].max);
  TEST_ASSERT_TRUE(std::isnan(b.p[4].avg));
  buf[50] ^= 1;
  TEST_ASSERT_FALSE(decodeRecord(buf, &b));
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, crc32(reinterpret_cast<const uint8_t*>("123456789"), 9));
}

void test_restore_with_epochs_leaves_off_time_empty() {
  Recorder r;
  Record a;
  for (int i = 0; i < kItems; ++i) a.p[i] = Point{1, 1, 1};
  a.epoch = kEpoch0;
  a.boot_first = true;
  r.restore(k24h, a);
  a.boot_first = false;
  a.epoch = kEpoch0 + 600;
  r.restore(k24h, a);
  a.epoch = kEpoch0 + 3600;  // 50분 꺼져 있었음 → 빈 점 4개
  a.boot_first = true;
  r.restore(k24h, a);
  TEST_ASSERT_EQUAL(2 + 4 + 1, r.size(k24h));
  TEST_ASSERT_FALSE(r.at(k24h, 0, 2).valid());
  TEST_ASSERT_FALSE(r.at(k24h, 0, 5).valid());
  TEST_ASSERT_TRUE(r.at(k24h, 0, 6).valid());
  r.finishRestore();

  // 새 점: 2시간 뒤 시각 → 빈 점 11개 후 새 점
  uint32_t t = 0;
  const uint32_t boot_epoch = kEpoch0 + 3600 + 7200 - 600;
  feed(r, &t, 601, 7, boot_epoch);
  TEST_ASSERT_EQUAL(7 + 11 + 1, r.size(k24h));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 7.0f, r.at(k24h, 0, r.size(k24h) - 1).avg);
  TEST_ASSERT_FALSE(r.at(k24h, 0, r.size(k24h) - 2).valid());
}

void test_restore_without_time_marks_boot_boundary_once() {
  Recorder r;
  Record a;
  for (int i = 0; i < kItems; ++i) a.p[i] = Point{1, 1, 1};
  a.boot_first = true;
  r.restore(k24h, a);
  a.boot_first = false;
  r.restore(k24h, a);
  a.boot_first = true;  // 두 번째 부팅, 시각 모름 → 빈 점 하나
  r.restore(k24h, a);
  TEST_ASSERT_EQUAL(4, r.size(k24h));
  TEST_ASSERT_FALSE(r.at(k24h, 0, 2).valid());
  r.finishRestore();
  uint32_t t = 0;
  feed(r, &t, 601, 3);  // 이번 부팅 첫 점: 경계 하나 더
  TEST_ASSERT_EQUAL(6, r.size(k24h));
  TEST_ASSERT_FALSE(r.at(k24h, 0, 4).valid());
  feed(r, &t, 600, 3);  // 같은 부팅 안에서는 이어짐
  TEST_ASSERT_EQUAL(7, r.size(k24h));
}

void test_long_off_time_caps_gap_at_capacity() {
  Recorder r;
  Record a;
  for (int i = 0; i < kItems; ++i) a.p[i] = Point{1, 1, 1};
  a.epoch = kEpoch0;
  r.restore(k30d, a);
  a.epoch = kEpoch0 + 400u * 86400u;  // 400일 뒤
  r.restore(k30d, a);
  TEST_ASSERT_EQUAL(180, r.size(k30d));
  TEST_ASSERT_FALSE(r.at(k30d, 0, 0).valid());  // 옛 점은 밀려남
  TEST_ASSERT_TRUE(r.at(k30d, 0, 179).valid());
}

void test_clock_jump_backwards_adds_no_gap() {
  Recorder r;
  Record a;
  for (int i = 0; i < kItems; ++i) a.p[i] = Point{1, 1, 1};
  a.epoch = kEpoch0 + 6000;
  r.restore(k24h, a);
  a.epoch = kEpoch0;  // 시계가 뒤로 감
  r.restore(k24h, a);
  TEST_ASSERT_EQUAL(2, r.size(k24h));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_minute_point_has_avg_min_max_and_skips_nan);
  RUN_TEST(test_ten_second_points_for_10m_graph);
  RUN_TEST(test_ten_minutes_make_one_24h_point_and_record);
  RUN_TEST(test_four_hours_make_one_30d_point);
  RUN_TEST(test_stalled_loop_fills_empty_minutes);
  RUN_TEST(test_record_encode_decode_and_crc);
  RUN_TEST(test_restore_with_epochs_leaves_off_time_empty);
  RUN_TEST(test_restore_without_time_marks_boot_boundary_once);
  RUN_TEST(test_long_off_time_caps_gap_at_capacity);
  RUN_TEST(test_clock_jump_backwards_adds_no_gap);
  return UNITY_END();
}
