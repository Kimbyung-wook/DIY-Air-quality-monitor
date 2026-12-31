// 값·시각·팬 세정·I2C 글자
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "aq_util.h"
#include "i2c_log.h"
#include "i2c_text.h"
#include "sensor_actions.h"
#include "settings_model.h"
#include "ui_logic.h"
#include "ui_test_util.h"

// --- 값 표시 형식 ------------------------------------------------------

void test_format_fixed() {
  char b[16];
  formatFixed(b, sizeof b, 5.06f, 1);
  TEST_ASSERT_EQUAL_STRING("5.1", b);
  formatFixed(b, sizeof b, 612.4f, 0);
  TEST_ASSERT_EQUAL_STRING("612", b);
  formatFixed(b, sizeof b, -3.25f, 2);
  TEST_ASSERT_EQUAL_STRING("-3.25", b);
  formatFixed(b, sizeof b, NAN, 1);
  TEST_ASSERT_EQUAL_STRING("--", b);
  formatFixed(b, sizeof b, INFINITY, 1);
  TEST_ASSERT_EQUAL_STRING("--", b);
}

void test_format_fixed_truncates_small_buffer() {
  char b[4];
  formatFixed(b, sizeof b, 12345.0f, 0);
  TEST_ASSERT_EQUAL_STRING("123", b);
}

void test_format_uptime() {
  char b[16];
  formatUptime(b, sizeof b, 45);
  TEST_ASSERT_EQUAL_STRING("45s", b);
  formatUptime(b, sizeof b, 12 * 60 + 5);
  TEST_ASSERT_EQUAL_STRING("12m", b);
  formatUptime(b, sizeof b, 3 * 3600 + 12 * 60);
  TEST_ASSERT_EQUAL_STRING("3h12m", b);
  formatUptime(b, sizeof b, 2 * 86400 + 3 * 3600 + 59);
  TEST_ASSERT_EQUAL_STRING("2d3h", b);
}

// OTA 안내 상자 (B10): 10% 단위, 범위 밖은 자름
void test_ota_decile() {
  TEST_ASSERT_EQUAL(0, otaDecile(-5));
  TEST_ASSERT_EQUAL(0, otaDecile(9));
  TEST_ASSERT_EQUAL(1, otaDecile(10));
  TEST_ASSERT_EQUAL(5, otaDecile(59));
  TEST_ASSERT_EQUAL(9, otaDecile(99));
  TEST_ASSERT_EQUAL(10, otaDecile(100));
  TEST_ASSERT_EQUAL(10, otaDecile(250));
  TEST_ASSERT_EQUAL_STRING("인증", otaErrorName(0));
  TEST_ASSERT_EQUAL_STRING("수신", otaErrorName(3));
  TEST_ASSERT_EQUAL_STRING("마무리", otaErrorName(4));
  TEST_ASSERT_EQUAL_STRING("알 수 없음", otaErrorName(7));
  TEST_ASSERT_EQUAL_STRING("알 수 없음", otaErrorName(-1));
}

void test_format_warm_left() {
  char b[20];
  formatWarmLeft(b, sizeof b, 150);
  TEST_ASSERT_EQUAL_STRING("예열 2:30", b);
  formatWarmLeft(b, sizeof b, 600);
  TEST_ASSERT_EQUAL_STRING("예열 10:00", b);
  formatWarmLeft(b, sizeof b, 0);
  TEST_ASSERT_EQUAL_STRING("", b);
}

void test_format_clock() {
  char b[16];
  formatClock(b, sizeof b, false, 1700000000u, 540);
  TEST_ASSERT_EQUAL_STRING("--:--:--", b);
  formatClock(b, sizeof b, true, 0, 540);
  TEST_ASSERT_EQUAL_STRING("--:--:--", b);
  // 2023-11-14 22:13:20 UTC → KST(+9) 07:13:20
  formatClock(b, sizeof b, true, 1700000000u, 540);
  TEST_ASSERT_EQUAL_STRING("07:13:20", b);
  formatClock(b, sizeof b, true, 1700000000u, 0);
  TEST_ASSERT_EQUAL_STRING("22:13:20", b);
  formatClock(b, sizeof b, true, 1700000000u, -600);  // 음수 시간대도 하루 안으로
  TEST_ASSERT_EQUAL_STRING("12:13:20", b);
}

