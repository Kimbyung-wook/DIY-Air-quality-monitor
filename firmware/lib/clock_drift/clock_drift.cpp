#include "clock_drift.h"

#include <math.h>

namespace drift {

void Learner::reset() {
  src_ = Source::None;
  n_ = 0;
  sx_ = sy_ = sxx_ = sxy_ = syy_ = 0;
}

// y = (ref − mono) 의 기울기 b: ref 경과 = mono 경과 × (1 + b) → 단조 시계 오차 ppm = −b / (1 + b) × 1e6
bool Learner::fit(double* slope, double* sigma_slope) const {
  if (n_ < 2) return false;
  const double n = n_;
  const double vxx = sxx_ - sx_ * sx_ / n;
  if (vxx <= 0) return false;
  const double vxy = sxy_ - sx_ * sy_ / n;
  const double b = vxy / vxx;
  *slope = b;
  if (sigma_slope != nullptr) {
    double s2 = prec_ * prec_;
    if (n_ > 2) {
      const double vyy = syy_ - sy_ * sy_ / n;
      const double rss = vyy - b * vxy;
      const double r2 = rss > 0 ? rss / (n - 2) : 0;
      if (r2 > s2) s2 = r2;  // 실제 흔들림이 더 크면 그것으로
    }
    *sigma_slope = sqrt(s2 / vxx);
  }
  return true;
}

SegmentView Learner::segment() const {
  SegmentView v;
  v.src = src_;
  v.n = n_;
  v.span_s = n_ > 0 ? last_x_ : 0;
  double b = 0, sb = 0;
  if (fit(&b, &sb)) {
    v.ppm = -b / (1 + b) * 1e6;
    v.sigma_ppm = n_ > 2 ? sb * 1e6 : 0;
  }
  return v;
}

bool Learner::learnFrom(double ppm, double sigma_ppm, double span_s) {
  if (fabs(ppm) > kMaxPpm) return false;
  const double s = sigma_ppm < kFloorSigmaPpm ? kFloorSigmaPpm : sigma_ppm;
  const double w = 1.0 / (s * s);
  if (!l_.valid) {
    l_.valid = true;
    l_.ppm = static_cast<float>(ppm);
    l_.weight = static_cast<float>(w > kMaxWeight ? kMaxWeight : w);
  } else {
    double wo = l_.weight;
    const double k = w / (wo + w);
    l_.ppm = static_cast<float>(l_.ppm + k * (ppm - l_.ppm));
    wo += w;
    l_.weight = static_cast<float>(wo > kMaxWeight ? kMaxWeight : wo);
  }
  l_.learned_h += static_cast<float>(span_s / 3600.0);
  return true;
}

bool Learner::close() {
  bool changed = false;
  double b = 0, sb = 0;
  if (n_ >= kMinSamples && last_x_ >= kMinSpanS && fit(&b, &sb)) {
    const double ppm = -b / (1 + b) * 1e6, sp = sb * 1e6;
    if (sp <= kMaxSigmaPpm) changed = learnFrom(ppm, sp, last_x_);
  }
  reset();
  return changed;
}

bool Learner::add(Source src, double mono_s, double ref_s, double precision_s) {
  if (src == Source::None || precision_s <= 0) return false;
  bool changed = false;
  if (n_ > 0 && (src != src_ || mono_s < x0_ + last_x_)) changed = close();  // 출처 바뀜·단조 시계가 뒤로 (부팅)
  const double yv = ref_s - mono_s;
  if (n_ > 0) {
    const double x = mono_s - x0_;
    // 예측: 구간 기울기 (없으면 배운 값, 그것도 없으면 0)
    double b = 0;
    if (!fit(&b, nullptr)) b = l_.valid ? -l_.ppm * 1e-6 / (1 + l_.ppm * 1e-6) : 0;
    double pred;
    if (n_ >= 2) {
      const double mx = sx_ / n_, my = sy_ / n_;
      pred = my + b * (x - mx);
    } else {
      pred = 0 + b * x;
    }
    const double gap = x - last_x_;
    const double allow = kJumpS + kMaxPpm * 1e-6 * gap + 2 * precision_s;
    if (fabs((yv - y0_) - pred) > allow) {
      changed = close() || changed;  // 시각이 뜀: 앞 구간까지만, 이 표본부터 새 구간
    }
  }
  if (n_ == 0) {
    src_ = src;
    prec_ = precision_s;
    x0_ = mono_s;
    y0_ = yv;
    last_x_ = 0;
  }
  const double x = mono_s - x0_, y = yv - y0_;
  ++n_;
  sx_ += x;
  sy_ += y;
  sxx_ += x * x;
  sxy_ += x * y;
  syy_ += y * y;
  last_x_ = x;
  if (precision_s > prec_) prec_ = precision_s;
  if (last_x_ >= kCommitSpanS) {
    // 길게 이어진 구간: 배우고 이 표본에서 새로 시작 (끝 표본을 새 구간 첫 표본으로)
    const bool c = close();
    changed = c || changed;
    src_ = src;
    prec_ = precision_s;
    x0_ = mono_s;
    y0_ = yv;
    n_ = 1;
    last_x_ = 0;
  }
  return changed;
}

bool Learner::saveDue(double mono_s) const {
  if (!l_.valid) return false;
  if (!saved_any_ || !saved_.valid) return true;  // 처음 배운 값은 바로 (부르는 쪽이 begin 때 saved()로 불러온 값을 알려 줌)
  if (mono_s - saved_at_s_ < kSaveGapS) return false;
  return fabs(l_.ppm - saved_.ppm) >= kSaveChangePpm;
}

}  // namespace drift
