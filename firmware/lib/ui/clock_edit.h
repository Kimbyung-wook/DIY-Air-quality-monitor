// 시각 설정 화면의 날짜 계산 (하드웨어 무관, 시험 test/test_ui). 현지 시각 = UTC + tz_offset_min
#pragma once

#include <stdint.h>

namespace ui {

struct LocalDateTime {
  int year = 2026, month = 1, day = 1, hour = 0, minute = 0;
};

// 고를 수 있는 해. 2025년부터면 어느 시간대로 바꿔도 util::epochValid (2024-01-01 UTC 이후)를 넘음
constexpr int kClockYearMin = 2025, kClockYearMax = 2099;

int daysInMonth(int year, int month);
LocalDateTime localDateTime(uint32_t utc_epoch, int tz_offset_min);
uint32_t utcEpoch(const LocalDateTime& t, int tz_offset_min);  // 초는 0

// 화면 줄 순서
enum class ClockField : uint8_t { Year, Month, Day, Hour, Minute, kCount };
constexpr int kClockFieldCount = static_cast<int>(ClockField::kCount);

// 한 칸 −/+ (n = ±칸 수). 일·시·분은 달력대로 넘어감 (12-31 23:59 +1분 → 이듬해 1-1 00:00).
// 연·월은 날짜를 그대로 두되 그 달에 없는 날이면 말일로 (1-31 +1달 → 2-28, 윤년 2-29). 범위 밖이면 끝에서 멈춤
LocalDateTime stepClock(const LocalDateTime& t, ClockField f, int n);
LocalDateTime clampClock(const LocalDateTime& t);

}  // namespace ui
