#include "clock_edit.h"

namespace ui {

namespace {

// 1970-01-01부터의 날 수 ↔ 연·월·일 (3월 1일을 해의 처음으로 놓는 계산, 그레고리력, 1970년 이후만)
int32_t daysFromCivil(int y, int m, int d) {
  if (m <= 2) --y;
  const int32_t era = y / 400, yoe = y - era * 400;
  const int32_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

LocalDateTime fromMinutes(int64_t mins) {
  const int32_t z = static_cast<int32_t>(mins / 1440) + 719468;
  const int32_t rest = static_cast<int32_t>(mins % 1440);
  const int32_t era = z / 146097, doe = z % 146097;
  const int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int32_t mp = (5 * doy + 2) / 153;
  LocalDateTime t;
  t.day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  t.month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  t.year = static_cast<int>(yoe + era * 400 + (t.month <= 2 ? 1 : 0));
  t.hour = static_cast<int>(rest / 60);
  t.minute = static_cast<int>(rest % 60);
  return t;
}

int64_t toMinutes(const LocalDateTime& t) {
  return static_cast<int64_t>(daysFromCivil(t.year, t.month, t.day)) * 1440 + t.hour * 60 + t.minute;
}

}  // namespace

int daysInMonth(int year, int month) {
  static const int8_t kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) return 29;
  return month >= 1 && month <= 12 ? kDays[month - 1] : 31;
}

LocalDateTime localDateTime(uint32_t utc_epoch, int tz_offset_min) {
  const int64_t mins = static_cast<int64_t>(utc_epoch) / 60 + tz_offset_min;
  return fromMinutes(mins < 0 ? 0 : mins);
}

uint32_t utcEpoch(const LocalDateTime& t, int tz_offset_min) {
  return static_cast<uint32_t>((toMinutes(t) - tz_offset_min) * 60);
}

LocalDateTime clampClock(const LocalDateTime& t) {
  LocalDateTime r = t;
  if (t.year < kClockYearMin) {
    r = LocalDateTime();
    r.year = kClockYearMin;
  } else if (t.year > kClockYearMax) {
    r.year = kClockYearMax;
    r.month = 12;
    r.day = 31;
    r.hour = 23;
    r.minute = 59;
  }
  return r;
}

LocalDateTime stepClock(const LocalDateTime& t, ClockField f, int n) {
  LocalDateTime r = t;
  switch (f) {
    case ClockField::Year:
    case ClockField::Month: {
      const int months = t.year * 12 + t.month - 1 + (f == ClockField::Year ? n * 12 : n);
      r.year = months / 12;
      r.month = months % 12 + 1;
      if (r.year < kClockYearMin || r.year > kClockYearMax) return t;
      const int last = daysInMonth(r.year, r.month);
      if (r.day > last) r.day = last;
      return r;
    }
    case ClockField::Day: return clampClock(fromMinutes(toMinutes(t) + static_cast<int64_t>(n) * 1440));
    case ClockField::Hour: return clampClock(fromMinutes(toMinutes(t) + static_cast<int64_t>(n) * 60));
    case ClockField::Minute: return clampClock(fromMinutes(toMinutes(t) + n));
    default: return t;
  }
}

}  // namespace ui
