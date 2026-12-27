// 전압 측정 (REQ-PWR-04, docs/spec/design.md DES-PWR-03). 하드웨어 무관, native 테스트: test/test_power
//
// 5V 레인 → 100k/100k → PIN_ADC_5V, 센서 3.3V → 100k/100k → PIN_ADC_3V3_SENSOR (NodeMCU-32S GPIO 34·35). 어댑터(src/power)가 ADC 핀 전압(mV,
// analogReadMilliVolts 16회 평균)을 넣으면 1초마다 평균 → × 분압비 + 보정 오프셋(mV) = 레일 전압
// (0.4.2 사용자 2026-12-27 "전압 보정은 오프셋을 추가하는 형식으로": 배율 v5_scale·v33_scale 대체, cfg::migrateVoltScale).
// 분압 저항이 없거나 값이 말이 안 되면 (보정 전 값이 5V 채널 2.5~6.5V, 3.3V 채널 1.5~4.5V 밖) NAN = 화면 "--".
// 범위 검사는 보정 전 값으로 (오프셋이 떠 있는 핀·0V를 값으로 만들지 않게). 1초 평균·0.1초 표본·경고 모두 보정된 값.
// 최저·최고는 부팅 후 유효한 1초 평균만.
#pragma once

#include <math.h>
#include <stdint.h>

namespace power {

struct ChannelConfig {
  float divider;     // 레일 전압 / 핀 전압 (100k/100k = 2.0)
  float valid_min;   // 이 범위 밖이면 분압기 없음·배선 오류로 보고 NAN
  float valid_max;
};

constexpr ChannelConfig kV5Channel{2.0f, 2.5f, 6.5f};
constexpr ChannelConfig kV33Channel{2.0f, 1.5f, 4.5f};

// 1초(또는 더 긴 구간)의 레일 전압 (mV). avg 0 = 값 없음. min·max는 0.1초 표본 기준
struct VoltPoint {
  uint16_t avg = 0, min = 0, max = 0;
  VoltPoint() {}
  VoltPoint(uint16_t a, uint16_t lo, uint16_t hi) : avg(a), min(lo), max(hi) {}
  bool valid() const { return avg != 0; }
};

class Channel {
 public:
  explicit Channel(const ChannelConfig& c = kV5Channel) : c_(c) {}

  static constexpr int kMaxOffsetMv = 500;  // cfg::kVoltOffsetRange와 같음
  void setOffsetMv(int mv) { offset_mv_ = (mv >= -kMaxOffsetMv && mv <= kMaxOffsetMv) ? mv : 0; }
  int offsetMv() const { return offset_mv_; }

  // 핀 전압 한 번 (mV, 이미 16회 평균한 값). 음수면 무시
  void addPinMv(int mv);

  // 핀 mV 한 번 → 레일 mV (분압비 + 보정 오프셋). 보정 전 값이 유효 범위 밖·음수면 0 = 값 없음
  uint16_t railMv(int pin_mv) const;

  // 1초마다. 평균을 내어 value() 갱신 (샘플이 없으면 NAN). 새 값이 나오면 true
  bool update(uint32_t now_ms);
  // 표본 간격 (설정 volt_sample_ms, 0.4.2). 500ms 이상이면 1초 칸에 표본이 0개가 되는 때가 있으므로
  // (loop 지연으로 칸 끝과 표본이 엇갈림) 표본이 없으면 표본 간격만큼 더 기다렸다가 칸을 닫음 → 1초 점이 비지 않음
  void setSampleMs(uint32_t ms) { sample_ms_ = ms; }

  float value() const { return value_; }
  float rawValue() const { return raw_value_; }  // 보정 전 1초 평균 (V, 메뉴 '센서 값 → 보정 값'). value()가 NAN이면 NAN
  float min() const { return min_; }
  float max() const { return max_; }
  // 마지막 1초의 평균·표본 최저·최고 (전압 그래프, voltage_history.h). value()가 NAN이면 값 없음
  VoltPoint second() const { return second_; }
  void resetMinMax() { min_ = max_ = NAN; }  // 무시를 풀 때: 그동안 떠 있던 핀 값이 최저·최고에 남지 않게
  float pinMv() const { return pin_mv_; }  // 마지막 1초 평균 핀 전압 (센서 값 화면 raw 열)

  // 보정: 멀티미터로 잰 레일 전압 → 오프셋 (잰 값 − 보정 전 값, mV 반올림). 지금 값이 없거나 ±500mV 밖이면 false
  bool calibrateTo(float measured_v);

 private:
  ChannelConfig c_;
  int offset_mv_ = 0;
  uint32_t sample_ms_ = 100;
  float railOf(float pin_mv) const { return pin_mv * c_.divider; }  // 보정 전 레일 mV
  int64_t sum_ = 0;
  int win_min_ = 0, win_max_ = 0;  // 지금 모으는 1초의 표본 최저·최고 (핀 mV)
  VoltPoint second_;
  uint32_t n_ = 0;
  uint32_t last_ms_ = 0;
  bool started_ = false;
  float value_ = NAN, raw_value_ = NAN, min_ = NAN, max_ = NAN, pin_mv_ = NAN;
};

// 경고 (DES-PWR-03): 5V < 아래, 센서 3.3V가 아래~위 밖. NAN이면 경고 아님.
// 기준은 설정 v5_low_mv·v33_low_mv·v33_high_mv (0.4.2 사용자 2026-12-27, 기본 4.60·3.20·3.40V): main이 setLimits로 넣음.
// 화면·그래프 기준선·API가 모두 이 함수를 씀
constexpr float kV5LowV = 4.60f;  // 기본값 (설정 전). 그래프 기준선은 v5LowV()
struct Limits {
  int v5_low_mv = 4600, v33_low_mv = 3200, v33_high_mv = 3400;
};
// 범위(cfg::kV5LowRange 등)는 설정이 지킴. 여기선 아래 < 위만 확인 (아니면 그대로 둠)
void setLimits(int v5_low_mv, int v33_low_mv, int v33_high_mv);
const Limits& limits();
inline float v5LowV() { return static_cast<float>(limits().v5_low_mv) / 1000.0f; }
inline float v33LowV() { return static_cast<float>(limits().v33_low_mv) / 1000.0f; }
inline float v33HighV() { return static_cast<float>(limits().v33_high_mv) / 1000.0f; }
// 비교는 mV 정수로 (4600/1000.0f와 4.60f가 float로 1비트 다를 수 있음)
inline long toMv(float v) { return lroundf(v * 1000.0f); }
inline bool v5Low(float v) { return !isnan(v) && toMv(v) < limits().v5_low_mv; }
inline bool v33OutOfRange(float v) {
  return !isnan(v) && (toMv(v) < limits().v33_low_mv || toMv(v) > limits().v33_high_mv);
}

}  // namespace power
