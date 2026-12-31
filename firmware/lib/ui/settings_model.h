// 화면 설정 모델 (ui::Settings)과 숫자 범위. 터치·화면 배치에 의존하지 않음
// (설정 저장 lib/settings/config.h와 API가 이 헤더만 쓰고, 메뉴 상태 머신 menu.h도 이걸 씀).
// 하드웨어 무관, native 테스트: test/test_settings·test_menu
#pragma once

#include <stdint.h>

#include "alert.h"
#include "items.h"
#include "snapshot.h"  // SensorId
#include "ui_logic.h"  // SleepSchedule

namespace ui {

// 메인 화면 구성 (REQ-UI-41, DEC-UI-32)
//   전체: 2열 5행 타일 (기본). 선택: 1행 온도·습도 타일 + 아래 4줄을 고른 항목 하나씩 가로 전체로
enum MainLayout : uint8_t { kLayoutAll = 0, kLayoutSelect = 1 };
constexpr int kMainRows = 4;
// 선택 줄에 고를 수 있는 항목: 온도·습도를 뺀 8개 (kPm1 ~ kHcho). 같은 항목을 두 줄에 골라도 됨
constexpr int kRowItemFirst = kPm1, kRowItemCount = kItemCount - kPm1;
inline bool rowItemValid(int id) { return id >= kRowItemFirst && id < kItemCount; }
// </> 버튼: dir +1 = 다음, -1 = 이전 (8개를 돌아감)
inline int cycleRowItem(int id, int dir) {
  if (!rowItemValid(id)) return kRowItemFirst;
  return kRowItemFirst + ((id - kRowItemFirst + dir) % kRowItemCount + kRowItemCount) % kRowItemCount;
}
constexpr uint8_t kDefaultMainRows[kMainRows] = {kCo2, kPm25, kVoc, kHcho};

// 온습도 출처 (REQ-SEN-03, 메뉴 › 온습도 출처, API temp_source_mode)
//   자동: SHT45 → (없음·오류면) SEN68 → SCD41. 고정: 그 센서만 (없음·오류면 값 없음)
enum TempSourceMode : uint8_t { kTempAuto = 0, kTempSht45 = 1, kTempSen68 = 2, kTempScd41 = 3, kTempModeCount = 4 };
inline bool tempModeValid(int m) { return m >= kTempAuto && m < kTempModeCount; }
// API 값 "auto"·"sht45"·"sen68"·"scd41"
inline const char* tempModeKey(int m) {
  static const char* const k[kTempModeCount] = {"auto", "sht45", "sen68", "scd41"};
  return tempModeValid(m) ? k[m] : "auto";
}

// 센서 값 무시 (개발자 메뉴 › 센서 값 무시, 사용자 2026-12-27). 읽기·통신 점검·점검 기록은 그대로 하고 값만 안 씀.
// 비트 0~3 = SensorId 순서, 4·5 = 전압 두 개. 기본 = 전압 둘만 무시 (분압기를 달고 '사용'으로 바꿈, 떠 있는 핀 값이 안 보이게)
enum IgnoreBit : uint8_t {
  kIgnoreSen68 = 1u << kSen68,
  kIgnoreScd41 = 1u << kScd41,
  kIgnoreSht45 = 1u << kSht45,
  kIgnoreZe07 = 1u << kZe07,
  kIgnoreV5 = 1u << 4,
  kIgnoreV33 = 1u << 5,
};
constexpr uint8_t kIgnoreAll = 0x3F, kIgnoreDefault = kIgnoreV5 | kIgnoreV33;
// 화면 줄 순서: 전체 5V, 센서 3.3V, SEN68, SCD41, SHT45, ZE07-CO
constexpr int kIgnoreRows = 6;
constexpr uint8_t kIgnoreRowBit[kIgnoreRows] = {kIgnoreV5, kIgnoreV33, kIgnoreSen68, kIgnoreScd41, kIgnoreSht45, kIgnoreZe07};
inline const char* ignoreRowLabel(int i) {
  static const char* const k[kIgnoreRows] = {"전체 5V", "센서 3.3V", "SEN68", "SCD41", "SHT45", "ZE07-CO"};
  return i >= 0 && i < kIgnoreRows ? k[i] : "?";
}
inline int ignoreCount(uint8_t mask) {
  int n = 0;
  for (uint8_t b : kIgnoreRowBit) n += (mask & b) ? 1 : 0;
  return n;
}

struct Settings {
  bool always_on = false;
  bool screen_flip = false;    // 화면 180° 돌리기 (사용자 2026-12-29 "빵판 테스트베드 화면을 180 도 돌려줄래?"): 빌드 방향 AQ_TFT_ROTATION의 반대
  int brightness_pct = 60;     // 10 ~ 100, 10 단위 (조도 센서 없음 → 고정값)
  int screen_timeout_s = 30;   // 10 ~ 300, 10 단위
  int menu_timeout_s = 30;     // 메인 복귀: 메인 밖 화면에서 터치 없이 이 시간 뒤 메인으로 (B1, kMenuTimeoutRange)
  int altitude_m = 0;          // 0 ~ 3000, 10 단위
  // 취침 모드 (REQ-UI-38·39, DES-UI-06): 현지 시각 시작~끝(분, 10분 단위, 자정 넘김), 취침 밝기
  bool sleep_enabled = false;
  int sleep_start_min = 23 * 60;
  int sleep_end_min = 7 * 60;
  int sleep_brightness_pct = 10;  // 5 ~ 100, 5 단위
  Threshold thr[kItemCount];   // 경고·위험 기준 (기본 = 공식 기본값 §4.2)
  // 메인 화면 구성 (REQ-UI-41, DEC-UI-32)
  uint8_t main_layout = kLayoutAll;
  uint8_t main_rows[kMainRows];  // 선택 모드 2~5행 항목 (rowItemValid)
  uint8_t temp_source_mode = kTempAuto;  // 온습도 출처 (TempSourceMode)
  // 연결 끄기 (B11, 0.4.0). 끔 = 상태바 아이콘 회색, 켬인데 연결 불능 = 빨간 빗금
  // wifi_enabled false: 무선 끔 (API·OTA·허브 시각 없음, 다시 켜기는 화면에서만)
  // hub_enabled false: 허브로 push 안 함, 구독 안 받음, 허브(구독 주소)의 API 요청 거부 → 앱에서 오프라인
  bool wifi_enabled = true;
  bool hub_enabled = true;
  // 센서 기능 (메뉴 › 센서 › 센서 기능, 0.4.1)
  int fan_clean_days = 7;      // SEN68 자동 팬 청소 주기 (일), 0 = 끔 (REQ-SEN-13)
  bool scd41_fast = false;     // SCD41 측정 간격: false 30초(저전력) / true 5초
  bool scd41_asc = true;       // SCD41 CO2 자동 보정(ASC) 켬
  // I2C 속도 (메뉴 › I2C 상태/설정, 사용자 2026-12-26): 25·50·100 kHz. 0 = 빌드 기본 (AQ_I2C_HZ, sensors::i2cHzFor)
  uint8_t i2c_khz = 0;
  uint8_t ignore_mask = kIgnoreDefault;  // 센서 값 무시 (IgnoreBit)
  // SmartThings 연결 방식 (개발자 메뉴, 사용자 2026-12-28 "자동이면 허브 연결을 기본으로 하고, 직결은 차순위로"):
  // kStModeAuto 자동 (허브 우선, 허브가 10분 없으면 직결) / kStModeHub 허브만 / kStModeDirect 직결만. 상태는 lib/st_mode
  uint8_t st_mode = 0;  // kStModeAuto
  // 직결 켬 (개발자 메뉴, 사용자 2026-12-28): 끔이면 직결 시작 안 함·보내기 멈춤. 자동 + 끔 = 허브만, 직결 + 끔 = 아무 데도 안 보냄
  bool st_direct_enabled = true;

