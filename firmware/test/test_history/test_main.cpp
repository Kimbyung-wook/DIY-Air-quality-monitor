// 그래프 3단 기록·플래시 기록 형식 (native): pio test -e native -f test_history
#include <stdlib.h>
#include <unity.h>

#include <cmath>
#include <cstring>

#include <map>
#include <string>
#include <vector>

#include "graph_history.h"
#include "history_compact.h"
#include "items.h"

using namespace hist;

static_assert(kItems == ui::kItemCount, "graph_history 항목 수 = ui::kItemCount (메인 순서)");

void setUp() {}
void tearDown() {}

namespace {

constexpr uint32_t kEpoch0 = 1764000000u;  // 2025-11
// 4시간 칸 경계 (B5): 한국 시각 00·04·08…시 = (epoch + 9h) % 4h == 0. kEpoch0 = 2025-11-24 16:00 UTC → +3h = 2025-11-25 04:00 KST
constexpr uint32_t kSlot0 = kEpoch0 + 10800u;
static_assert((kSlot0 + Recorder::kFourTzOffset) % Recorder::kFourSpan == 0, "kSlot0은 KST 4시간 칸 경계");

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
  feed(r, &t, 65 * 60, 1);
  TEST_ASSERT_EQUAL(360, r.size(k10m));  // 60분(360점) 보관에서 멈춤 (한 화면 60점 × 6, B8)
  TEST_ASSERT_EQUAL(10, periodInfo(k10m).seconds);
  TEST_ASSERT_EQUAL(60, periodInfo(k10m).points);
}

void test_ten_minutes_make_one_24h_point_and_record() {
  Recorder r;
  uint32_t t = 0;
  uint8_t bits = feed(r, &t, 300, 10);  // 5분 10
  bits |= feed(r, &t, 300, 20);         // 5분 20
  TEST_ASSERT_EQUAL(0, bits);           // 10분째 점은 다음 샘플에서 닫힘
  bits = feed(r, &t, 1, 0);
  TEST_ASSERT_EQUAL((1u << k24h) | (1u << k1h), bits);  // 10분 점 + 1분 점 10개 묶음 (DEC-DATA-02)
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
  TEST_ASSERT_EQUAL(240, r.size(k1h));  // 4시간 = 1분 점 240개 (보관 360 = 6시간 안)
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

// 1분 점은 10개씩 묶어 플래시로 (DEC-DATA-02): 시각은 그 1분이 끝난 때, 첫 점만 부팅 첫 기록
void test_minute_batch_of_ten_with_epochs() {
  Recorder r;
  uint32_t t = 0;
  uint8_t bits = feed(r, &t, 600, 3, kEpoch0);
  TEST_ASSERT_FALSE(bits & (1u << k1h));
  bits = feed(r, &t, 1, 3, kEpoch0);
  TEST_ASSERT_TRUE(bits & (1u << k1h));
  int n = 0;
  const Record* m = r.minuteBatch(&n);
  TEST_ASSERT_EQUAL(10, n);
  TEST_ASSERT_TRUE(m[0].boot_first);
  TEST_ASSERT_FALSE(m[1].boot_first);
  TEST_ASSERT_EQUAL_UINT32(kEpoch0 + 60, m[0].epoch);
  TEST_ASSERT_EQUAL_UINT32(kEpoch0 + 600, m[9].epoch);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.0f, m[9].p[2].avg);
  // 다음 10분: 새 묶음 (부팅 첫 기록 아님)
  bits = feed(r, &t, 600, 4, kEpoch0);
  TEST_ASSERT_TRUE(bits & (1u << k1h));
  m = r.minuteBatch(&n);
  TEST_ASSERT_EQUAL(10, n);
  TEST_ASSERT_FALSE(m[0].boot_first);
  TEST_ASSERT_EQUAL_UINT32(kEpoch0 + 1200, m[9].epoch);
}

// 재부팅 뒤 1분 점 복원: 꺼져 있던 분은 빈 점, 새 점은 그 뒤에 이어 붙음
void test_restore_minute_points_after_reboot() {
  std::vector<Record> file;  // 20분 → 묶음 2개를 "파일"에 덧붙임
  {
    Recorder a;
    uint32_t ta = 0;
    float v[kItems];
    for (float& x : v) x = 2;
    for (uint32_t s = 0; s <= 1200; ++s) {
      if (a.add(v, ta, kEpoch0 + ta / 1000) & (1u << k1h)) {
        int n = 0;
        const Record* m = a.minuteBatch(&n);
        file.insert(file.end(), m, m + n);
      }
      ta += 1000;
    }
  }
  TEST_ASSERT_EQUAL(20, static_cast<int>(file.size()));
  Recorder r;
  for (const Record& rec : file) r.restore(k1h, rec);
  r.finishRestore();
  TEST_ASSERT_EQUAL(20, r.size(k1h));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2.0f, r.at(k1h, 0, 19).avg);
  // 5분 꺼졌다 켜짐: 첫 새 1분 점은 마지막 점 6분 뒤 → 빈 점 5개
  uint32_t t2 = 0;
  feed(r, &t2, 61, 9, kEpoch0 + 1200 + 300);
  TEST_ASSERT_EQUAL(20 + 5 + 1, r.size(k1h));
  TEST_ASSERT_FALSE(r.at(k1h, 0, 20).valid());
  TEST_ASSERT_FALSE(r.at(k1h, 0, 24).valid());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 9.0f, r.at(k1h, 0, 25).avg);
}