void test_format_date_clock() {
  char b[20];
  formatDateClock(b, sizeof b, false, 1700000000u, 540);
  TEST_ASSERT_EQUAL_STRING("", b);
  formatDateClock(b, sizeof b, true, 0, 540);
  TEST_ASSERT_EQUAL_STRING("", b);
  formatDateClock(b, sizeof b, true, 1700000000u, 540);  // 2023-11-15 07:13:20 KST
  TEST_ASSERT_EQUAL_STRING("23.11.15/07:13:20", b);
  formatDateClock(b, sizeof b, true, 1798729445u, 540);  // 한 자리 0 채움, 해 넘김 (UTC 2026-12-31 15:04:05)
  TEST_ASSERT_EQUAL_STRING("27.01.01/00:04:05", b);
}

// VOC·NOx 단계 말 (사용자 2026-12-25): 경고 기준 + 히스테리시스 등급 그대로
void test_index_level_word() {
  auto word = [](LevelTracker& t, int item, float v, const Threshold& th, bool s = false) {
    return indexLevelWord(item, v, false, false, t.update(item, v, th), s);
  };
  const Threshold& voc = defaultThreshold(kVoc);
  const Threshold& nox = defaultThreshold(kNox);
  LevelTracker t;
  TEST_ASSERT_EQUAL_STRING("평소 수준", word(t, kVoc, 150, voc));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kVoc, 151, voc));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kVoc, 250, voc));
  TEST_ASSERT_EQUAL_STRING("매우 높음 · 환기", word(t, kVoc, 251, voc));
  TEST_ASSERT_EQUAL_STRING("매우 높음", word(t, kVoc, 251, voc, true));
  TEST_ASSERT_EQUAL_STRING("매우 높음 · 환기", word(t, kVoc, 248, voc));  // 히스테리시스 2%: 245 이하여야 내려감
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kVoc, 240, voc));
  TEST_ASSERT_EQUAL_STRING("평소 수준", word(t, kNox, 20, nox));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kNox, 21, nox));
  TEST_ASSERT_EQUAL_STRING("높음", word(t, kNox, 21, nox, true));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kNox, 150, nox));
  TEST_ASSERT_EQUAL_STRING("매우 높음 · 환기", word(t, kNox, 151, nox));
  // 사용자가 기준을 바꾸면 같이 바뀜
  Threshold mine = voc;
  mine.warn[0] = 100;
  LevelTracker t2;
  TEST_ASSERT_EQUAL_STRING("평소 수준", word(t2, kVoc, 100, mine));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t2, kVoc, 101, mine, false));
  TEST_ASSERT_EQUAL_STRING("평소", indexLevelWord(kVoc, 90, false, false, kLevelNormal, true));
  // 값 없음·예열·학습·다른 항목은 표시 안 함
  TEST_ASSERT_NULL(indexLevelWord(kVoc, NAN, false, false, kLevelNormal, false));
  TEST_ASSERT_NULL(indexLevelWord(kNox, 30, true, false, kLevelWarn, false));
  TEST_ASSERT_NULL(indexLevelWord(kVoc, 30, false, true, kLevelNormal, false));
  TEST_ASSERT_NULL(indexLevelWord(kCo2, 1500, false, false, kLevelWarn, false));
  // 자리: 메인 타일 윗줄 이름 "VOC"(kr14) 뒤 4px ~ 타일 오른쪽 5px 안 (말이 있으면 단위 뺌), 선택 줄 x 103 ~ 단위 앞 4px
  TEST_ASSERT_LESS_OR_EQUAL(115 - 5, 5 + textWidthPx("VOC", 14) + 4 + textWidthPx("매우 높음", 12));
  TEST_ASSERT_LESS_OR_EQUAL(237 - 6 - textWidthPx("지수", 12) - 4, 3 + 100 + textWidthPx("매우 높음 · 환기", 12));
}

