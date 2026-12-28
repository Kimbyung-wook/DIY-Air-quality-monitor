// 시계 밀림 학습·자동 보정 (하드웨어 무관, 사용자 2026-12-28 "오프라인 일 때 이를 자체 보정 … 자동 자체 보정", "1번만 진행해도 돼").
// 보드 수정 진동자의 오차(ppm)를, 보정 안 한 단조 시계(esp_timer)와 확정 시각(허브)의 짝으로 배워 NVS에 두고,
// 켜져 있는 동안 그만큼 시스템 시계를 조금씩 고침. 기기 쪽(NVS·adjtime)은 src/app/clock_drift_ctl.
//
// 표본: 허브 시각은 /api/subscribe의 time (edge-driver init.lua: 구독 다시 등록 RESUBSCRIBE_EVERY_S = 3600 → 약 1시간마다,
//   그 밖에 기기 재시작·시각 없음 때). 1초 단위(os.time)이고 전달 지연(수십~수백 ms)이 있음 → 표본 하나의 흔들림 약 ±0.5초.
//   시계를 맞추지 않은 표본(5초 안)도 배우는 데 씀. 화면에서 손으로 맞춘 시각은 표본이 아님.
// 구간: 같은 출처·같은 부팅의 표본 묶음. 기울기(최소제곱)로 ppm, 불확도 = 흔들림 / sqrt(Σ(x−x̄)²).
//   1시간 간격 표본에서 흔들림 0.35초면 12시간 약 7ppm, 24시간 약 2.5ppm, 48시간 약 0.9ppm
//   → 불확도 kMaxSigmaPpm 이하이고 kMinSpanS·kMinSamples 이상일 때만 배움 (짧은 구간은 버림)
//   끊는 때: 부팅(단조 시계 새로 시작), 출처가 바뀜, 시각이 뜀(예측과 kJumpS 넘게 다름), kCommitSpanS가 지남.
//   2초 안쪽 뜀은 표본 흔들림과 못 가름 → 잔차로 불확도가 커져 덜 반영됨
// 합치기: 구간 값마다 무게 1/σ², 옛 값과 섞되 무게 합을 kMaxWeight로 묶어 온도 등 천천한 변화를 따라감
// 보정: 켜져 있는 동안만 (전원이 꺼져 있던 시간은 안 고침), 값이 없으면 아무것도 안 함
#pragma once
#include <stdint.h>

namespace drift {

enum class Source : uint8_t { None, Hub, Ntp, Server };  // Ntp·Server는 나중 (출처마다 정밀도를 다르게 넘김)

constexpr double kHubPrecisionS = 0.35;  // 허브 표본 흔들림 (1초 단위 ÷ √12 ≈ 0.29 + 지연 흔들림)
constexpr double kMaxPpm = 100.0;        // 이 밖은 버림 (수정 진동자 ±10~50ppm)
constexpr double kMaxSigmaPpm = 5.0;     // 구간 불확도가 이보다 크면 안 배움
constexpr uint32_t kMinSpanS = 6 * 3600;
constexpr int kMinSamples = 4;
constexpr uint32_t kCommitSpanS = 48 * 3600;  // 끊기지 않아도 이만큼이면 배우고 새 구간 (0.9ppm 안팎)
constexpr double kJumpS = 2.0;           // 예측과 이만큼 + 100ppm×간격 넘게 다르면 시각이 뜀
constexpr double kFloorSigmaPpm = 0.5;   // 무게 계산 때 불확도 최소
constexpr double kMaxWeight = 1.0 / (0.7 * 0.7);  // 무게 합 상한 (σ 0.7ppm 상당) → 48시간 구간 하나가 약 35% 반영 (온도 등 천천한 변화를 1~2주에 따라감)
constexpr double kSaveChangePpm = 0.5;   // 저장: 이만큼 바뀌었거나 처음일 때만
constexpr uint32_t kSaveGapS = 24 * 3600;     // 저장은 하루 한 번 이하

// NVS에 두는 배운 값
struct Learned {
  bool valid = false;
  float ppm = 0;         // 단조 시계가 빠름(+)/느림(−): (단조 경과 − 실제 경과) / 실제 경과 × 1e6
  float weight = 0;      // 1/σ² 합 (kMaxWeight 이하)
  float learned_h = 0;   // 배운 구간 시간 합
};

struct SegmentView {
  Source src = Source::None;
  int n = 0;
  double span_s = 0;
  double ppm = 0;
  double sigma_ppm = 0;  // n < 3이면 0 (모름)
};

class Learner {
 public:
  void begin(const Learned& saved) { l_ = saved; }
  // 새 부팅이면 begin 뒤 아무것도 안 해도 됨 (구간은 RAM에만). mono_s = 보정 안 한 단조 시계 초,
  // ref_s = 확정 시각 (UTC 초, 소수 가능), precision_s = 표본 흔들림. 배운 값이 바뀌면 true
  bool add(Source src, double mono_s, double ref_s, double precision_s);
  // 지금 구간을 닫음 (배울 만하면 배움). 배운 값이 바뀌면 true
  bool close();

  const Learned& learned() const { return l_; }
  SegmentView segment() const;
  // 저장할지 (하루 한 번 이하, 의미 있게 바뀌었을 때만). mono_s = 지금 단조 시계
  bool saveDue(double mono_s) const;
  void saved(double mono_s) {
    saved_ = l_;
    saved_any_ = true;
    saved_at_s_ = mono_s;
  }

 private:
  bool learnFrom(double ppm, double sigma_ppm, double span_s);
  void reset();
  bool fit(double* slope, double* sigma_slope) const;

  Learned l_;
  Learned saved_;
  bool saved_any_ = false;
  double saved_at_s_ = 0;
  // 구간 (첫 표본 기준 상대값으로 누적: double 정밀도 유지)
  Source src_ = Source::None;
  double prec_ = 0;
  double x0_ = 0, y0_ = 0;  // 첫 표본 mono, (ref − mono)
  double last_x_ = 0;
  int n_ = 0;
  double sx_ = 0, sy_ = 0, sxx_ = 0, sxy_ = 0, syy_ = 0;
};

// 보정: 단조 시계 경과 dt_mono 동안 시스템 시계에 더할 초. 빠르면(+) 빼고 느리면(−) 더함
inline double correctionS(double ppm, double dt_mono_s) { return -dt_mono_s * ppm * 1e-6 / (1.0 + ppm * 1e-6); }

}  // namespace drift