// 4시간 넘게 켜 있던 적이 없어도 30일 점이 생김 (B5 고정 칸, 2026-12-06 기기: /h24.bin 25개, /h30.bin 없음)
// 첫 칸 10분 점 24개 → 복원 때 4시간 점, 둘째 칸의 6개는 부팅 뒤 같은 칸 10분 점과 이어짐 → 18개 더 모이면 닫힘
void test_restore_regroups_ten_minute_points_into_30d() {
  Recorder r;
  Record a;
  for (int i = 0; i < kItems; ++i) a.p[i] = Point{2, 2, 2};
  uint8_t bits = 0;
  int made = 0;
  for (int j = 0; j < 30; ++j) {
    a.epoch = kSlot0 + 600 * (j + 1);
    a.boot_first = j % 5 == 0;  // 재부팅이 잦았음
    const uint8_t b = r.restore(k24h, a);
    if (b & (1u << k30d)) {
      ++made;
      TEST_ASSERT_EQUAL_UINT32(kSlot0 + 600 * 24, r.lastRecord(k30d).epoch);
    }
    bits |= b;
  }
  r.finishRestore();
  TEST_ASSERT_EQUAL(1, made);
  TEST_ASSERT_EQUAL(1, r.size(k30d));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2.0f, r.at(k30d, 0, 0).avg);
  // 부팅 뒤 바로 이어서 (마지막 기록 10분 뒤 시각): 10분 점 17개로는 아직, 18개째에 닫힘
  uint32_t t = 0;
  const uint32_t boot_epoch = kSlot0 + 600 * 30;
  bits = feed(r, &t, 17 * 600 + 1, 8, boot_epoch);
  TEST_ASSERT_FALSE(bits & (1u << k30d));
  bits = feed(r, &t, 600, 8, boot_epoch);
  TEST_ASSERT_TRUE(bits & (1u << k30d));
  TEST_ASSERT_EQUAL(2, r.size(k30d));
  // 평균 = (2 × 6 + 8 × 18) / 24 = 6.5
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 6.5f, r.lastRecord(k30d).p[0].avg);
}

// ---- 30일 4시간 점 고정 칸 (B5): 칸 = (epoch + 9h) / 14400 = KST 00·04·08…시, kSlot0은 칸 경계 ----------------------------

namespace {
Record flat(float v, uint32_t epoch, bool boot_first = false) {
  Record a;
  for (int i = 0; i < kItems; ++i) a.p[i] = Point{v, v, v};
  a.epoch = epoch;
  a.boot_first = boot_first;
  return a;
}
}  // namespace

// 앞 칸에 조각만 있어도 다음 칸 점이 오면 닫혀 4시간 점 (시각 = 칸 끝). 부팅 뒤 칸 중간부터 시작해도 그 칸이 됨
void test_partial_slot_closes_when_next_slot_starts() {
  Recorder r;
  for (int j = 0; j < 6; ++j) TEST_ASSERT_EQUAL(0, r.restore(k24h, flat(2, kSlot0 + 600 * (j + 1))));
  r.finishRestore();
  uint32_t t = 0;
  const uint32_t boot_epoch = kSlot0 + 6 * 3600;  // 5시간 꺼져 있었음 → 둘째 칸 중간
  uint8_t bits = feed(r, &t, 600 + 1, 8, boot_epoch);
  TEST_ASSERT_TRUE(bits & (1u << k30d));  // 첫 칸 (10분 점 6개 = 1시간) 닫힘
  TEST_ASSERT_EQUAL_UINT32(kSlot0 + Recorder::kFourSpan, r.lastRecord(k30d).epoch);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 2.0f, r.lastRecord(k30d).p[0].avg);
  // 둘째 칸: 6시간 10분 ~ 8시간 = 12개, 셋째 칸 첫 점에서 닫힘
  bits = feed(r, &t, 11 * 600, 8, boot_epoch);
  TEST_ASSERT_FALSE(bits & (1u << k30d));
  bits = feed(r, &t, 600, 8, boot_epoch);
  TEST_ASSERT_TRUE(bits & (1u << k30d));
  TEST_ASSERT_EQUAL_UINT32(kSlot0 + 2 * Recorder::kFourSpan, r.lastRecord(k30d).epoch);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 8.0f, r.lastRecord(k30d).p[0].avg);
  TEST_ASSERT_EQUAL(2, r.size(k30d));  // 칸 끝 시각이 4시간 간격 → 빈 점 없음
}

