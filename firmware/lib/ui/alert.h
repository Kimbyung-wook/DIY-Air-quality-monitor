// 경고·위험 판정 (UI_DESIGN.md §4). 하드웨어 무관, native 테스트: test/test_ui
//
// 조건: 초과(Over) / 미만(Under) / 범위 내(In) / 범위 외(Out). 범위 조건은 [아래, 위] 두 값.
// 히스테리시스 2% (DEC-UI-21): 등급이 오를 때는 바로, 내려갈 때는 기준을 2% 느슨하게 한 선을 벗어나야.
//   예) CO2 경고 1000 초과 → 1001에서 경고, 980 이하로 내려가야 정상
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "items.h"

namespace ui {

enum class Cond : uint8_t { Over, Under, In, Out };

struct Threshold {
  Cond cond;
  float warn[2];    // Over·Under는 [0]만 사용
  float danger[2];
};

enum Level : uint8_t { kLevelNormal = 0, kLevelWarn = 1, kLevelDanger = 2 };

constexpr float kHysteresis = 0.02f;

// 공식 기본값 (UI_DESIGN §4.2)
const Threshold& defaultThreshold(int item);

// 조건 이름 ("초과" "미만" "범위 내" "범위 외"), JSON 키 ("over" "under" "in" "out")
const char* condLabel(Cond c);
const char* condKey(Cond c);
bool condFromKey(const char* key, Cond* out);
inline bool isRangeCond(Cond c) { return c == Cond::In || c == Cond::Out; }
inline int condValueCount(Cond c) { return isRangeCond(c) ? 2 : 1; }

// 기준 편집 (REQ-UI-10): 항목별 한 칸·허용 범위 (시뮬레이터 ITEMS.step/min/max)
struct ThresholdSpec {
  float step, min, max;
};
const ThresholdSpec& thresholdSpec(int item);

// 근거 기관 (REQ-UI-12): danger=false 경고, true 위험
const char* thresholdSource(int item, bool danger);

// 경고 기준 표 순서 (UI_DESIGN §3.4): 온도 습도 PM1 PM2.5 PM10 NOx CO2 CO VOC HCHO
constexpr int kThresholdRows = kItemCount;
int thresholdRowItem(int row);

enum class ThresholdError : uint8_t {
  None,
  LowAboveHigh,     // 범위 조건에서 아래 > 위
  DangerLooser,     // 위험이 경고보다 느슨함 (§3.4 저장 검사)
  OutOfRange,       // 항목 허용 범위 밖, NaN
};
const char* thresholdErrorText(ThresholdError e);
ThresholdError validateThreshold(int item, const Threshold& t);

// 두 기준이 같은지 (조건 + 쓰는 값만 비교)
bool sameThreshold(const Threshold& a, const Threshold& b);

// 경고 기준 표·편집 화면 글자 (§3.4, REQ-UI-10·11)
// 경고(danger=false) 또는 위험 값: 하나면 "1000", 범위면 "18~26". dec = 소수 자릿수
void formatThresholdValues(char* buf, size_t n, const Threshold& t, bool danger, int dec);
// 경고 또는 위험 쪽만 같은지 (조건 + 쓰는 값). 기본값과 다르면 표에 '*'
bool sameThresholdValues(const Threshold& a, const Threshold& b, bool danger);
// 값에 소수 첫째 자리가 있으면 1, 아니면 0 (0.05 넘게 정수에서 벗어나면)
int thresholdDecimals(float v);

// 조건을 바꿀 때 값 옮기기 (시뮬레이터와 같음): 범위 ↔ 하나
Threshold changeCond(int item, const Threshold& t, Cond to);

// 히스테리시스 없이 지금 값의 등급
Level rawLevel(const Threshold& t, float v);

// 항목별로 지난 등급을 기억해 히스테리시스를 적용한다. NaN이면 정상으로 초기화.
// VOC·NOx 지수 단계 말 (사용자 2026-12-25 "비직관적인 값이라 잘 이해가 안가"): 숫자 옆에 쉬운 말.
// 따로 기준을 두지 않고 경고 기준 설정·히스테리시스를 거친 등급(LevelTracker) 그대로 → 숫자 색과 늘 같음
//   정상 "평소 수준"(짧게 "평소") · 경고 "평소보다 높음"("높음") · 위험 "매우 높음 · 환기"("매우 높음")
// VOC·NOx가 아니거나, 값 없음(NaN)·예열 중·학습 중(경고 판정 안 함, DEC-SEN-10)이면 nullptr (표시 안 함)
const char* indexLevelWord(int item, float v, bool warming, bool learning, Level lv, bool short_form);

class LevelTracker {
 public:
  Level update(int item, float v, const Threshold& t);
  Level update(int item, float v) { return update(item, v, defaultThreshold(item)); }
  Level level(int item) const { return (item >= 0 && item < kItemCount) ? static_cast<Level>(state_[item]) : kLevelNormal; }

 private:
  uint8_t state_[kItemCount] = {};
};

}  // namespace ui
