// SmartThings 연결 방식 판단 (lib/st_mode, 사용자 2026-12-28 "자동이면 허브 연결을 기본으로 하고, 직결은 차순위로")
#include <unity.h>

#include <initializer_list>

#include <cstring>

#include "settings_model.h"
#include "ui_logic.h"
#include "st_mode.h"
#include "st_select.h"

using namespace st_mode;

void setUp() {}
void tearDown() {}

namespace {
constexpr uint32_t kMin = 60u * 1000;

Inputs ready(uint8_t mode) {
  Inputs in;
  in.mode = mode;
  in.sdk_built = true;
  in.wifi_up = true;
  in.time = Time::Confirmed;
  in.cred_ok = true;
  return in;
}

// 허브가 30초마다 폴링하는 흉내
struct Hub {
  bool ever = false;
  uint32_t last = 0;
  void poll(uint32_t t) { ever = true; last = t; }
  void into(Inputs& in, uint32_t now) const {
    in.hub_ever_polled = ever;
    in.hub_last_poll_ms = last;
    in.hub_online = ever && now - last <= 120000;
  }
};
}  // namespace

void test_mode_constants_match_settings() {
  TEST_ASSERT_EQUAL_UINT8(0, ui::kStModeAuto);
  TEST_ASSERT_EQUAL_UINT8(1, ui::kStModeHub);
  TEST_ASSERT_EQUAL_UINT8(2, ui::kStModeDirect);
  TEST_ASSERT_EQUAL_STRING("자동", modeLabel(ui::kStModeAuto));
  TEST_ASSERT_EQUAL_STRING("직결", modeLabel(ui::kStModeDirect));
  for (int i = 0; i < kDirectCount; ++i) {
    TEST_ASSERT_TRUE(strlen(directKey(static_cast<Direct>(i))) > 0);
    TEST_ASSERT_TRUE(strlen(directLabel(static_cast<Direct>(i))) > 0);
  }
  TEST_ASSERT_EQUAL_STRING("need_cred", directKey(Direct::NeedCred));
  TEST_ASSERT_EQUAL_STRING("error", directKey(Direct::Error));
}

// 1. 허브: 직결 시작 안 함
void test_hub_mode_never_starts() {
  Selector s;
  Inputs in = ready(ui::kStModeHub);
  for (uint32_t t = 0; t < 60 * kMin; t += 10000) {
    const Action a = s.tick(t, in);
    TEST_ASSERT_FALSE(a.start);
    TEST_ASSERT_FALSE(a.send);
  }
  TEST_ASSERT_EQUAL(Direct::Off, s.status().direct);
  TEST_ASSERT_EQUAL(Path::None, s.status().path);
}

// SDK 없는 펌웨어: 직결을 골라도 시작 안 함, '기능 없음', 허브 길
void test_no_sdk_build() {
  Selector s;
  Inputs in = ready(ui::kStModeDirect);
  in.sdk_built = false;
  Hub h;
  h.poll(0);
  h.into(in, 1000);
  const Action a = s.tick(1000, in);
  TEST_ASSERT_FALSE(a.start);
  TEST_ASSERT_EQUAL(Direct::NoSdk, s.status().direct);
  TEST_ASSERT_EQUAL(Path::Hub, s.status().path);
  in.mode = ui::kStModeAuto;
  for (uint32_t t = 0; t < 30 * kMin; t += 10000) TEST_ASSERT_FALSE(s.tick(t, in).start);
}