// 재부팅이 잦아 조각이 흩어져도 같은 칸이면 모임
void test_fragments_from_many_boots_fill_one_slot() {
  Recorder r;
  const int js[6] = {0, 1, 2, 10, 11, 20};  // 세 번 부팅 (사이사이 꺼짐)
  for (int k = 0; k < 6; ++k) TEST_ASSERT_EQUAL(0, r.restore(k24h, flat(k < 3 ? 1.0f : 4.0f, kSlot0 + 600 * (js[k] + 1), k == 0 || k == 3 || k == 5)));
  const uint8_t b = r.restore(k24h, flat(9, kSlot0 + Recorder::kFourSpan + 600));  // 다음 칸
  TEST_ASSERT_TRUE(b & (1u << k30d));
  TEST_ASSERT_EQUAL_UINT32(kSlot0 + Recorder::kFourSpan, r.lastRecord(k30d).epoch);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 2.5f, r.lastRecord(k30d).p[0].avg);  // (1×3 + 4×3) / 6
  TEST_ASSERT_EQUAL_FLOAT(1.0f, r.lastRecord(k30d).p[0].min);
  TEST_ASSERT_EQUAL_FLOAT(4.0f, r.lastRecord(k30d).p[0].max);
}

// 10분 점이 kMinTenPerFour개(1시간) 미만인 칸은 4시간 점을 만들지 않음 (10분 점은 24시간 기록에 남음)
void test_slot_with_too_few_points_is_dropped() {
  Recorder r;
  for (int j = 0; j < Recorder::kMinTenPerFour - 1; ++j) r.restore(k24h, flat(2, kSlot0 + 600 * (j + 1)));
  TEST_ASSERT_EQUAL(0, r.restore(k24h, flat(3, kSlot0 + Recorder::kFourSpan + 600)));
  TEST_ASSERT_EQUAL(0, r.size(k30d));
}

// 칸이 24개로 차면 바로 닫고, 같은 칸에 더 오는 점(재부팅으로 10분 경계가 밀림)은 건너뜀
void test_full_slot_closes_at_24_and_ignores_extra() {
  Recorder r;
  uint8_t bits = 0;
  for (int j = 0; j < 24; ++j) bits |= r.restore(k24h, flat(5, kSlot0 + 600 * (j + 1) - (j >= 12 ? 300 : 0)));
  TEST_ASSERT_TRUE(bits & (1u << k30d));
  TEST_ASSERT_EQUAL(1, r.size(k30d));
  TEST_ASSERT_EQUAL(0, r.restore(k24h, flat(7, kSlot0 + Recorder::kFourSpan)));  // 같은 칸 25번째
  TEST_ASSERT_EQUAL(0, r.restore(k24h, flat(7, kSlot0 + Recorder::kFourSpan + 600)));  // 다음 칸 시작
  TEST_ASSERT_EQUAL(1, r.size(k30d));
}

// 옛 형식(0.2.x, 칸에 안 맞는 시각)의 4시간 점이 걸친 칸은 건너뛰고, 그 뒤 칸부터 모음 (파일 형식 그대로)
void test_old_unaligned_30d_point_covers_its_slot() {
  Recorder r;
  r.restore(k30d, flat(1, kSlot0 + 5000));  // 옛 방식: 마지막 10분 점 시각
  for (int j = 9; j < 24; ++j) TEST_ASSERT_EQUAL(0, r.restore(k24h, flat(2, kSlot0 + 600 * (j + 1))));
  for (int j = 24; j < 30; ++j) TEST_ASSERT_EQUAL(0, r.restore(k24h, flat(3, kSlot0 + 600 * (j + 1))));
  const uint8_t b = r.restore(k24h, flat(3, kSlot0 + 2 * Recorder::kFourSpan + 600));
  TEST_ASSERT_TRUE(b & (1u << k30d));
  TEST_ASSERT_EQUAL_UINT32(kSlot0 + 2 * Recorder::kFourSpan, r.lastRecord(k30d).epoch);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 3.0f, r.lastRecord(k30d).p[0].avg);
  // 옛 점과 새 점 사이 빈 점은 시각 차 반올림 (옛 점 시각이 칸 중간이라 한 번만 1칸 어긋날 수 있음)
  TEST_ASSERT_TRUE(r.size(k30d) >= 2 && r.size(k30d) <= 3);
}

// 허브 시각 없음: 이번 부팅 연속 10분 점 24개 → 시각 0인 4시간 점 (예전 방식). 시각 있는 칸 조각은 그 전에 닫음
void test_unknown_time_falls_back_to_24_in_a_row() {
  Recorder r;
  for (int j = 0; j < 6; ++j) r.restore(k24h, flat(2, kSlot0 + 600 * (j + 1)));
  r.finishRestore();
  uint32_t t = 0;
  uint8_t bits = feed(r, &t, 600 + 1, 8, 0);
  TEST_ASSERT_TRUE(bits & (1u << k30d));  // 시각 있던 칸 (6개) 닫힘
  TEST_ASSERT_EQUAL_UINT32(kSlot0 + Recorder::kFourSpan, r.lastRecord(k30d).epoch);
  bits = feed(r, &t, 22 * 600, 8, 0);
  TEST_ASSERT_FALSE(bits & (1u << k30d));  // 23개
  bits = feed(r, &t, 600, 8, 0);
  TEST_ASSERT_TRUE(bits & (1u << k30d));
  TEST_ASSERT_EQUAL_UINT32(0, r.lastRecord(k30d).epoch);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 8.0f, r.lastRecord(k30d).p[0].avg);
  // 시각 모르는 옛 10분 기록은 복원 때 모으지 않음
  Recorder r2;
  for (int j = 0; j < 30; ++j) TEST_ASSERT_EQUAL(0, r2.restore(k24h, flat(2, 0, j == 0)));
}