// --- 시각·팬 세정·취침 일정 글자 (C4: screens.cpp·main.cpp → ui) -----------------------------

void test_format_hhmm() {
  char b[6];
  formatHhmm(b, sizeof b, 0);
  TEST_ASSERT_EQUAL_STRING("00:00", b);
  formatHhmm(b, sizeof b, 7 * 60 + 5);
  TEST_ASSERT_EQUAL_STRING("07:05", b);
  formatHhmm(b, sizeof b, 1430);
  TEST_ASSERT_EQUAL_STRING("23:50", b);
  formatHhmm(b, sizeof b, 1440);
  TEST_ASSERT_EQUAL_STRING("00:00", b);
}

void test_format_local_clock_with_tz() {
  const uint32_t t0 = 1704067200u;  // 2024-01-01 00:00 UTC
  char b[32];
  formatLocalClockTz(b, sizeof b, false, t0, 540);
  TEST_ASSERT_EQUAL_STRING("모름 (허브 시각 전)", b);
  formatLocalClockTz(b, sizeof b, true, 0, 540);
  TEST_ASSERT_EQUAL_STRING("모름 (허브 시각 전)", b);
  formatLocalClockTz(b, sizeof b, true, t0, 540);
  TEST_ASSERT_EQUAL_STRING("09:00 (UTC+9)", b);
  formatLocalClockTz(b, sizeof b, true, t0 + 59, 0);
  TEST_ASSERT_EQUAL_STRING("00:00 (UTC+0)", b);
  formatLocalClockTz(b, sizeof b, true, t0, 330);
  TEST_ASSERT_EQUAL_STRING("05:30 (UTC+5:30)", b);
  formatLocalClockTz(b, sizeof b, true, t0, -180);
  TEST_ASSERT_EQUAL_STRING("21:00 (UTC-3)", b);
  formatLocalClockTz(b, sizeof b, true, t0, -570);
  TEST_ASSERT_EQUAL_STRING("14:30 (UTC-9:30)", b);
  formatLocalClockTz(b, sizeof b, true, t0, 840);
  TEST_ASSERT_EQUAL_STRING("14:00 (UTC+14)", b);
}

