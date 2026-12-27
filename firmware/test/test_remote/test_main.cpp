// lib/remote 원격 제어 규칙 (0.4.2 사용자 2026-12-27)
#include <string.h>
#include <unity.h>

#include <initializer_list>

#include "remote.h"

using namespace remote;

void setUp() {}
void tearDown() {}

static Effect planOk(Cmd c, uint32_t hold_s = 0, int value = -1, uint8_t active = 0) {
  Request r;
  r.cmd = c;
  r.hold_s = hold_s;
  r.value = value;
  Effect e;
  TEST_ASSERT_TRUE(plan(r, active, &e) == Check::Ok);
  return e;
}

static bool planBad(Cmd c, uint32_t hold_s, int value = -1) {
  Request r;
  r.cmd = c;
  r.hold_s = hold_s;
  r.value = value;
  Effect e;
  return plan(r, 0, &e) == Check::BadValue;
}

// 이름 <-> 명령, 넣지 않은 명령은 없음
void test_names() {
  for (int i = 1; i < kCmdCount; ++i) {
    Cmd c;
    TEST_ASSERT_TRUE(cmdFromName(cmdName(static_cast<Cmd>(i)), &c));
    TEST_ASSERT_EQUAL(i, static_cast<int>(c));
  }
  Cmd c;
  for (const char* n : {"", "scd41_frc", "frc", "factory_reset", "scd41_factory_reset", "reboot", "token", "wifi",
                        "SEN68_STOP"})
    TEST_ASSERT_FALSE_MESSAGE(cmdFromName(n, &c), n);
  TEST_ASSERT_FALSE(cmdFromName(nullptr, &c));
  TEST_ASSERT_EQUAL_STRING("wifi_quiet", holdName(kWifiQuiet));
}

// 시간: 기본 60초, 최대 300초. Wi-Fi 기본 10초, 최대 20초. 밝기 0~100 필수
void test_plan_ranges() {
  TEST_ASSERT_EQUAL_UINT32(60000, planOk(Cmd::Sen68Stop).hold_ms);
  TEST_ASSERT_EQUAL_UINT32(300000, planOk(Cmd::Scd41Stop, 300).hold_ms);
  TEST_ASSERT_EQUAL_UINT32(1000, planOk(Cmd::Sht45Stop, 1).hold_ms);
  TEST_ASSERT_TRUE(planBad(Cmd::Sen68Stop, 301));
  TEST_ASSERT_EQUAL_UINT32(10000, planOk(Cmd::WifiQuiet).hold_ms);
  TEST_ASSERT_EQUAL_UINT32(20000, planOk(Cmd::WifiQuiet, 20).hold_ms);
  TEST_ASSERT_TRUE(planBad(Cmd::WifiQuiet, 21));
  TEST_ASSERT_EQUAL(0, planOk(Cmd::Brightness, 0, 0).value);
  TEST_ASSERT_EQUAL(100, planOk(Cmd::Brightness, 0, 100).value);
  TEST_ASSERT_TRUE(planBad(Cmd::Brightness, 0, -1));
  TEST_ASSERT_TRUE(planBad(Cmd::Brightness, 0, 101));
  TEST_ASSERT_EQUAL(1, planOk(Cmd::ScreenOn).value);
  TEST_ASSERT_EQUAL(0, planOk(Cmd::ScreenOff).value);
  TEST_ASSERT_EQUAL(holdBit(kScreen), planOk(Cmd::ScreenOff).begin);
  TEST_ASSERT_TRUE(planBad(Cmd::None, 0));
  // 한 번 동작은 임시 상태 없음
  const Effect e = planOk(Cmd::Sen68FanClean);
  TEST_ASSERT_EQUAL(0, e.begin);
  TEST_ASSERT_TRUE(e.oneshot == Cmd::Sen68FanClean);
  TEST_ASSERT_TRUE(planOk(Cmd::Sht45Heat).oneshot == Cmd::Sht45Heat);
  TEST_ASSERT_TRUE(planOk(Cmd::Scd41SelfTest).oneshot == Cmd::Scd41SelfTest);
  // start는 켜진 것만 끝냄
  TEST_ASSERT_EQUAL(0, planOk(Cmd::Sen68Start).end);
  TEST_ASSERT_EQUAL(holdBit(kSen68Stop), planOk(Cmd::Sen68Start, 0, -1, holdBit(kSen68Stop) | holdBit(kScreen)).end);
  TEST_ASSERT_EQUAL(holdBit(kSen68Stop) | holdBit(kScreen), planOk(Cmd::Release, 0, -1, holdBit(kSen68Stop) | holdBit(kScreen)).end);
}

// 시작·다시 보내면 시간만 새로·저절로 끝 (millis 넘침에도)·release·남은 초·이름
void test_controller_hold_and_expire() {
  Controller c;
  uint32_t t = 0xFFFFFFFFu - 30000u;
  c.commit(planOk(Cmd::Sen68Stop, 60), t);
  c.commit(planOk(Cmd::Brightness, 10, 30), t);
  TEST_ASSERT_EQUAL(holdBit(kSen68Stop) | holdBit(kBrightness), c.activeMask());
  TEST_ASSERT_EQUAL(30, c.value(kBrightness));
  TEST_ASSERT_EQUAL_UINT32(60, c.leftS(t));
  char names[64];
  c.activeNames(names, sizeof names);
  TEST_ASSERT_EQUAL_STRING("sen68_stop,brightness", names);
  TEST_ASSERT_EQUAL(0, c.expire(t + 9999));
  TEST_ASSERT_EQUAL(holdBit(kBrightness), c.expire(t + 10000));
  TEST_ASSERT_EQUAL(holdBit(kSen68Stop), c.activeMask());
  c.commit(planOk(Cmd::Sen68Stop, 30), t + 50000);  // 다시: 시간만 새로 (끝 = 80초)
  TEST_ASSERT_EQUAL(0, c.expire(t + 60000));
  TEST_ASSERT_EQUAL_UINT32(20, c.leftS(t + 60000));
  TEST_ASSERT_EQUAL(holdBit(kSen68Stop), c.expire(t + 80000));
  TEST_ASSERT_EQUAL(0, c.activeMask());
  TEST_ASSERT_EQUAL_UINT32(0, c.leftS(t + 80000));
  // start·release
  c.commit(planOk(Cmd::Scd41Stop), t);
  c.commit(planOk(Cmd::Sht45Stop), t);
  c.commit(planOk(Cmd::Scd41Start, 0, -1, c.activeMask()), t + 100);
  TEST_ASSERT_EQUAL(holdBit(kSht45Stop), c.activeMask());
  c.commit(planOk(Cmd::ScreenOn), t);
  TEST_ASSERT_EQUAL(holdBit(kSht45Stop) | holdBit(kScreen), c.releaseAll());
  TEST_ASSERT_EQUAL(0, c.activeMask());
  TEST_ASSERT_EQUAL(0, c.releaseAll());
  // 이름 버퍼가 모자라도 넘치지 않음
  c.commit(planOk(Cmd::WifiQuiet), t);
  c.commit(planOk(Cmd::Sen68Stop), t);
  char small[12];
  c.activeNames(small, sizeof small);
  TEST_ASSERT_EQUAL_STRING("sen68_stop", small);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_names);
  RUN_TEST(test_plan_ranges);
  RUN_TEST(test_controller_hold_and_expire);
  return UNITY_END();
}
