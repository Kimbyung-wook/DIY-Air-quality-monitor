// 그래프 축 계산 (UI_DESIGN.md §3.2, REQ-UI-20, DEC-UI-31). 하드웨어 무관, native 테스트: test/test_ui
//   세로축: 데이터와 경고선을 포함, 최소 폭 보장, 5% 여유, 1·2·2.5·5 × 10^n 눈금 4~6칸, 축 끝을 눈금에 맞춤
//   시간축: 10분 = 2분, 1시간 = 15분, 24시간 = 6시간, 30일 = 10일 간격
#pragma once

#include <stddef.h>

namespace ui {

struct GraphScale {
  float lo, hi;   // 축 아래·위 끝 (step의 배수)
  float step;     // 눈금 간격
  int decimals;   // 눈금 값 소수 자릿수 (step이 정수면 0, 아니면 1)
};

// data_lo~data_hi: 유효한 점의 최소·최대 (점이 하나라도 있을 때만 부름).
// marks[n_marks]: 범위에 꼭 넣을 값 (경고선). min_span > 0: 세로축 최소 폭 (ItemInfo::min_span).
// allow_negative=false면 아래 끝을 0 밑으로 내리지 않음 (온도만 true)
GraphScale graphScale(float data_lo, float data_hi, const float* marks, int n_marks, float min_span,
                      bool allow_negative);

// 시간축 칸 수 (period = hist::Period 순서 0~3, 범위 밖은 0번)
int graphTimeDivs(int period);
// 시간축 눈금 글자: j = 0 (가장 옛날, 단위 포함 "-10분") ~ graphTimeDivs (오른쪽 끝 "지금"), 가운데는 숫자만 "-8".
// offset_points > 0 (시간 이동, REQ-UI-45): 오른쪽 끝도 숫자 "-30" (화면이 파랑으로), 나머지는 그만큼 더 옛날
void graphTimeLabel(char* buf, size_t n, int period, int j, int offset_points = 0);
// 점이 아직 없을 때 안내 ("모으는 중 (10초에 한 점)" …)
const char* graphWaitText(int period);

}  // namespace ui