void test_format_fan_clean() {
  char b[kFanCleanTextLen];
  formatFanClean(b, sizeof b, false, true, true, 100, 7);
  TEST_ASSERT_EQUAL_STRING("-", b);
  formatFanClean(b, sizeof b, true, true, true, 100, 7);
  TEST_ASSERT_EQUAL_STRING("세정 중 · 7일 주기", b);
  formatFanClean(b, sizeof b, true, false, false, 100, 7);
  TEST_ASSERT_EQUAL_STRING("기록 없음 · 7일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 3 * 86400 + 4 * 3600 + 3599, 7);
  TEST_ASSERT_EQUAL_STRING("3일 전 · 7일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 0, 30);
  TEST_ASSERT_EQUAL_STRING("0시간 전 · 30일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 86399, 7);  // 하루 안은 시간만
  TEST_ASSERT_EQUAL_STRING("23시간 전 · 7일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 3 * 86400, 0);  // 자동 청소 끔 (0.4.1)
  TEST_ASSERT_EQUAL_STRING("3일 전 · 자동 끔", b);
  // 예전 화면 버퍼(40)는 이 길이(41바이트)에서 "주기"가 UTF-8 중간에 잘렸음
  formatFanClean(b, sizeof b, true, false, true, 12 * 86400 + 15 * 3600, 30);
  TEST_ASSERT_EQUAL_STRING("12일 전 · 30일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 0xFFFFFFFFu, 30);  // 최악 길이도 버퍼 안
  TEST_ASSERT_EQUAL_STRING("49710일 전 · 30일 주기", b);
}

// I2C 상태/설정 문구 (사용자 2026-12-26): 이름 뒤 괄호 ID, 시리얼 통일, 장치 연결·복구 한 줄
void test_i2c_status_text() {
  char b[80];
  ui::formatI2cName(b, sizeof b, "SHT45", 0x44);
  TEST_ASSERT_EQUAL_STRING("SHT45 (ID 0x44)", b);
  const uint8_t ex[] = {0x3C, 0x50};
  ui::formatI2cUnknown(b, sizeof b, ex, 1);
  TEST_ASSERT_EQUAL_STRING("알 수 없음 (ID 0x3C)", b);
  ui::formatI2cUnknown(b, sizeof b, ex, 2);
  TEST_ASSERT_EQUAL_STRING("알 수 없음 (ID 0x3C·0x50)", b);
  char small[12];
  ui::formatI2cUnknown(small, sizeof small, ex, 2);  // 잘려도 끝 0
  TEST_ASSERT_TRUE(strlen(small) < sizeof small);
  // 시리얼: 세 센서 같은 꼴, 기대와 다른 이름만 붉게
  TEST_ASSERT_FALSE(ui::formatI2cSerial(b, sizeof b, "SHT45", "", "1A2B3C4D"));
  TEST_ASSERT_EQUAL_STRING("시리얼 1A2B3C4D", b);
  TEST_ASSERT_FALSE(ui::formatI2cSerial(b, sizeof b, "SCD41", "SCD41", "586DD9073BA9"));
  TEST_ASSERT_EQUAL_STRING("시리얼 586DD9073BA9", b);
  TEST_ASSERT_TRUE(ui::formatI2cSerial(b, sizeof b, "SCD41", "SCD40", "586DD9073BA9"));
  TEST_ASSERT_EQUAL_STRING("SCD40 감지, 시리얼 586DD9073BA9", b);
  TEST_ASSERT_FALSE(ui::formatI2cSerial(b, sizeof b, "SEN68", "SEN68", ""));
  TEST_ASSERT_EQUAL_STRING("시리얼 못 읽음", b);
  TEST_ASSERT_FALSE(ui::formatI2cSerial(b, sizeof b, "SHT45", nullptr, nullptr));
  TEST_ASSERT_EQUAL_STRING("시리얼 못 읽음", b);
  // 장치 연결·복구
  ui::formatI2cCount(b, sizeof b, 2, 3, 0);
  TEST_ASSERT_EQUAL_STRING("장치 연결(예상) : 2(3) 개", b);
  ui::formatI2cCount(b, sizeof b, 2, 3, 2);
  TEST_ASSERT_EQUAL_STRING("장치 연결(예상):2(3)개", b);
  ui::formatI2cCount(b, sizeof b, 2, 3, 9);  // 범위 밖 → 가장 짧은 꼴
  TEST_ASSERT_EQUAL_STRING("장치 연결(예상):2(3)개", b);
  ui::formatI2cRecover(b, sizeof b, 0);
  TEST_ASSERT_EQUAL_STRING("복구 0회", b);
  ui::formatI2cRecover(b, sizeof b, 999);
  TEST_ASSERT_EQUAL_STRING("복구 999회", b);
  ui::formatI2cRecover(b, sizeof b, 1000);
  TEST_ASSERT_EQUAL_STRING("복구 999+", b);
}

void runFormatTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_format_fixed);
  RUN_TEST(test_format_fixed_truncates_small_buffer);
  RUN_TEST(test_format_uptime);
  RUN_TEST(test_format_warm_left);
  RUN_TEST(test_ota_decile);
  RUN_TEST(test_index_level_word);
  RUN_TEST(test_format_clock);
  RUN_TEST(test_format_date_clock);
  RUN_TEST(test_format_hhmm);
  RUN_TEST(test_format_local_clock_with_tz);
  RUN_TEST(test_format_fan_clean);
  RUN_TEST(test_i2c_status_text);
}
