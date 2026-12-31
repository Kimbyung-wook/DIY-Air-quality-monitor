// 시각 설정 날짜 계산, 기록 보기 글자
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "aq_util.h"
#include "clock_edit.h"
#include "i2c_log.h"
#include "readings.h"
#include "sensor_actions.h"
#include "snapshot.h"
#include "log_view.h"
#include "ui_logic.h"
#include "ui_test_util.h"

// --- 시각 설정 날짜 계산 (사용자 2026-12-26) -------------------------------------------------------
static LocalDateTime dt(int y, int mo, int d, int h = 0, int mi = 0) {
  LocalDateTime t;
  t.year = y; t.month = mo; t.day = d; t.hour = h; t.minute = mi;
  return t;
}
static void sameTime(const LocalDateTime& want, const LocalDateTime& got) {
  char a[24], b[24];
  snprintf(a, sizeof a, "%04d-%02d-%02d %02d:%02d", want.year, want.month, want.day, want.hour, want.minute);
  snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", got.year, got.month, got.day, got.hour, got.minute);
  TEST_ASSERT_EQUAL_STRING(a, b);
}

void test_clock_epoch_and_timezone() {
  TEST_ASSERT_EQUAL_UINT32(1709164800u, utcEpoch(dt(2024, 2, 29), 0));  // 2024-02-29 00:00 UTC
  TEST_ASSERT_EQUAL_UINT32(1798261500u, utcEpoch(dt(2026, 12, 26, 14, 5), 540));
  sameTime(dt(2026, 12, 26, 14, 5), localDateTime(1798261559u, 540));  // 초는 버림
  sameTime(dt(2027, 1, 1, 0, 0), localDateTime(utcEpoch(dt(2026, 12, 31, 15, 0), 0), 540));  // 시간대로 해가 넘어감
  sameTime(dt(2028, 2, 29, 21, 0), localDateTime(utcEpoch(dt(2028, 3, 1, 0, 0), 0), -180));
  sameTime(dt(2027, 1, 1, 5, 15), localDateTime(utcEpoch(dt(2026, 12, 31, 23, 45), 0), 330));
  for (int tz : {-720, -210, 0, 330, 540, 840})
    for (int y = kClockYearMin; y <= kClockYearMax; ++y)
      for (int m = 1; m <= 12; ++m)
        for (int d : {1, daysInMonth(y, m)}) {
          const uint32_t e = utcEpoch(dt(y, m, d, 23, 59), tz);
          TEST_ASSERT_TRUE(util::epochValid(e));
          sameTime(dt(y, m, d, 23, 59), localDateTime(e, tz));
        }
}

void test_clock_month_end_and_leap_year() {
  TEST_ASSERT_EQUAL(28, daysInMonth(2026, 2));
  TEST_ASSERT_EQUAL(29, daysInMonth(2028, 2));
  TEST_ASSERT_EQUAL(28, daysInMonth(2100, 2));
  TEST_ASSERT_EQUAL(29, daysInMonth(2000, 2));
  sameTime(dt(2026, 3, 1), stepClock(dt(2026, 2, 28), ClockField::Day, 1));
  sameTime(dt(2028, 2, 29), stepClock(dt(2028, 2, 28), ClockField::Day, 1));
  sameTime(dt(2028, 2, 29), stepClock(dt(2028, 3, 1), ClockField::Day, -1));
  sameTime(dt(2026, 2, 28, 9, 30), stepClock(dt(2026, 1, 31, 9, 30), ClockField::Month, 1));
  sameTime(dt(2028, 2, 29), stepClock(dt(2028, 3, 31), ClockField::Month, -1));
  sameTime(dt(2029, 2, 28), stepClock(dt(2028, 2, 29), ClockField::Year, 1));
  sameTime(dt(2027, 1, 31), stepClock(dt(2026, 12, 31), ClockField::Month, 1));
  sameTime(dt(2027, 1, 1, 0, 0), stepClock(dt(2026, 12, 31, 23, 59), ClockField::Minute, 1));
  sameTime(dt(2026, 12, 31, 23, 10), stepClock(dt(2027, 1, 1, 0, 10), ClockField::Hour, -1));
  sameTime(dt(2028, 2, 29, 0, 5), stepClock(dt(2028, 2, 28, 23, 55), ClockField::Minute, 10));
}

