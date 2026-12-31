// lib/st_ntp: 직결 시각 받기 순서 NTP → 일부러 틀린 시각 → 추정 (exp/st-ntp, 사용자 2026-12-28 "응 그 순서대로 만들어줘")
#include <string.h>
#include <unity.h>

#include "st_ntp.h"

using namespace stntp;

static const uint32_t kBuild = 1798416000u;  // 2026-12-28 근처
static const uint32_t kHi = 0x12345678u, kLo = 0x9ABCDEF0u;

void setUp() {}
void tearDown() {}

static void put32(uint8_t* p, uint32_t v) {
  p[0] = v >> 24;
  p[1] = v >> 16;
  p[2] = v >> 8;
  p[3] = v;
}
// 서버 응답 흉내: LI 0, VN 4, mode 4, stratum 1, originate = nonce, transmit = unix
static void reply(uint8_t* p, uint32_t unix_epoch) {
  memset(p, 0, kPacketLen);
  p[0] = (0 << 6) | (4 << 3) | 4;
  p[1] = 1;
  put32(p + 24, kHi);
  put32(p + 28, kLo);
  put32(p + 40, static_cast<uint32_t>(static_cast<uint64_t>(unix_epoch) + kUnixFromNtp));
}

void test_request_layout() {
  uint8_t q[kPacketLen];
  buildRequest(q, kHi, kLo);
  TEST_ASSERT_EQUAL_HEX8(0x23, q[0]);  // LI 0, VN 4, client
  for (int i = 1; i < 40; ++i) TEST_ASSERT_EQUAL_UINT8(0, q[i]);  // 우리 시각은 안 보냄
  TEST_ASSERT_EQUAL_HEX8(0x12, q[40]);
  TEST_ASSERT_EQUAL_HEX8(0xF0, q[47]);
}

void test_parse_ok_and_era() {
  uint8_t p[kPacketLen];
  uint32_t e = 0;
  reply(p, kBuild + 3600);
  TEST_ASSERT_EQUAL(Check::Ok, parse(p, sizeof p, kHi, kLo, kBuild, &e));
  TEST_ASSERT_EQUAL_UINT32(kBuild + 3600, e);
  // 2036-02-07 넘김 (NTP 초가 다시 작은 값): 2040-01-01 = 2208988800 유닉스
  reply(p, 2208988800u);
  TEST_ASSERT_TRUE(p[40] < 0x80);  // 칸 값의 위 비트가 0 (넘어감)
  TEST_ASSERT_EQUAL(Check::Ok, parse(p, sizeof p, kHi, kLo, 2100000000u, &e));
  TEST_ASSERT_EQUAL_UINT32(2208988800u, e);
}

void test_parse_rejects() {
  uint8_t p[kPacketLen];
  uint32_t e = 7;
  reply(p, kBuild + 10);
  TEST_ASSERT_EQUAL(Check::Short, parse(p, 47, kHi, kLo, kBuild, &e));
  TEST_ASSERT_EQUAL(Check::Short, parse(nullptr, 48, kHi, kLo, kBuild, &e));
  uint8_t q[kPacketLen];
  memcpy(q, p, sizeof q);
  q[0] = (0 << 6) | (4 << 3) | 3;  // client 모드 (우리 요청이 되돌아옴)
  TEST_ASSERT_EQUAL(Check::NotServer, parse(q, sizeof q, kHi, kLo, kBuild, &e));
  memcpy(q, p, sizeof q);
  q[0] = (0 << 6) | (2 << 3) | 4;
  TEST_ASSERT_EQUAL(Check::BadVersion, parse(q, sizeof q, kHi, kLo, kBuild, &e));
  memcpy(q, p, sizeof q);
  q[0] = (3 << 6) | (4 << 3) | 4;  // LI 3
  TEST_ASSERT_EQUAL(Check::Unsynced, parse(q, sizeof q, kHi, kLo, kBuild, &e));
  memcpy(q, p, sizeof q);
  q[1] = 0;  // kiss-o'-death
  TEST_ASSERT_EQUAL(Check::KissOfDeath, parse(q, sizeof q, kHi, kLo, kBuild, &e));
  memcpy(q, p, sizeof q);
  q[1] = 16;
  TEST_ASSERT_EQUAL(Check::BadStratum, parse(q, sizeof q, kHi, kLo, kBuild, &e));
  TEST_ASSERT_EQUAL(Check::OriginMismatch, parse(p, sizeof p, kHi, kLo + 1, kBuild, &e));
  reply(q, kBuild - 1);  // 빌드 날짜 앞
  TEST_ASSERT_EQUAL(Check::OutOfRange, parse(q, sizeof q, kHi, kLo, kBuild, &e));
  reply(q, kBuild + kSpanS + 1);  // 20년 넘음
  TEST_ASSERT_EQUAL(Check::OutOfRange, parse(q, sizeof q, kHi, kLo, kBuild, &e));
  TEST_ASSERT_EQUAL_UINT32(7, e);  // 실패하면 안 건드림
  TEST_ASSERT_EQUAL_STRING("kiss_of_death", checkKey(Check::KissOfDeath));
}

// 직결을 쓰지 않으면 (허브 방식·자동에서 허브·직결 끔) 어떤 시각에도 요청하지 않음
// 초 아래와 왕복 절반을 더한 학습 표본, 왕복이 길면 안 씀
void test_drift_ref() {
  uint8_t p[kPacketLen];
  uint32_t e = 0;
  double f = 0, ref = 0;
  reply(p, kBuild + 10);
  put32(p + 44, 0x40000000u);  // 0.25초
  TEST_ASSERT_EQUAL(Check::Ok, parse(p, sizeof p, kHi, kLo, kBuild, &e, &f));
  TEST_ASSERT_TRUE(f == 0.25);
  TEST_ASSERT_TRUE(driftRef(e, f, 40000, &ref));
  TEST_ASSERT_FLOAT_WITHIN(1e-4, 10.27, ref - kBuild);
  TEST_ASSERT_TRUE(driftRef(e, f, kSampleMaxRttUs, &ref));
  TEST_ASSERT_FALSE(driftRef(e, f, kSampleMaxRttUs + 1, &ref));
}

