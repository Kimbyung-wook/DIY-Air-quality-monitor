// 스마트싱스 연결 방식·원격 제어·화면 칩 고르기 (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "settings_fixture.h"

// 화면 칩 바꾸기 (0.4.2): 요청 → 부팅(시도) → 확인 / 시간 초과 되돌림 / 확인 없이 다시 켜지면 되돌림 / tft auto
// 원격 제어 허용 세 값 (0.4.2 사용자 2026-12-27 "지금은 허용으로 해서 너가 먼저 시험해봐. 그리고 나중에 금지인 펌웨어로 바꾸자"):
// 안 정함이면 빌드 기본값. 시험 펌웨어(기본 허용)에서 다른 설정을 저장해도 안 정함 그대로 → 일반 펌웨어(기본 금지)를 올리면 금지
// SmartThings 연결 방식 (사용자 2026-12-28): 기본 자동, 저장·읽기, 범위 밖은 자동, 옛 저장값(V8)엔 없음 → 자동, API에 없음
void test_st_mode_setting() {
  TEST_ASSERT_EQUAL_UINT8(ui::kStModeAuto, Config().ui.st_mode);
  TEST_ASSERT_NULL(findField("st_mode"));
  for (uint8_t m : {ui::kStModeAuto, ui::kStModeHub, ui::kStModeDirect}) {
    Config c;
    c.ui.st_mode = m;
    uint8_t buf[kMaxBlob];
    const size_t n = serialize(c, buf, sizeof buf);
    Config r;
    r.ui.st_mode = 9;
    TEST_ASSERT_TRUE(deserialize(buf, n, &r));
    TEST_ASSERT_EQUAL_UINT8(m, r.ui.st_mode);
  }
  Config bad;
  bad.ui.st_mode = 3;
  TEST_ASSERT_TRUE(sanitize(&bad));
  TEST_ASSERT_EQUAL_UINT8(ui::kStModeAuto, bad.ui.st_mode);
  bad.ui.st_mode = 255;
  TEST_ASSERT_TRUE(sanitize(&bad));
  TEST_ASSERT_EQUAL_UINT8(ui::kStModeAuto, bad.ui.st_mode);
  Config old;
  old.ui.st_mode = ui::kStModeDirect;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV8, sizeof kGoldenChangedV8, &old));
  TEST_ASSERT_EQUAL_UINT8(ui::kStModeAuto, old.ui.st_mode);
  TEST_ASSERT_EQUAL(kRemoteAllow, old.remote_mode);  // 나머지는 그대로
}

// 직결 켬 (사용자 2026-12-28): 기본 켬, 저장·읽기, 옛 저장값(V9)엔 없음 → 켬, API에 없음
void test_st_direct_enabled_setting() {
  TEST_ASSERT_TRUE(Config().ui.st_direct_enabled);
  TEST_ASSERT_NULL(findField("st_direct_enabled"));
  for (bool on : {false, true}) {
    Config c;
    c.ui.st_direct_enabled = on;
    uint8_t buf[kMaxBlob];
    const size_t n = serialize(c, buf, sizeof buf);
    Config r;
    r.ui.st_direct_enabled = !on;
    TEST_ASSERT_TRUE(deserialize(buf, n, &r));
    TEST_ASSERT_EQUAL(on, r.ui.st_direct_enabled);
  }
  Config old;
  old.ui.st_direct_enabled = false;
  Config v10;  // 0x5C 없음 → 화면 방향 그대로, 직결 설정은 유지
  v10.ui.screen_flip = true;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV10, sizeof kGoldenChangedV10, &v10));
  TEST_ASSERT_FALSE(v10.ui.screen_flip);
  TEST_ASSERT_FALSE(v10.ui.st_direct_enabled);
  TEST_ASSERT_TRUE(deserialize(kGoldenDefaultV10, sizeof kGoldenDefaultV10, &v10));
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV9, sizeof kGoldenChangedV9, &old));
  TEST_ASSERT_TRUE(old.ui.st_direct_enabled);
  TEST_ASSERT_EQUAL_UINT8(ui::kStModeDirect, old.ui.st_mode);
}

// 허브 길: hub_enabled && !(SDK 빌드 && 직결). SDK 없는 펌웨어는 직결을 골라 저장했어도 허브. hub_enabled 저장값은 안 바뀜
void test_hub_active_by_st_mode() {
  Config c;
  for (uint8_t m : {ui::kStModeAuto, ui::kStModeHub, ui::kStModeDirect}) {
    c.ui.st_mode = m;
    TEST_ASSERT_TRUE(hubActive(c, /*sdk_built=*/false));
    TEST_ASSERT_EQUAL(m != ui::kStModeDirect, hubActive(c, /*sdk_built=*/true));
  }
  TEST_ASSERT_TRUE(c.ui.hub_enabled);
  c.ui.hub_enabled = false;
  c.ui.st_mode = ui::kStModeHub;
  TEST_ASSERT_FALSE(hubActive(c, true));
  TEST_ASSERT_FALSE(hubActive(c, false));
}