static LogRow logRow(LogKind k, uint8_t arg, uint32_t data) {
  LogRow r;
  r.kind = k;
  r.arg = arg;
  r.data = data;
  r.epoch = 1798261533u;  // 2026-12-26 14:05:33 KST
  return r;
}
static void sameText(const char* want, LogKind k, uint32_t arg, uint32_t data) {
  char buf[96];
  formatLogText(buf, sizeof buf, logRow(k, static_cast<uint8_t>(arg), data), 540);
  TEST_ASSERT_EQUAL_STRING(want, buf);
}

void test_log_time_text() {
  char buf[32];
  LogRow r = logRow(LogKind::Start, 0, 0);
  formatLogTime(buf, sizeof buf, r, 540);
  TEST_ASSERT_EQUAL_STRING("12-26 14:05:33", buf);
  formatLogTime(buf, sizeof buf, r, 600);
  TEST_ASSERT_EQUAL_STRING("12-26 15:05:33", buf);
  r.epoch = 0;
  r.boot = 12;
  r.uptime_ms = 3723900;
  formatLogTime(buf, sizeof buf, r, 540);
  TEST_ASSERT_EQUAL_STRING("부팅 12 +01:02:03", buf);
}

void test_log_row_text() {
  using namespace sensors;
  const uint32_t lines = kScanSdaHigh | kScanSclHigh;
  sameText("응답 없음: SCD41", LogKind::Scan, 5, lines);
  sameText("응답 없음: SHT45·SCD41·SEN68", LogKind::Scan, 0, kScanLinesUnknown);
  sameText("응답 없음: SCD41", LogKind::Scan, 1, lines | kScanSen68Busy);
  sameText("점검: SDA LOW", LogKind::Scan, 0, kScanSclHigh | kScanSkipped);
  sameText("점검: SDA·SCL LOW", LogKind::Scan, 0, kScanSkipped);
  sameText("SCD41 통신 오류: 응답 없음", LogKind::Err, ui::kScd41, kErrNack);
  sameText("SEN68 통신 오류: CRC", LogKind::Err, ui::kSen68, kErrCrc);
  sameText("SHT45 통신 오류: 시간 초과", LogKind::Err, ui::kSht45, kErrTimeout);
  sameText("버스 복구: SCD41, SDA 풀림", LogKind::Recover, 2, kRecProblem | kRecReleased | kRecSdaAfter);
  sameText("버스 복구: SCD41, SDA 안 풀림", LogKind::Recover, 2, kRecProblem);
  sameText("부팅 때 버스 복구: SDA 정상", LogKind::Recover, 0, kRecBoot | kRecSdaBefore | kRecSdaAfter);
  sameText("SEN68 팬 청소 끝남", LogKind::Fan, 0, kFanDone);
  sameText("SEN68 상태 정상", LogKind::Status, 0, 0);
  sameText("SEN68 이상: 팬 속도·PM", LogKind::Status, 0, 0x8800);
  sameText("점검 간격 0.5초 (문제)", LogKind::Mode, 1, 500);
  sameText("점검 간격 60초", LogKind::Mode, 0, 60000);
  sameText("SCD41 다시 초기화", LogKind::Restart, ui::kScd41, 0);
  sameText("ZE07 상태: 정상", LogKind::State, ui::kZe07, static_cast<uint32_t>(sensors::State::Ok));
  sameText("SDA LOW 시작", LogKind::Line, 0, 1);
  sameText("SCL LOW 풀림", LogKind::Line, 1, 0);
  sameText("부팅 57번째: 저전압", LogKind::Boot, 9, 57);
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::I2cEv::Remote), static_cast<int>(LogKind::Remote));
  sameText("원격: SEN68 멈춤 시작", LogKind::Remote, 0, sensors::kRemoteStart);
  sameText("원격: Wi-Fi 멈춤 끝 (시간)", LogKind::Remote, 5, sensors::kRemoteTimeout);
  sameText("원격: 화면 끝 (해제)", LogKind::Remote, 3, sensors::kRemoteRelease);
  sameText("원격: 밝기 끝", LogKind::Remote, 4, sensors::kRemoteEnd);
  sameText("SHT45 가열 건조 시작", LogKind::Action, static_cast<uint32_t>(sensors::Action::Sht45Heat), kActStart);
  sameText("Wi-Fi 연결 (-58 dBm)", LogKind::Wifi, 1, static_cast<uint32_t>(-58));
  sameText("Wi-Fi 끊김 (이유 8)", LogKind::Wifi, 0, 8);
  sameText("허브 끊김", LogKind::Hub, 0, 0);
  sameText("여유 메모리 최저 81 KB", LogKind::Heap, 0, 83000);
  sameText("시각 맞춤 (허브), 전 모름", LogKind::Clock, 0, 0);
  sameText("시각 맞춤 (화면), 전 12-26 14:05", LogKind::Clock, 1, 1798261533u);
  sameText("시각 맞춤 (서버), 전 모름", LogKind::Clock, 3, 0);  // SmartThings 서버 (직결)
  sameText("시각 맞춤 (NTP), 전 12-26 14:05", LogKind::Clock, 4, 1798261533u);
  sameText("추정 시각으로 시작", LogKind::Clock, 2, 0);
  sameText("기록 중지", LogKind::Pause, 0, 0);
  sameText("기록 재시작", LogKind::Resume, 0, 0);
  sameText("못 읽은 사건 40개", LogKind::Lost, 0, 40);
  sameText("I2C 속도 50 → 100 kHz", LogKind::I2cSpeed, 50, 100);
  sameText("새 펌웨어 확정 못 함 → 이전 펌웨어", LogKind::Ota, 0, 0);
  sameText("직결 끊김", LogKind::Direct, 0, 0);
  sameText("직결 연결", LogKind::Direct, 1, 0);
  sameText("직결 연결 (72초 끊김)", LogKind::Direct, 1, 72);
  sameText("직결: 앱에서 기기 삭제됨", LogKind::Direct, 2, 0);
  sameText("직결 시작 실패", LogKind::Direct, 3, 0);
  sameText("사건 200 (1, 2)", static_cast<LogKind>(200), 1, 2);
}