// 시계 밀림을 배우는 동안은 1시간마다, 다 배우면 12시간마다. 실패 간격은 그대로
void test_plan_learning_hourly() {
  Plan p;
  p.began();
  p.finished(1000, true, true);
  TEST_ASSERT_FALSE(p.due(1000 + kLearnPeriodMs - 1, true));
  TEST_ASSERT_TRUE(p.due(1000 + kLearnPeriodMs, true));
  p.finished(2000, true, false);
  TEST_ASSERT_EQUAL_UINT32(kPeriodMs, p.nextInMs(2000));
  p.finished(3000, false, true);
  TEST_ASSERT_EQUAL_UINT32(kRetryFirstMs, p.nextInMs(3000));
}

void test_plan_never_without_direct() {
  Plan p;
  for (uint32_t ms = 0; ms < 3u * kPeriodMs; ms += 60000) TEST_ASSERT_FALSE(p.due(ms, false));
  TEST_ASSERT_EQUAL_UINT32(0, p.requests());
  // 직결을 쓰다가 그만두면 예정 시각이 지나도 안 보냄
  TEST_ASSERT_TRUE(p.due(0, true));
  p.began();
  p.finished(1000, true);
  TEST_ASSERT_FALSE(p.due(1000 + kPeriodMs, false));
}

// 시작 직전 한 번 + 12시간마다, 요청 중엔 또 안 보냄
void test_plan_start_then_daily() {
  Plan p;
  TEST_ASSERT_TRUE(p.due(5000, true));
  p.began();
  TEST_ASSERT_TRUE(p.busy());
  TEST_ASSERT_FALSE(p.due(5001, true));
  p.finished(7000, true);
  TEST_ASSERT_TRUE(p.lastOk());
  TEST_ASSERT_FALSE(p.due(7000 + kPeriodMs - 1, true));  // 시작 재시도가 몰려도 다시 안 보냄
  TEST_ASSERT_EQUAL_UINT32(1, p.nextInMs(7000 + kPeriodMs - 1));
  TEST_ASSERT_TRUE(p.due(7000 + kPeriodMs, true));
  TEST_ASSERT_EQUAL_UINT32(1, p.requests());
}

// 실패하면 5분 → 10분 → … → 6시간에서 멈춤. 성공하면 다시 12시간
void test_plan_backoff() {
  Plan p;
  uint32_t now = 0;
  uint32_t expect = kRetryFirstMs;
  for (int i = 0; i < 12; ++i) {
    TEST_ASSERT_TRUE(p.due(now, true));
    p.began();
    p.finished(now, false);
    TEST_ASSERT_FALSE(p.due(now + expect - 1, true));
    TEST_ASSERT_EQUAL_UINT32(expect, p.nextInMs(now));
    now += expect;
    expect = expect >= kRetryMaxMs / 2 ? kRetryMaxMs : expect * 2;
  }
  TEST_ASSERT_EQUAL_UINT32(kRetryMaxMs, p.nextInMs(now - kRetryMaxMs));
  p.began();
  p.finished(now, true);
  TEST_ASSERT_EQUAL_UINT32(kPeriodMs, p.nextInMs(now));
  p.began();
  p.finished(now + kPeriodMs, false);  // 성공 뒤 첫 실패는 다시 5분부터
  TEST_ASSERT_EQUAL_UINT32(kRetryFirstMs, p.nextInMs(now + kPeriodMs));
}

// 일부러 오래된 시각: 확정이 아닐 때 부팅마다 한 번만, 아는 시각 − 7일
void test_fake_once() {
  Fake f;
  uint32_t e = 0;
  TEST_ASSERT_FALSE(f.take(true, kBuild + 100, kBuild, 0, &e));  // 확정이면 안 씀 (NTP 성공 포함)
  TEST_ASSERT_FALSE(f.used());
  TEST_ASSERT_TRUE(f.take(false, kBuild + 100, kBuild, 1000, &e));  // 추정
  TEST_ASSERT_EQUAL_UINT32(kBuild + 100 - kFakeBackS, e);
  for (int i = 0; i < 50; ++i) TEST_ASSERT_FALSE(f.take(false, kBuild + 100, kBuild, 2000 + i, &e));  // 두 번째부터 안 씀
  TEST_ASSERT_FALSE(f.expired(true, 1000 + kFakeMaxMs - 1));
  TEST_ASSERT_TRUE(f.expired(true, 1000 + kFakeMaxMs));
  TEST_ASSERT_FALSE(f.expired(false, 1000 + kFakeMaxMs));  // 서버가 답해 이미 거둠
  Fake g;
  TEST_ASSERT_TRUE(g.take(false, 12, kBuild, 0, &e));  // 모름: 빌드 날짜 기준
  TEST_ASSERT_EQUAL_UINT32(kBuild - kFakeBackS, e);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_request_layout);
  RUN_TEST(test_parse_ok_and_era);
  RUN_TEST(test_parse_rejects);
  RUN_TEST(test_drift_ref);
  RUN_TEST(test_plan_learning_hourly);
  RUN_TEST(test_plan_never_without_direct);
  RUN_TEST(test_plan_start_then_daily);
  RUN_TEST(test_plan_backoff);
  RUN_TEST(test_fake_once);
  return UNITY_END();
}