// 2·5. 직결: 등록 값 → Wi-Fi → 시각 순으로 갖춰지면 시작. 없으면 시도 안 함
void test_direct_waits_for_cred_wifi_time() {
  Selector s;
  Inputs in = ready(ui::kStModeDirect);
  in.cred_ok = false;
  TEST_ASSERT_FALSE(s.tick(0, in).start);
  TEST_ASSERT_EQUAL(Direct::NeedCred, s.status().direct);
  in.cred_ok = true;
  in.wifi_up = false;
  TEST_ASSERT_FALSE(s.tick(1000, in).start);
  TEST_ASSERT_EQUAL(Direct::NoWifi, s.status().direct);
  in.wifi_up = true;
  in.time = Time::Unknown;  // exp/st-server-time: 시각을 몰라도 시작 (서버가 시각을 줌)
  TEST_ASSERT_TRUE(s.tick(3000, in).start);
  TEST_ASSERT_EQUAL(Time::Unknown, s.status().time);
  s.onStartResult(3000, StartResult::Ok);
  in.run = Run::Connecting;
  Action a = s.tick(4000, in);
  TEST_ASSERT_FALSE(a.start);
  TEST_ASSERT_FALSE(a.send);
  TEST_ASSERT_EQUAL(Direct::Connecting, s.status().direct);
  in.run = Run::Connected;
  a = s.tick(5000, in);
  TEST_ASSERT_TRUE(a.send);
  TEST_ASSERT_EQUAL(Direct::Connected, s.status().direct);
  TEST_ASSERT_EQUAL(Path::Direct, s.status().path);
  // Wi-Fi가 끊기면 보내지 않음 (SDK가 다시 접속)
  in.wifi_up = false;
  a = s.tick(6000, in);
  TEST_ASSERT_FALSE(a.send);
  TEST_ASSERT_EQUAL(Direct::NoWifi, s.status().direct);
}

// 5·6. 시작 실패·메모리 부족: 간격을 늘리며 다시 (30초 → 60초 → … 30분)
void test_retry_backoff() {
  Selector s;
  Inputs in = ready(ui::kStModeDirect);
  uint32_t t = 0;
  TEST_ASSERT_TRUE(s.tick(t, in).start);
  s.onStartResult(t, StartResult::NoMemory);
  TEST_ASSERT_EQUAL(Direct::NoMemory, s.status().direct);
  TEST_ASSERT_EQUAL_UINT32(30, s.status().retry_in_s);
  TEST_ASSERT_FALSE(s.tick(t + 29000, in).start);
  TEST_ASSERT_EQUAL(Direct::NoMemory, s.status().direct);
  TEST_ASSERT_EQUAL_UINT32(1, s.status().retry_in_s);
  t += 30000;
  TEST_ASSERT_TRUE(s.tick(t, in).start);
  s.onStartResult(t, StartResult::Fail);
  TEST_ASSERT_EQUAL(Direct::Error, s.status().direct);
  TEST_ASSERT_EQUAL_UINT32(60, s.status().retry_in_s);
  uint32_t gap = 60000;
  for (int i = 0; i < 12; ++i) {
    t += gap;
    TEST_ASSERT_TRUE(s.tick(t, in).start);
    s.onStartResult(t, StartResult::Fail);
    gap = gap * 2 > kRetryMaxMs ? kRetryMaxMs : gap * 2;
    TEST_ASSERT_EQUAL_UINT32(gap / 1000, s.status().retry_in_s);
  }
  TEST_ASSERT_EQUAL_UINT32(kRetryMaxMs / 1000, s.status().retry_in_s);
  t += gap;
  TEST_ASSERT_TRUE(s.tick(t, in).start);
  s.onStartResult(t, StartResult::Ok);  // 성공하면 간격 처음부터
  in.run = Run::Connecting;
  TEST_ASSERT_EQUAL(Direct::Connecting, (s.tick(t + 1, in), s.status().direct));
}

void test_heap_threshold() {
  TEST_ASSERT_TRUE(heapEnough(kMinHeapFree, kMinHeapBlock));
  TEST_ASSERT_FALSE(heapEnough(kMinHeapFree - 1, kMinHeapBlock));
  TEST_ASSERT_FALSE(heapEnough(200000, kMinHeapBlock - 1));
}

// 3. 자동: 허브가 잘 폴링하면 직결 안 함
void test_auto_hub_ok_stays_hub() {
  Selector s;
  Inputs in = ready(ui::kStModeAuto);
  Hub h;
  for (uint32_t t = 0; t < 120 * kMin; t += 10000) {
    if (t % 30000 == 0) h.poll(t);
    h.into(in, t);
    const Action a = s.tick(t, in);
    TEST_ASSERT_FALSE(a.start);
    TEST_ASSERT_FALSE(a.send);
  }
  TEST_ASSERT_EQUAL(Path::Hub, s.status().path);
  TEST_ASSERT_EQUAL(Direct::Off, s.status().direct);
}

