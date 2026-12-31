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
// 쓰는 값 = 확정 값(닫힌 구간들, 부팅 때 NVS에서) + 진행 중 구간(기준을 넘었으면)을 매번 새로 합친 값 (같은 구간 두 번 안 셈).
//   전원을 갑자기 꺼도 저장된 합친 값이 남음. 다음 부팅은 단조 시계가 새로 시작 → 새 구간만 더함 (저장 값에 든 구간은 다시 안 셈)
// 저장 (부르는 쪽이 NVS): 처음 쓸 만해지면 바로 / 무게(1/σ²)가 저장 때의 2배 이상이고 1시간 지남 (σ가 크게 좋아짐, 상한까지 몇 번)
//   / 하루 지나고 0.5ppm 넘게 바뀜 / 이 부팅에서 아직 안 썼고 진행 중 구간이 쓸 만해져 0.5ppm 넘게 바뀌었거나 무게 1.25배
//   (하루 안에 전원을 빼는 사용에서도 부팅마다 한 번 남김. 구간이 쓸 만해지려면 약 16시간 → 하루 1~2번 이하)
//   / 계획된 재시작 직전 바뀌었으면 (changedSinceSave)
// 빨리 배우기 (사용자 2026-12-28 "내일 오전 9시 전에 끝나도록"): 배우는 동안 허브 시각을 약 60~90초마다 받음
//   (/api/status hub_registered=false → 드라이버가 FORCE_RESUB_GAP_S 60초 간격으로 다시 구독하며 time을 줌, 드라이버 안 고침).
//   그만: 쓰는 값의 불확도 kFastStopSigmaPpm 이하, 켠 지 kFastMaxS, 부팅 때 불러온 값이 이미 그만큼 좋음.
//   60초 표본의 최소제곱 불확도는 1초 내림 오차가 이웃끼리 상관돼도 실제 RMS보다 약간 큼 (흉내: 6시간 RMS 2.7 / σ 3.3ppm,
//   8시간 1.9 / 2.2) → 그대로 씀. 표본 3000개(50시간)에도 double 누적 정밀도 충분 (시험)
// 보정: 켜져 있는 동안만 (전원이 꺼져 있던 시간은 안 고침), 값이 없으면 아무것도 안 함
#pragma once
#include <stdint.h>

namespace drift {

enum class Source : uint8_t { None, Hub, Ntp, Server };  // Ntp = 직결 (정밀도 0.05초, lib/st_ntp). Server는 안 씀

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
constexpr uint32_t kSaveGapS = 24 * 3600;     // 바뀐 값 저장은 하루 한 번 이하
constexpr uint32_t kSaveBetterGapS = 3600;    // 불확도가 크게 좋아진 저장 사이 최소 간격
constexpr double kSaveBetterWeight = 2.0;     // 무게가 저장 때의 이 배수 이상이면 저장 (σ가 1/√2 이하로)
constexpr double kFastStopSigmaPpm = 2.0;    // 빨리 배우기 그만 (60초 표본이면 약 8시간)
constexpr uint32_t kFastMaxS = 24 * 3600;     // 빨리 배우기 상한 (켠 뒤)
constexpr double kSaveBootWeight = 1.25;      // 부팅마다 한 번: 진행 중 구간으로 무게가 이 배수 이상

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
  bool usable = false;   // 불확도·길이·표본 수 기준을 넘어 쓰는 값에 들어감
};

class Learner {
 public:
  void begin(const Learned& saved) {
    l_ = saved;
    boot_ = saved;
  }
  // 허브 시각을 자주 받고 싶은지 (빨리 배우기). mono_s = 지금 단조 시계
  bool fastWanted(double mono_s) const;
  // 새 부팅이면 begin 뒤 아무것도 안 해도 됨 (구간은 RAM에만). mono_s = 보정 안 한 단조 시계 초,
  // ref_s = 확정 시각 (UTC 초, 소수 가능), precision_s = 표본 흔들림. 배운 값이 바뀌면 true
  bool add(Source src, double mono_s, double ref_s, double precision_s);
  // 지금 구간을 닫음 (배울 만하면 배움). 배운 값이 바뀌면 true
  bool close();

  Learned learned() const;                         // 쓰는 값 (확정 + 진행 중 구간)
  const Learned& committed() const { return l_; }  // 닫힌 구간까지만
  SegmentView segment() const;
  // 저장할지 (위 규칙). mono_s = 지금 단조 시계
  bool saveDue(double mono_s) const;
  bool changedSinceSave() const;  // 계획된 재시작 직전: 저장한 값과 다름
  // 저장했을 때 (부팅 때 불러온 값도 한 번 부름 = 이 부팅 첫 부름은 저장이 아님)
  void saved(double mono_s) {
    saved_ = learned();
    saved_any_ = true;
    saved_at_s_ = mono_s;
    if (boot_saves_ < 255) ++boot_saves_;
  }

 private:
  void addSample(Source src, double mono_s, double ref_s, double precision_s);
  static bool merge(Learned* l, double ppm, double sigma_ppm, double span_s);
  bool usable(double* ppm, double* sigma_ppm) const;
  void reset();
  bool fit(double* slope, double* sigma_slope) const;

  Learned l_;
  Learned boot_;  // 부팅 때 불러온 값
  Learned saved_;
  bool saved_any_ = false;
  uint8_t boot_saves_ = 0;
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