// 시각 모름 조각은 시각을 알게 되면 버림 (순서·칸을 알 수 없음)
void test_unknown_time_fragment_dropped_when_time_arrives() {
  Recorder r;
  uint32_t t = 0;
  feed(r, &t, 10 * 600 + 1, 4, 0);  // 시각 모름 10개
  uint8_t bits = feed(r, &t, 24 * 600, 6, kSlot0);  // 시각을 알게 됨: 이 부팅 t 기준 epoch
  // 버려진 10개는 4시간 점이 안 되고, 시각 있는 점만 칸에 모임
  for (size_t i = 0; i < r.size(k30d); ++i) TEST_ASSERT_FLOAT_WITHIN(1e-3f, 6.0f, r.at(k30d, 0, i).avg);
  TEST_ASSERT_TRUE(bits & (1u << k30d));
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

// --- RAM 양자화 (uint16) ---

void test_quantize_round_trip_within_half_step() {
  // 항목별 해상도: 온도·습도·CO·VOC·NOx 0.01, PM·HCHO 0.1, CO2 1
  const float step[kItems] = {0.01f, 0.01f, 0.1f, 1.0f, 0.1f, 0.01f, 0.1f, 0.01f, 0.01f, 0.1f};
  const float samples[] = {0.0f, 0.004f, 1.234567f, 21.37f, 99.99f, 123.456f, 499.9f};
  for (int k = 0; k < kItems; ++k) {
    for (float v : samples) {
      const float back = dequantize(k, quantize(k, v));
      TEST_ASSERT_FLOAT_WITHIN(step[k] / 2 + 1e-4f, v, back);
    }
  }
  TEST_ASSERT_EQUAL_FLOAT(21.37f, dequantize(ui::kTemp, quantize(ui::kTemp, 21.37f)));
}

void test_quantize_nan_and_infinities() {
  for (int k = 0; k < kItems; ++k) {
    TEST_ASSERT_EQUAL_HEX16(kQNan, quantize(k, NAN));
    TEST_ASSERT_TRUE(std::isnan(dequantize(k, kQNan)));
    TEST_ASSERT_EQUAL_HEX16(kQMax, quantize(k, INFINITY));  // NaN 표시와 겹치지 않음
    TEST_ASSERT_EQUAL_HEX16(0, quantize(k, -INFINITY));
  }
}

void test_quantize_ranges_cover_sensor_ranges_and_clamp() {
  // 센서 범위가 넘치지 않음: SHT45 −45~130°C, 습도 0~100, PM·HCHO 0~1000, CO2 0~40000, CO 0~500, 지수 1~500
  TEST_ASSERT_TRUE(quantMin(ui::kTemp) <= -45.0f && quantMax(ui::kTemp) >= 130.0f);
  TEST_ASSERT_TRUE(quantMax(ui::kRh) >= 100.0f);
  TEST_ASSERT_TRUE(quantMax(ui::kPm1) >= 1000.0f && quantMax(ui::kPm25) >= 1000.0f && quantMax(ui::kPm10) >= 1000.0f);
  TEST_ASSERT_TRUE(quantMax(ui::kCo2) >= 40000.0f);
  TEST_ASSERT_TRUE(quantMax(ui::kCo) >= 500.0f);
  TEST_ASSERT_TRUE(quantMax(ui::kVoc) >= 500.0f && quantMax(ui::kNox) >= 500.0f);
  TEST_ASSERT_TRUE(quantMax(ui::kHcho) >= 1000.0f);
  for (int k = 0; k < kItems; ++k) TEST_ASSERT_TRUE(quantMin(k) <= 0.0f);
  // 범위 밖은 끝값으로 자름
  TEST_ASSERT_EQUAL_FLOAT(quantMin(ui::kTemp), dequantize(ui::kTemp, quantize(ui::kTemp, -80.0f)));
  TEST_ASSERT_EQUAL_FLOAT(quantMax(ui::kCo2), dequantize(ui::kCo2, quantize(ui::kCo2, 70000.0f)));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dequantize(ui::kPm25, quantize(ui::kPm25, -3.0f)));
  TEST_ASSERT_EQUAL_HEX16(kQMax, quantize(ui::kCo2, 65534.4f));
  TEST_ASSERT_EQUAL_HEX16(kQMax, quantize(ui::kCo2, 65535.0f));  // 0xFFFF(NaN)이 되지 않음
}