// 자동에서 허브를 쓰며 쉴 때: 등록 값 없으면 NeedCred, 있으면 Off. 허브만 고르면 늘 Off
// 폴링 콜백의 millis()가 이번 loop의 now보다 몇 ms 늦어도 허브에 남음 (aqmon-f9d0에서 부팅 10분 뒤 직결로 넘어간 버그)
void test_auto_poll_slightly_ahead_stays_hub() {
  Selector s;
  Inputs in = ready(ui::kStModeAuto);
  Hub h;
  for (uint32_t t = 0; t < 30 * kMin; t += 1000) {
    if (t % 30000 == 0) h.poll(t + 5);
    h.into(in, t);
    in.hub_online = true;
    const Action a = s.tick(t, in);
    TEST_ASSERT_FALSE(a.start);
    TEST_ASSERT_FALSE(s.autoEngaged());
  }
  TEST_ASSERT_TRUE(ui::hubOnline(1000, true, 1005, 120000));
  TEST_ASSERT_FALSE(ui::hubOnline(200000, true, 1000, 120000));
}

void test_auto_idle_shows_cred() {
  Selector s;
  Inputs in = ready(ui::kStModeAuto);
  Hub h;
  h.poll(0);
  h.into(in, 1000);
  in.cred_ok = false;
  TEST_ASSERT_FALSE(s.tick(1000, in).start);
  TEST_ASSERT_EQUAL(Direct::NeedCred, s.status().direct);
  TEST_ASSERT_EQUAL(Path::Hub, s.status().path);
  in.cred_ok = true;
  s.tick(2000, in);
  TEST_ASSERT_EQUAL(Direct::Off, s.status().direct);
  in.mode = ui::kStModeHub;
  in.cred_ok = false;
  s.tick(3000, in);
  TEST_ASSERT_EQUAL(Direct::Off, s.status().direct);
}

// 직결 끔 (사용자 2026-12-28): 시작 안 함·보내기 바로 멈춤. 자동 = 허브만, 직결 = 아무 데도 안 보냄. 허브만 고르면 Off
void test_direct_disabled() {
  Selector s;
  Inputs in = ready(ui::kStModeDirect);
  in.direct_enabled = false;
  for (uint32_t t = 0; t < 30 * kMin; t += 10000) TEST_ASSERT_FALSE(s.tick(t, in).start);
  TEST_ASSERT_EQUAL(Direct::Disabled, s.status().direct);
  TEST_ASSERT_EQUAL(Path::None, s.status().path);  // 허브로 넘어가지 않음 (hub_online은 hubActive가 false라 거짓)
  // 켜면 시작 → 연결 → 끄면 바로 멈춤
  in.direct_enabled = true;
  TEST_ASSERT_TRUE(s.tick(30 * kMin, in).start);
  s.onStartResult(30 * kMin, StartResult::Ok);
  in.run = Run::Connected;
  TEST_ASSERT_TRUE(s.tick(30 * kMin + 1000, in).send);
  in.direct_enabled = false;
  const Action a = s.tick(30 * kMin + 2000, in);
  TEST_ASSERT_FALSE(a.send);
  TEST_ASSERT_FALSE(a.start);
  TEST_ASSERT_EQUAL(Direct::Disabled, s.status().direct);
  // 자동 + 끔: 허브가 10분 넘게 없어도 직결 안 감
  Selector s2;
  Inputs au = ready(ui::kStModeAuto);
  au.direct_enabled = false;
  for (uint32_t t = 0; t < 60 * kMin; t += 10000) TEST_ASSERT_FALSE(s2.tick(t, au).start);
  TEST_ASSERT_EQUAL(Direct::Disabled, s2.status().direct);
  // 허브만 + 끔: 꺼짐
  Selector s3;
  Inputs hb = ready(ui::kStModeHub);
  hb.direct_enabled = false;
  s3.tick(0, hb);
  TEST_ASSERT_EQUAL(Direct::Off, s3.status().direct);
}

