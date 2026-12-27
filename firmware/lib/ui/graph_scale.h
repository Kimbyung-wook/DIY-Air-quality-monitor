// 그래프 축 계산 (UI_DESIGN.md §3.2, REQ-UI-20, DEC-UI-31). 하드웨어 무관, native 테스트: test/test_ui
//   세로축: 데이터와 경고선을 포함, 최소 폭 보장, 5% 여유, 1·2·2.5·5 × 10^n 눈금 4~6칸, 축 끝을 눈금에 맞춤
//   시간축: 10분 = 2분, 1시간 = 15분, 24시간 = 6시간 간격. 눈금은 시각에 붙어 그래프와 같이 움직임 (DEC-UI-43)
#pragma once

#include <stddef.h>

namespace ui {

struct GraphScale {
  float lo, hi;   // 축 아래·위 끝 (step의 배수)
  float step;     // 눈금 간격
  int decimals;   // 눈금 값 소수 자릿수 (step이 정수면 0, 아니면 1. voltScale은 2)
};

// data_lo~data_hi: 유효한 점의 최소·최대 (점이 하나라도 있을 때만 부름).
// marks[n_marks]: 범위에 꼭 넣을 값 (경고선). min_span > 0: 세로축 최소 폭 (ItemInfo::min_span).
// allow_negative=false면 아래 끝을 0 밑으로 내리지 않음 (온도만 true)
GraphScale graphScale(float data_lo, float data_hi, const float* marks, int n_marks, float min_span,
                      bool allow_negative);

// 전압 그래프 세로축 (V, 사용자 2026-12-27): 수십 mV 변화가 보이게 데이터에만 맞추고 최소 폭 0.1V.
// 눈금 0.02·0.05·0.1·0.2·0.5·1V 가운데 6칸 안쪽, 값은 소수 2자리. 경고선은 범위에 안 넣음 (밖이면 "4.60↓")
GraphScale voltScale(float data_lo, float data_hi);

// 아래 시간 함수의 period: hist::Period 순서 0~2 (점 10초·1분·10분) + 3 = 1분 그래프 (점 1초, 전압만).
// 전압 그래프 1분·10분·1시간 → 3·0·1 (voltSpan)
constexpr int kSpan1m = 3;
constexpr int voltSpan(int volt_period) { return volt_period == 1 ? 0 : volt_period == 2 ? 1 : kSpan1m; }

// 시간 눈금 간격 (점 수, 범위 밖은 0번): 12 (2분) · 15 (15분) · 36 (6시간) · 10 (10초).
// 눈금은 '지금에서 d점 전'의 d가 이 값의 배수인 곳 (시각에 붙음: 끌어도 눈금과 데이터가 같이 움직임)
int graphTickPoints(int period);
// 시간 글자의 단위 ""·""·"시간"·"초" (가로축 맨 왼쪽에 한 번. 10분·1시간은 HH:MM이라 없음)
const char* graphTimeUnit(int period);
// 눈금 몇 개마다 글자를 쓸지: 10분 그래프는 2 (HH:MM 36px가 2분 간격 40px에 꽉 차서 4분마다), 나머지 1.
// 시각에 붙은 눈금 기준이라 끄는 동안 글자가 바뀌어 깜빡이지 않음
int graphTickLabelEvery(int period);
// 지금에서 d점 전을 단위 숫자로: 0 → "지금", 정수면 "-6", 아니면 소수 한 자리 "-1.2" (끌어서 점 단위로 멈출 때).
// 10분·1시간 그래프는 "-HH:MM" ("-05:45", "-00:45", 분은 반올림)
void graphAgoLabel(char* buf, size_t n, int period, int d_points);
// 점이 아직 없을 때 안내 ("모으는 중 (10초에 한 점)" …)
const char* graphWaitText(int period);

}  // namespace ui