void test_remote_mode_build_default() {
  Config c;
  TEST_ASSERT_TRUE(remoteAllowed(c, /*build_default=*/true));   // 허용이 기본인 시험 빌드
  TEST_ASSERT_FALSE(remoteAllowed(c, /*build_default=*/false)); // 일반 빌드
  // 시험 펌웨어에서 다른 설정을 바꿔 저장 → 읽기
  c.ui.altitude_m = 120;
  c.sht45_period_s = 10;
  uint8_t buf[kMaxBlob];
  size_t n = serialize(c, buf, sizeof buf);
  Config r;
  TEST_ASSERT_TRUE(deserialize(buf, n, &r));
  TEST_ASSERT_EQUAL(kRemoteUnset, r.remote_mode);
  TEST_ASSERT_EQUAL(120, r.ui.altitude_m);
  TEST_ASSERT_FALSE(remoteAllowed(r, false));  // 일반 펌웨어 → 저절로 금지
  // 메뉴에서 정하면 빌드 기본값과 관계없이 그 값
  r.remote_mode = kRemoteDeny;
  TEST_ASSERT_FALSE(remoteAllowed(r, true));
  r.remote_mode = kRemoteAllow;
  TEST_ASSERT_TRUE(remoteAllowed(r, false));
  n = serialize(r, buf, sizeof buf);
  Config r2;
  TEST_ASSERT_TRUE(deserialize(buf, n, &r2));
  TEST_ASSERT_EQUAL(kRemoteAllow, r2.remote_mode);
  // 범위 밖 저장값 → 안 정함으로 고침 (sanitize)
  r2.remote_mode = 7;
  sanitize(&r2);
  TEST_ASSERT_TRUE(r2.remote_mode >= kRemoteUnset && r2.remote_mode <= kRemoteAllow);
  // 공장 초기화 = 새 Config → 안 정함
  TEST_ASSERT_EQUAL(kRemoteUnset, Config().remote_mode);
}

void test_tft_choice_flow() {
  Config c;
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Normal);
  TEST_ASSERT_FALSE(tftRequest(&c, kTftAuto, kTftAuto));  // 같은 값
  TEST_ASSERT_FALSE(tftRequest(&c, 3, kTftAuto));         // 범위 밖
  TEST_ASSERT_FALSE(tftRequest(&c, kTftSt7789, -1));
  TEST_ASSERT_EQUAL(0, c.tft_try);
  // 바꾸고 확인
  TEST_ASSERT_TRUE(tftRequest(&c, kTftSt7789, kTftInvertOn));
  TEST_ASSERT_EQUAL(1, c.tft_try);
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_prev_panel);
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Trying);
  TEST_ASSERT_EQUAL(2, c.tft_try);
  TEST_ASSERT_EQUAL(kTftSt7789, c.tft_panel);
  tftConfirm(&c);
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Normal);
  TEST_ASSERT_EQUAL(kTftSt7789, c.tft_panel);
  TEST_ASSERT_EQUAL(kTftInvertOn, c.tft_invert);
  // 바꾸고 시간 초과 → 되돌림 (확인된 값으로)
  TEST_ASSERT_TRUE(tftRequest(&c, kTftIli9341, kTftInvertOff));
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Trying);
  tftRevert(&c);
  TEST_ASSERT_EQUAL(kTftSt7789, c.tft_panel);
  TEST_ASSERT_EQUAL(kTftInvertOn, c.tft_invert);
  TEST_ASSERT_EQUAL(0, c.tft_try);
  // 바꾸고 확인 전에 전원이 끊김 → 다음 부팅에서 바로 되돌림
  TEST_ASSERT_TRUE(tftRequest(&c, kTftIli9341, kTftAuto));
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Trying);
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Reverted);
  TEST_ASSERT_EQUAL(kTftSt7789, c.tft_panel);
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Normal);
  // 확인 대기 중에 또 바꿈: 되돌릴 값은 처음 확인된 값
  TEST_ASSERT_TRUE(tftRequest(&c, kTftIli9341, kTftAuto));
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Trying);
  TEST_ASSERT_TRUE(tftRequest(&c, kTftAuto, kTftInvertOff));
  TEST_ASSERT_EQUAL(kTftSt7789, c.tft_prev_panel);
  TEST_ASSERT_EQUAL(kTftInvertOn, c.tft_prev_invert);
  // 이상한 되돌릴 값은 자동으로
  c.tft_prev_panel = 9;
  tftRevert(&c);
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_panel);
  // 저장·읽기 뒤에도 같은 흐름 (시도 상태 2가 저장됨)
  TEST_ASSERT_TRUE(tftRequest(&c, kTftIli9341, kTftInvertOn));
  TEST_ASSERT_TRUE(tftBoot(&c) == TftBoot::Trying);
  uint8_t buf[kMaxBlob];
  const size_t n = serialize(c, buf, sizeof buf);
  Config d;
  TEST_ASSERT_TRUE(deserialize(buf, n, &d));
  TEST_ASSERT_EQUAL(2, d.tft_try);
  TEST_ASSERT_TRUE(tftBoot(&d) == TftBoot::Reverted);
  // tft auto
  TEST_ASSERT_TRUE(tftResetAuto(&c));
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_panel);
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_invert);
  TEST_ASSERT_EQUAL(0, c.tft_try);
  TEST_ASSERT_FALSE(tftResetAuto(&c));
  // 남은 초: 30 → 1 → 0, millis 넘침
  const uint32_t s0 = 0xFFFFFFFFu - 1000u;
  TEST_ASSERT_EQUAL_UINT32(30, tftConfirmLeftS(s0, s0));
  TEST_ASSERT_EQUAL_UINT32(30, tftConfirmLeftS(s0, s0 + 1));
  TEST_ASSERT_EQUAL_UINT32(1, tftConfirmLeftS(s0, s0 + 29999));
  TEST_ASSERT_EQUAL_UINT32(0, tftConfirmLeftS(s0, s0 + 30000));
  TEST_ASSERT_EQUAL_UINT32(0, tftConfirmLeftS(s0, s0 + 100000));
}