// 새 펌웨어 확인 전: 다른 조건이 다 갖춰져도 시작 안 함, 확인되면 시작
void test_ota_pending_blocks_start() {
  Selector s;
  Inputs in = ready(ui::kStModeDirect);
  in.ota_pending = true;
  for (uint32_t t = 0; t < 5 * kMin; t += 10000) TEST_ASSERT_FALSE(s.tick(t, in).start);
  TEST_ASSERT_EQUAL(Direct::OtaPending, s.status().direct);
  in.ota_pending = false;
  TEST_ASSERT_TRUE(s.tick(5 * kMin, in).start);
}

// 자동: Wi-Fi가 이어진 채 10분 폴링 없음 → 직결. Wi-Fi 없을 땐 세지 않음
void test_auto_engages_after_quiet() {
  Selector s;
  Inputs in = ready(ui::kStModeAuto);
  in.wifi_up = false;
  for (uint32_t t = 0; t < 30 * kMin; t += 10000) TEST_ASSERT_FALSE(s.tick(t, in).start);
  in.wifi_up = true;  // 30분에 Wi-Fi 연결
  uint32_t t = 30 * kMin;
  for (; t < 40 * kMin; t += 10000) TEST_ASSERT_FALSE(s.tick(t, in).start);
  TEST_ASSERT_TRUE(s.tick(40 * kMin, in).start);
  TEST_ASSERT_TRUE(s.autoEngaged());
}

// 자동: 폴링이 끊긴 때부터 10분
void test_auto_quiet_counts_from_last_poll() {
  Selector s;
  Inputs in = ready(ui::kStModeAuto);
  Hub h;
  uint32_t t = 0;
  for (; t <= 20 * kMin; t += 10000) {
    if (t % 30000 == 0) h.poll(t);
    h.into(in, t);
    TEST_ASSERT_FALSE(s.tick(t, in).start);
  }
  const uint32_t last = h.last;  // 20분
  for (; t < last + 10 * kMin; t += 10000) {
    h.into(in, t);
    TEST_ASSERT_FALSE(s.tick(t, in).start);
  }
  h.into(in, last + 10 * kMin);
  TEST_ASSERT_TRUE(s.tick(last + 10 * kMin, in).start);
}

// 3·4. 자동: 직결 중 허브 폴링이 5분 이어지면 허브로, 직결은 보내기만 멈춤 (시작 다시 안 함)
void test_auto_returns_to_hub_and_pauses() {
  Selector s;
  Inputs in = ready(ui::kStModeAuto);
  Hub h;
  TEST_ASSERT_FALSE(s.tick(0, in).start);  // Wi-Fi 이어짐 (여기부터 셈)
  uint32_t t = 10 * kMin;
  TEST_ASSERT_TRUE(s.tick(t, in).start);
  s.onStartResult(t, StartResult::Ok);
  in.run = Run::Connected;
  TEST_ASSERT_TRUE(s.tick(t + 1000, in).send);
  // 허브가 돌아옴: 4분 30초까지는 직결 유지 (허브 API도 받음 = 둘 다)
  const uint32_t back = 20 * kMin;
  for (t = back; t < back + 5 * kMin; t += 10000) {
    if ((t - back) % 30000 == 0) h.poll(t);
    h.into(in, t);
    TEST_ASSERT_TRUE(s.tick(t, in).send);
  }
  h.poll(back + 5 * kMin);
  h.into(in, back + 5 * kMin);
  Action a = s.tick(back + 5 * kMin, in);
  TEST_ASSERT_FALSE(a.send);
  TEST_ASSERT_FALSE(a.start);
  TEST_ASSERT_FALSE(s.autoEngaged());
  TEST_ASSERT_EQUAL(Direct::Paused, s.status().direct);
  TEST_ASSERT_EQUAL(Path::Hub, s.status().path);
  // 다시 10분 조용하면 직결 쪽으로: 이미 시작했으니 시작 없이 보내기만 다시
  const uint32_t q = back + 5 * kMin + 10 * kMin;
  for (t = back + 5 * kMin + 10000; t < q; t += 10000) {
    h.into(in, t);
    TEST_ASSERT_FALSE(s.tick(t, in).send);
  }
  h.into(in, q);
  a = s.tick(q, in);
  TEST_ASSERT_FALSE(a.start);
  TEST_ASSERT_TRUE(a.send);
  TEST_ASSERT_EQUAL(Direct::Connected, s.status().direct);
}