void test_negative_temperature_and_co2_40000_through_recorder() {
  Recorder r;
  float v[kItems];
  for (float& x : v) x = 1.0f;
  for (int s = 0; s < 60; ++s) {
    v[ui::kTemp] = (s < 30) ? -40.0f : -12.34f;
    v[ui::kCo2] = (s < 30) ? 400.0f : 40000.0f;
    r.add(v, s * 1000u, 0);
  }
  r.add(v, 60000, 0);
  TEST_ASSERT_EQUAL(1, r.size(k1h));
  const Point t = r.at(k1h, ui::kTemp, 0);
  TEST_ASSERT_FLOAT_WITHIN(0.005f + 1e-4f, (-40.0f - 12.34f) / 2, t.avg);
  TEST_ASSERT_EQUAL_FLOAT(-40.0f, t.min);
  TEST_ASSERT_EQUAL_FLOAT(-12.34f, t.max);
  const Point c = r.at(k1h, ui::kCo2, 0);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 20200.0f, c.avg);
  TEST_ASSERT_EQUAL_FLOAT(400.0f, c.min);
  TEST_ASSERT_EQUAL_FLOAT(40000.0f, c.max);
  TEST_ASSERT_TRUE(c.min <= c.avg && c.avg <= c.max);
}

void test_tier_ring_wraps_with_one_head() {
  Tier<3> t;
  Point pts[kItems];
  for (int n = 1; n <= 5; ++n) {
    for (int k = 0; k < kItems; ++k) pts[k] = Point(static_cast<float>(n * 10 + k), 0, 100);
    if (n == 4) t.pushEmpty();
    else t.push(pts);
  }
  TEST_ASSERT_EQUAL(3, t.size());
  TEST_ASSERT_EQUAL_FLOAT(30 + ui::kCo2, t.at(ui::kCo2, 0).avg);  // 1·2는 밀려남
  TEST_ASSERT_FALSE(t.at(ui::kCo2, 1).valid());
  TEST_ASSERT_EQUAL_FLOAT(50 + ui::kHcho, t.at(ui::kHcho, 2).avg);
  t.clear();
  TEST_ASSERT_EQUAL(0, t.size());
}

void test_restored_record_reads_back_within_tolerance() {
  Recorder r;
  Record a;
  a.epoch = kEpoch0;
  for (int i = 0; i < kItems; ++i) a.p[i] = Point{12.3456f + i, 10.001f + i, 15.009f + i};
  a.p[ui::kTemp] = Point{-5.555f, -45.0f, 129.99f};
  a.p[ui::kNox] = Point();
  r.restore(k24h, a);
  const Point t = r.at(k24h, ui::kTemp, 0);
  TEST_ASSERT_FLOAT_WITHIN(0.0051f, -5.555f, t.avg);
  TEST_ASSERT_FLOAT_WITHIN(0.0051f, -45.0f, t.min);
  TEST_ASSERT_FLOAT_WITHIN(0.0051f, 129.99f, t.max);
  TEST_ASSERT_FLOAT_WITHIN(0.051f, 12.3456f + ui::kPm25, r.at(k24h, ui::kPm25, 0).avg);
  TEST_ASSERT_FALSE(r.at(k24h, ui::kNox, 0).valid());
  TEST_ASSERT_TRUE(std::isnan(r.at(k24h, ui::kNox, 0).min));
}

// --- 기록 파일 정리 (가짜 파일) ---

namespace {

class FakeFs : public FileIo {
 public:
  std::map<std::string, std::vector<uint8_t>> files;
  int fail_write_after = -1;   // 이 바이트 수를 넘기면 쓰기 실패
  bool fail_rename = false;    // 모든 이름 바꾸기 실패
  bool rename_needs_free = false;  // 대상이 있으면 이름 바꾸기 실패 (지우고 다시 하는 길 시험)
  size_t max_chunk = 0;

  bool openRead(const char* path, size_t* size) override {
    auto it = files.find(path);
    if (it == files.end()) return false;
    rpath_ = path;
    rpos_ = 0;
    *size = it->second.size();
    return true;
  }
  bool seekRead(size_t pos) override {
    if (pos > files[rpath_].size()) return false;
    rpos_ = pos;
    return true;
  }
  size_t read(uint8_t* buf, size_t n) override {
    const std::vector<uint8_t>& f = files[rpath_];
    size_t k = 0;
    while (k < n && rpos_ < f.size()) buf[k++] = f[rpos_++];
    if (n > max_chunk) max_chunk = n;
    return k;
  }
  void closeRead() override { rpath_.clear(); }
  bool openWrite(const char* path) override {
    wpath_ = path;
    files[wpath_].clear();
    return true;
  }
  size_t write(const uint8_t* buf, size_t n) override {
    std::vector<uint8_t>& f = files[wpath_];
    if (fail_write_after >= 0 && f.size() + n > static_cast<size_t>(fail_write_after)) return 0;
    f.insert(f.end(), buf, buf + n);
    return n;
  }
  void closeWrite() override { wpath_.clear(); }
  bool exists(const char* path) override { return files.count(path) != 0; }
  bool remove(const char* path) override { return files.erase(path) != 0; }
  bool rename(const char* from, const char* to) override {
    if (fail_rename || !files.count(from)) return false;
    if (rename_needs_free && files.count(to)) return false;
    files[to] = files[from];
    files.erase(from);
    return true;
  }