  Settings() {
    for (int i = 0; i < kItemCount; ++i) thr[i] = defaultThreshold(i);
    for (int k = 0; k < kMainRows; ++k) main_rows[k] = kDefaultMainRows[k];
  }
};

// 메인 쪽 넘기기 (B2): 선택 구성의 2쪽부터 고르지 않은 나머지 항목 (온도·습도 제외, 메인 순서)을 쪽마다 kMainRows줄.
// 1쪽은 고른 4줄. 전체 구성은 1쪽뿐 (모든 값이 이미 보임)
inline int mainExtraItems(const Settings& s, uint8_t* out) {
  int n = 0;
  for (int id = kRowItemFirst; id < kItemCount; ++id) {
    bool chosen = false;
    for (int k = 0; k < kMainRows; ++k) chosen = chosen || s.main_rows[k] == id;
    if (!chosen) out[n++] = static_cast<uint8_t>(id);
  }
  return n;
}
inline int mainPageCount(const Settings& s) {
  if (s.main_layout != kLayoutSelect) return 1;
  uint8_t extra[kRowItemCount];
  return 1 + (mainExtraItems(s, extra) + kMainRows - 1) / kMainRows;
}
// page쪽 k번째 줄의 항목, 빈 줄이면 -1
inline int mainRowItem(const Settings& s, int page, int k) {
  if (k < 0 || k >= kMainRows) return -1;
  if (page <= 0) return rowItemValid(s.main_rows[k]) ? s.main_rows[k] : -1;
  uint8_t extra[kRowItemCount];
  const int n = mainExtraItems(s, extra), i = (page - 1) * kMainRows + k;
  return i < n ? extra[i] : -1;
}

// 설정의 취침 모드 칸 → 판정용 일정 (REQ-UI-38·39, DES-UI-06). 범위는 sanitize가 보장
inline SleepSchedule sleepScheduleOf(const Settings& s) {
  SleepSchedule d;
  d.enabled = s.sleep_enabled;
  d.start_min = static_cast<uint16_t>(s.sleep_start_min);
  d.end_min = static_cast<uint16_t>(s.sleep_end_min);
  d.brightness_pct = static_cast<uint8_t>(s.sleep_brightness_pct);
  return d;
}

// SmartThings 연결 방식 (Settings::st_mode). SDK 없는 펌웨어는 무엇을 골랐든 허브만 (cfg::hubActive)
constexpr uint8_t kStModeAuto = 0, kStModeHub = 1, kStModeDirect = 2;
constexpr int kStModeCount = 3;
inline bool stModeValid(int m) { return m >= 0 && m < kStModeCount; }

// I2C 속도 버튼 (사용자 2026-12-26 "I2C 통신 속도 설정"). 위 100은 SEN6x 최대 100 kbit/s (docs/sensors.md),
// 아래 제한은 세 센서 모두 없음 (SCD4x 0~400 kHz, SHT4x·SEN6x I2C 표준 모드)
constexpr int kI2cKhzCount = 3;
constexpr uint8_t kI2cKhzChoices[kI2cKhzCount] = {25, 50, 100};
inline bool i2cKhzValid(int k) { return k == 25 || k == 50 || k == 100; }

// 숫자 설정 범위 (메뉴 −/+, 설정 sanitize, API 검사가 같이 씀)
struct NumberRange {
  int min, max, step;
};
constexpr NumberRange kBrightnessRange{10, 100, 10};
constexpr NumberRange kTimeoutRange{10, 300, 10};
constexpr NumberRange kMenuTimeoutRange{10, 300, 10};  // 메인 복귀 (초), 기본 30 (B1)
constexpr NumberRange kAltitudeRange{0, 3000, 10};
constexpr NumberRange kSleepTimeRange{0, 1430, 10};       // 분
constexpr NumberRange kSleepBrightnessRange{5, 100, 5};
constexpr NumberRange kTzRange{-720, 840, 15};            // 시간대 (분), 기본 +540
constexpr NumberRange kFanCleanDaysRange{0, 30, 1};       // SEN68 팬 청소 주기 (일), 기본 7, 0 = 끔
constexpr NumberRange kFrcRange{400, 2000, 10};
constexpr int kFrcDefaultPpm = 420;  // 실외 공기 기준

}  // namespace ui