// 왔다 갔다 하지 않음: 폴링이 4분 이어졌다 11분 끊기기를 반복 → 한 번 직결로 간 뒤 계속 직결.
// 폴링이 9분마다 한 번 → 직결로 가지 않음. 어떤 경우에도 상태가 5분 안에 두 번 바뀌지 않음
void test_auto_no_flapping() {
  {
    Selector s;
    Inputs in = ready(ui::kStModeAuto);
    in.run = Run::Connected;  // 시작은 이미 함
    Hub h;
    int changes = 0;
    bool prev = false;
    for (uint32_t t = 0; t < 600 * kMin; t += 10000) {
      const uint32_t c = t % (15 * kMin);
      if (c < 4 * kMin && c % 30000 == 0) h.poll(t);
      h.into(in, t);
      s.tick(t, in);
      if (s.autoEngaged() != prev) ++changes;
      prev = s.autoEngaged();
    }
    TEST_ASSERT_EQUAL(1, changes);
  }
  {
    Selector s;
    Inputs in = ready(ui::kStModeAuto);
    Hub h;
    for (uint32_t t = 0; t < 600 * kMin; t += 10000) {
      if (t % (9 * kMin) == 0) h.poll(t);
      h.into(in, t);
      TEST_ASSERT_FALSE(s.tick(t, in).start);
    }
  }
  {  // 무작위에 가까운 패턴에서 최소 머무는 시간
    Selector s;
    Inputs in = ready(ui::kStModeAuto);
    in.run = Run::Connected;
    Hub h;
    uint32_t seed = 12345, last_change = 0;
    bool prev = false, first = true;
    for (uint32_t t = 0; t < 3000 * kMin; t += 10000) {
      seed = seed * 1103515245u + 12345u;
      const uint32_t phase = (t / (7 * kMin)) % 3;  // 7분 단위로 폴링 켬·끔 바뀜
      if (phase != 2 && (seed >> 16) % 3 == 0) h.poll(t);
      h.into(in, t);
      s.tick(t, in);
      if (s.autoEngaged() != prev) {
        if (!first) TEST_ASSERT_TRUE(t - last_change >= 5 * kMin);
        first = false;
        last_change = t;
        prev = s.autoEngaged();
      }
    }
  }
}

// 서버 시각 (exp/st-server-time): 시각은 시작 조건이 아님, 같은 시도에서 또 거절되면 '오류' (보내지 않음),
// 접속 성공하면 풀림. 시각 상태·서버에서 받았는지는 그대로 화면에
void test_server_time_status() {
  Selector s;
  Inputs in = ready(ui::kStModeDirect);
  in.time = Time::Estimated;
  TEST_ASSERT_TRUE(s.tick(0, in).start);
  s.onStartResult(0, StartResult::Ok);
  in.run = Run::Connecting;
  s.tick(1000, in);
  TEST_ASSERT_EQUAL(Direct::Connecting, s.status().direct);
  TEST_ASSERT_EQUAL(Time::Estimated, s.status().time);
  in.time_error = true;  // 같은 시도에서 또 시각으로 거절
  Action a = s.tick(2000, in);
  TEST_ASSERT_FALSE(a.start);  // 우리가 다시 시작하지 않음 (SDK 재시도 간격)
  TEST_ASSERT_FALSE(a.send);
  TEST_ASSERT_EQUAL(Direct::Error, s.status().direct);
  TEST_ASSERT_TRUE(s.status().time_error);
  in.time_error = false;  // 접속 성공 (port가 다시 한 번 허용)
  in.run = Run::Connected;
  in.time = Time::Confirmed;
  in.time_from_server = true;
  a = s.tick(3000, in);
  TEST_ASSERT_TRUE(a.send);
  TEST_ASSERT_EQUAL(Direct::Connected, s.status().direct);
  TEST_ASSERT_TRUE(s.status().time_from_server);
  // 시각을 몰라도 어느 방식에서든 시작을 막지 않음 (NeedTime 없앰)
  for (uint8_t m : {ui::kStModeAuto, ui::kStModeHub, ui::kStModeDirect}) {
    Selector t;
    Inputs x = ready(m);
    x.time = Time::Unknown;
    for (uint32_t ms = 0; ms < 30 * kMin; ms += 10000) {
      t.tick(ms, x);
      TEST_ASSERT_TRUE(t.status().direct != Direct::Error || t.status().time_error);
    }
  }
}