 private:
  std::string rpath_, wpath_;
  size_t rpos_ = 0;
};

// 기록 n개 (각 레코드의 첫 바이트 = 번호, 나머지는 번호로 채움) + 덜 쓴 꼬리 tail바이트
std::vector<uint8_t> makeRecords(size_t n, size_t tail = 0) {
  std::vector<uint8_t> v;
  for (size_t i = 0; i < n; ++i)
    for (size_t b = 0; b < kRecordSize; ++b) v.push_back(static_cast<uint8_t>(i + b));
  for (size_t b = 0; b < tail; ++b) v.push_back(0xEE);
  return v;
}

}  // namespace

void test_compact_not_needed_until_twice_keep() {
  FakeFs fs;
  uint8_t buf[100];
  TEST_ASSERT_EQUAL(static_cast<int>(CompactResult::kNotNeeded),
                    static_cast<int>(compactRecords(fs, "/h.bin", "/h.tmp", kRecordSize, 5, buf, sizeof buf)));
  fs.files["/h.bin"] = makeRecords(10);
  size_t before = 0, after = 0;
  TEST_ASSERT_EQUAL(static_cast<int>(CompactResult::kNotNeeded),
                    static_cast<int>(compactRecords(fs, "/h.bin", "/h.tmp", kRecordSize, 5, buf, sizeof buf, &before, &after)));
  TEST_ASSERT_EQUAL(10, before);
  TEST_ASSERT_EQUAL(10 * kRecordSize, fs.files["/h.bin"].size());
}

void test_compact_keeps_last_records_with_small_buffer() {
  FakeFs fs;
  fs.files["/h.bin"] = makeRecords(11, 7);  // 2·5 초과, 끝에 덜 쓴 7바이트
  const std::vector<uint8_t> all = fs.files["/h.bin"];
  uint8_t buf[100];  // 레코드(132B)보다 작은 버퍼로 나눠 복사
  size_t before = 0, after = 0;
  TEST_ASSERT_EQUAL(static_cast<int>(CompactResult::kDone),
                    static_cast<int>(compactRecords(fs, "/h.bin", "/h.tmp", kRecordSize, 5, buf, sizeof buf, &before, &after)));
  TEST_ASSERT_EQUAL(11, before);
  TEST_ASSERT_EQUAL(5, after);
  TEST_ASSERT_LESS_OR_EQUAL(sizeof buf, fs.max_chunk);
  const std::vector<uint8_t>& got = fs.files["/h.bin"];
  TEST_ASSERT_EQUAL(5 * kRecordSize, got.size());
  TEST_ASSERT_EQUAL_MEMORY(all.data() + 6 * kRecordSize, got.data(), got.size());
  TEST_ASSERT_FALSE(fs.exists("/h.tmp"));
}

void test_compact_real_records_still_decode() {
  FakeFs fs;
  std::vector<uint8_t> v;
  for (int i = 0; i < 1000; ++i) {  // 2 × 보관 432개를 넘게
    Record a;
    a.epoch = kEpoch0 + i * 600u;
    for (int k = 0; k < kItems; ++k) a.p[k] = Point(static_cast<float>(i), 0, 1000);
    uint8_t b[kRecordSize];
    encodeRecord(a, b);
    v.insert(v.end(), b, b + kRecordSize);
  }
  fs.files["/h24.bin"] = v;
  uint8_t buf[512];
  TEST_ASSERT_EQUAL(static_cast<int>(CompactResult::kDone),
                    static_cast<int>(compactRecords(fs, "/h24.bin", "/h24.tmp", kRecordSize,
                                                    Recorder::capacity(k24h), buf, sizeof buf)));
  const std::vector<uint8_t>& got = fs.files["/h24.bin"];
  TEST_ASSERT_EQUAL(432 * kRecordSize, got.size());  // 3일분 남김
  Record first, last;
  TEST_ASSERT_TRUE(decodeRecord(got.data(), &first));
  TEST_ASSERT_TRUE(decodeRecord(got.data() + 431 * kRecordSize, &last));
  TEST_ASSERT_EQUAL_FLOAT(568.0f, first.p[0].avg);
  TEST_ASSERT_EQUAL_FLOAT(999.0f, last.p[0].avg);
}

void test_compact_write_failure_keeps_original() {
  FakeFs fs;
  fs.files["/h.bin"] = makeRecords(12);
  const std::vector<uint8_t> all = fs.files["/h.bin"];
  fs.fail_write_after = 300;
  uint8_t buf[128];
  TEST_ASSERT_EQUAL(static_cast<int>(CompactResult::kWriteFail),
                    static_cast<int>(compactRecords(fs, "/h.bin", "/h.tmp", kRecordSize, 5, buf, sizeof buf)));
  TEST_ASSERT_TRUE(fs.files["/h.bin"] == all);
  TEST_ASSERT_FALSE(fs.exists("/h.tmp"));
}

