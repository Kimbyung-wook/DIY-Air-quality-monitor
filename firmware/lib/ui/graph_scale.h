// 그래프 축 계산 (UI_DESIGN.md §3.2, REQ-UI-20, DEC-UI-31). 하드웨어 무관, native 테스트: test/test_ui
//   세로축: 데이터와 경고선을 포함, 최소 폭 보장, 5% 여유, 1·2·2.5·5 × 10^n 눈금 4~6칸, 축 끝을 눈금에 맞춤
//   시간축: 10분 = 2분, 1시간 = 15분, 24시간 = 6시간, 30일 = 10일 간격. 눈금은 시각에 붙어 그래프와 같이 움직임 (DEC-UI-43)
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

// 시간 눈금 간격 (점 수, period = hist::Period 순서 0~3, 범위 밖은 0번): 12 (2분) · 15 (15분) · 36 (6시간) · 60 (10일).
// 눈금은 '지금에서 d점 전'의 d가 이 값의 배수인 곳 (시각에 붙음: 끌어도 눈금과 데이터가 같이 움직임)
int graphTickPoints(int period);
// 시간 글자의 단위 "분"·"분"·"시간"·"일" (가로축 맨 왼쪽에 한 번)
const char* graphTimeUnit(int period);
// 지금에서 d점 전을 단위 숫자로: 0 → "지금", 정수면 "-6", 아니면 소수 한 자리 "-1.2" (끌어서 점 단위로 멈출 때).
// 분 단위(10분·1시간 그래프)는 60분 이상이면 "시간:분" ("-5:45", 분은 반올림)
void graphAgoLabel(char* buf, size_t n, int period, int d_points);
// 점이 아직 없을 때 안내 ("모으는 중 (10초에 한 점)" …)
const char* graphWaitText(int period);

}  // namespace ui