// 직결 → 허브로 설정을 바꾸면 보내기 멈춤 (재부팅 전까지 연결은 남음), 다시 직결이면 보내기만 다시
void test_mode_change_pauses() {
  Selector s;
  Inputs in = ready(ui::kStModeDirect);
  TEST_ASSERT_TRUE(s.tick(0, in).start);
  s.onStartResult(0, StartResult::Ok);
  in.run = Run::Connected;
  TEST_ASSERT_TRUE(s.tick(1000, in).send);
  in.mode = ui::kStModeHub;
  Action a = s.tick(2000, in);
  TEST_ASSERT_FALSE(a.send);
  TEST_ASSERT_EQUAL(Direct::Paused, s.status().direct);
  in.mode = ui::kStModeDirect;
  a = s.tick(3000, in);
  TEST_ASSERT_FALSE(a.start);
  TEST_ASSERT_TRUE(a.send);
  // 앱에서 기기 삭제 → 오류, 다시 시작하지 않음 (재부팅해야)
  in.run = Run::Deleted;
  a = s.tick(4000, in);
  TEST_ASSERT_FALSE(a.start);
  TEST_ASSERT_FALSE(a.send);
  TEST_ASSERT_EQUAL(Direct::Error, s.status().direct);
}

// millis() 넘어감 (49.7일)에도 판단이 같음
void test_wraparound() {
  Selector s;
  Inputs in = ready(ui::kStModeAuto);
  Hub h;
  const uint32_t base = 0xFFFFFFFFu - 3 * kMin;
  uint32_t t = base;
  h.poll(t);
  for (int i = 0; i < 60; ++i, t += 10000) {
    h.into(in, t);
    TEST_ASSERT_FALSE(s.tick(t, in).start);
  }
  bool started = false;
  for (int i = 0; i < 6 * 15 && !started; ++i, t += 10000) {
    h.into(in, t);
    started = s.tick(t, in).start;
  }
  TEST_ASSERT_TRUE(started);
  TEST_ASSERT_TRUE(t - base >= 10 * kMin);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_mode_constants_match_settings);
  RUN_TEST(test_hub_mode_never_starts);
  RUN_TEST(test_no_sdk_build);
  RUN_TEST(test_direct_waits_for_cred_wifi_time);
  RUN_TEST(test_retry_backoff);
  RUN_TEST(test_heap_threshold);
  RUN_TEST(test_auto_hub_ok_stays_hub);
  RUN_TEST(test_auto_idle_shows_cred);
  RUN_TEST(test_direct_disabled);
  RUN_TEST(test_ota_pending_blocks_start);
  RUN_TEST(test_auto_engages_after_quiet);
  RUN_TEST(test_auto_quiet_counts_from_last_poll);
  RUN_TEST(test_auto_returns_to_hub_and_pauses);
  RUN_TEST(test_auto_no_flapping);
  RUN_TEST(test_server_time_status);
  RUN_TEST(test_mode_change_pauses);
  RUN_TEST(test_auto_poll_slightly_ahead_stays_hub);
  RUN_TEST(test_wraparound);
  return UNITY_END();
}