void test_compact_rename_fallback_and_recovery() {
  // 대상이 있으면 이름 바꾸기가 안 되는 파일 시스템: 지우고 다시
  FakeFs fs;
  fs.rename_needs_free = true;
  fs.files["/h.bin"] = makeRecords(12);
  uint8_t buf[128];
  TEST_ASSERT_EQUAL(static_cast<int>(CompactResult::kDone),
                    static_cast<int>(compactRecords(fs, "/h.bin", "/h.tmp", kRecordSize, 5, buf, sizeof buf)));
  TEST_ASSERT_EQUAL(5 * kRecordSize, fs.files["/h.bin"].size());

  // 이름 바꾸기가 끝내 실패 → 원래 파일은 없고 임시 파일에 기록이 남음 → 다음 정리 때 되살림
  FakeFs g;
  g.fail_rename = true;
  g.rename_needs_free = true;
  g.files["/h.bin"] = makeRecords(12);
  TEST_ASSERT_EQUAL(static_cast<int>(CompactResult::kRenameFail),
                    static_cast<int>(compactRecords(g, "/h.bin", "/h.tmp", kRecordSize, 5, buf, sizeof buf)));
  TEST_ASSERT_FALSE(g.exists("/h.bin"));
  TEST_ASSERT_EQUAL(5 * kRecordSize, g.files["/h.tmp"].size());
  g.fail_rename = false;
  size_t before = 0;
  TEST_ASSERT_EQUAL(static_cast<int>(CompactResult::kNotNeeded),
                    static_cast<int>(compactRecords(g, "/h.bin", "/h.tmp", kRecordSize, 5, buf, sizeof buf, &before)));
  TEST_ASSERT_EQUAL(5, before);
  TEST_ASSERT_TRUE(g.exists("/h.bin"));
  TEST_ASSERT_FALSE(g.exists("/h.tmp"));
}

// 보관 분량 (그래프 시간 이동, DEC-UI-40): 한 화면의 배수, 보관 − 한 화면은 반 화면의 배수 (이동 끝이 딱 맞게)
void test_capacity_is_multiple_of_view() {
  const int cap[kPeriodCount] = {360, 360, 432, 180};  // B8: 10분 60분·1시간 6시간
  for (int p = 0; p < kPeriodCount; ++p) {
    const PeriodInfo& pi = periodInfo(p);
    TEST_ASSERT_EQUAL(cap[p], pi.capacity);
    TEST_ASSERT_EQUAL(cap[p], static_cast<int>(Recorder::capacity(p)));
    TEST_ASSERT_EQUAL(0, pi.capacity % pi.points);
    TEST_ASSERT_EQUAL(0, (pi.capacity - pi.points) % (pi.points / 2));
  }
  // 예산: 점 버퍼 60B × 1332점은 단마다 따로 할당 (0.3.2), Recorder 객체는 누적기·Record만
  TEST_ASSERT_TRUE(sizeof(Recorder) < 8u * 1024u);
}

// 단 버퍼 할당기 (0.3.2): 펌웨어는 IRAM 먼저. 네 단 = 4번, 합 1332점 × 60B
namespace {
size_t g_alloc_n = 0, g_alloc_bytes = 0, g_free_n = 0;
void* countingAlloc(size_t b) {
  ++g_alloc_n;
  g_alloc_bytes += b;
  return malloc(b);
}
void countingFree(void* p) {
  ++g_free_n;
  free(p);
}
void* failingAlloc(size_t) { return nullptr; }
}  // namespace

void test_tier_allocator_counts_four_buffers() {
  g_alloc_n = g_alloc_bytes = g_free_n = 0;
  hist::setTierAllocator(countingAlloc, countingFree);
  {
    Recorder* r = new Recorder();
    TEST_ASSERT_TRUE(r->tiersOk());
    TEST_ASSERT_EQUAL(4, g_alloc_n);
    TEST_ASSERT_EQUAL(Recorder::kTierBytes, g_alloc_bytes);
    TEST_ASSERT_EQUAL(1332u * 60u, g_alloc_bytes);
    delete r;
  }
  TEST_ASSERT_EQUAL(4, g_free_n);
  hist::setTierAllocator(nullptr, nullptr);
}

// 할당 실패: 그 단은 비어 있는 채로, 넣어도 죽지 않음
void test_tier_alloc_failure_is_safe() {
  hist::setTierAllocator(failingAlloc, nullptr);
  Recorder* r = new Recorder();
  hist::setTierAllocator(nullptr, nullptr);
  TEST_ASSERT_FALSE(r->tiersOk());
  float v[kItems];
  for (int k = 0; k < kItems; ++k) v[k] = 10.0f;
  for (uint32_t s = 0; s <= 3600; ++s) r->add(v, s * 1000u, 0);
  for (int p = 0; p < hist::kPeriodCount; ++p) TEST_ASSERT_EQUAL(0, r->size(p));
  TEST_ASSERT_TRUE(r->pushed(hist::k10m) > 0);
  TEST_ASSERT_FALSE(r->at(hist::k10m, 0, 0).valid());
  delete r;
}