void test_log_used_pct() {
  TEST_ASSERT_EQUAL(0, logUsedPct(0, 98304));
  TEST_ASSERT_EQUAL(0, logUsedPct(500, 0));
  TEST_ASSERT_EQUAL(1, logUsedPct(40, 98304));
  TEST_ASSERT_EQUAL(50, logUsedPct(49152, 98304));
  TEST_ASSERT_EQUAL(100, logUsedPct(98305, 98304));
}

void test_clock_range_ends() {
  sameTime(dt(2025, 1, 1, 0, 0), stepClock(dt(2025, 1, 1, 0, 0), ClockField::Minute, -1));
  sameTime(dt(2025, 1, 1, 0, 0), stepClock(dt(2025, 1, 1, 0, 0), ClockField::Month, -1));
  sameTime(dt(2025, 6, 1), stepClock(dt(2025, 6, 1), ClockField::Year, -1));
  sameTime(dt(2099, 12, 31, 23, 59), stepClock(dt(2099, 12, 31, 23, 59), ClockField::Day, 1));
  sameTime(dt(2099, 6, 1), stepClock(dt(2099, 6, 1), ClockField::Year, 1));
  sameTime(dt(2025, 1, 1), clampClock(dt(2024, 5, 5, 5, 5)));
}

void runClockLogTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_clock_epoch_and_timezone);
  RUN_TEST(test_clock_month_end_and_leap_year);
  RUN_TEST(test_clock_range_ends);
  RUN_TEST(test_log_used_pct);
  RUN_TEST(test_log_time_text);
  RUN_TEST(test_log_row_text);
}