// 32비트 묶음 저장: 항목 10개 × 평균·최소·최대가 섞이지 않음 (홀짝 칸)
void test_packed_storage_keeps_every_field() {
  hist::Tier<4> t;
  Point pts[kItems];
  for (int k = 0; k < kItems; ++k) pts[k] = Point(10.0f + k, 1.0f + k, 50.0f + k);
  t.push(pts);
  t.pushEmpty();
  t.push(pts);
  TEST_ASSERT_EQUAL(3, t.size());
  for (int k = 0; k < kItems; ++k) {
    const Point a = t.at(k, 0);
    TEST_ASSERT_FLOAT_WITHIN(0.06f, 10.0f + k, a.avg);
    TEST_ASSERT_FLOAT_WITHIN(0.06f, 1.0f + k, a.min);
    TEST_ASSERT_FLOAT_WITHIN(0.06f, 50.0f + k, a.max);
    TEST_ASSERT_FALSE(t.at(k, 1).valid());
    TEST_ASSERT_FLOAT_WITHIN(0.06f, 50.0f + k, t.at(k, 2).max);
  }
  TEST_ASSERT_FALSE(t.at(0, 3).valid());  // size 밖
}

// 옛 펌웨어 기록 파일(24시간 144개 남김)을 그대로 읽어 3일 링을 채우기 시작 (형식 같음, 마이그레이션 없음)
void test_restore_old_short_file_then_grow() {
  Recorder r;
  for (int i = 0; i < 288; ++i) {  // 옛 파일 최대 2 × 144
    Record a;
    a.epoch = kEpoch0 + i * 600u;
    for (int k = 0; k < kItems; ++k) a.p[k] = Point(static_cast<float>(i), 0, 1000);
    r.restore(k24h, a);
  }
  r.finishRestore();
  TEST_ASSERT_EQUAL(288, r.size(k24h));  // 예전엔 144에서 잘렸음
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.at(k24h, 0, 0).avg);
  TEST_ASSERT_EQUAL_FLOAT(287.0f, r.at(k24h, 0, 287).avg);
}

// 0.3.0 이하 /h1.bin (최대 2 × 240, 형식 같음)을 그대로 읽고, 6시간(360) 링에서 멈춤 (B8)
void test_restore_old_h1_file_then_hold_six_hours() {
  Recorder r;
  for (int i = 0; i < 480; ++i) {
    Record a;
    a.epoch = kEpoch0 + i * 60u;
    for (int k = 0; k < kItems; ++k) a.p[k] = Point(static_cast<float>(i), 0, 1000);
    r.restore(k1h, a);
  }
  r.finishRestore();
  TEST_ASSERT_EQUAL(360, r.size(k1h));
  TEST_ASSERT_EQUAL_FLOAT(120.0f, r.at(k1h, 0, 0).avg);  // 가장 오래된 120개는 밀려남
  TEST_ASSERT_EQUAL_FLOAT(479.0f, r.at(k1h, 0, 359).avg);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_tier_allocator_counts_four_buffers);
  RUN_TEST(test_tier_alloc_failure_is_safe);
  RUN_TEST(test_packed_storage_keeps_every_field);
  RUN_TEST(test_restore_old_h1_file_then_hold_six_hours);
  RUN_TEST(test_minute_point_has_avg_min_max_and_skips_nan);
  RUN_TEST(test_ten_second_points_for_10m_graph);
  RUN_TEST(test_ten_minutes_make_one_24h_point_and_record);
  RUN_TEST(test_four_hours_make_one_30d_point);
  RUN_TEST(test_stalled_loop_fills_empty_minutes);
  RUN_TEST(test_minute_batch_of_ten_with_epochs);
  RUN_TEST(test_restore_minute_points_after_reboot);
  RUN_TEST(test_restore_regroups_ten_minute_points_into_30d);
  RUN_TEST(test_partial_slot_closes_when_next_slot_starts);
  RUN_TEST(test_fragments_from_many_boots_fill_one_slot);
  RUN_TEST(test_slot_with_too_few_points_is_dropped);
  RUN_TEST(test_full_slot_closes_at_24_and_ignores_extra);
  RUN_TEST(test_old_unaligned_30d_point_covers_its_slot);
  RUN_TEST(test_unknown_time_falls_back_to_24_in_a_row);
  RUN_TEST(test_unknown_time_fragment_dropped_when_time_arrives);
  RUN_TEST(test_record_encode_decode_and_crc);
  RUN_TEST(test_restore_with_epochs_leaves_off_time_empty);
  RUN_TEST(test_restore_without_time_marks_boot_boundary_once);
  RUN_TEST(test_long_off_time_caps_gap_at_capacity);
  RUN_TEST(test_clock_jump_backwards_adds_no_gap);
  RUN_TEST(test_quantize_round_trip_within_half_step);
  RUN_TEST(test_quantize_nan_and_infinities);
  RUN_TEST(test_quantize_ranges_cover_sensor_ranges_and_clamp);
  RUN_TEST(test_negative_temperature_and_co2_40000_through_recorder);
  RUN_TEST(test_tier_ring_wraps_with_one_head);
  RUN_TEST(test_restored_record_reads_back_within_tolerance);
  RUN_TEST(test_compact_not_needed_until_twice_keep);
  RUN_TEST(test_compact_keeps_last_records_with_small_buffer);
  RUN_TEST(test_compact_real_records_still_decode);
  RUN_TEST(test_compact_write_failure_keeps_original);
  RUN_TEST(test_compact_rename_fallback_and_recovery);
  RUN_TEST(test_capacity_is_multiple_of_view);
  RUN_TEST(test_restore_old_short_file_then_grow);
  return UNITY_END();
}
