// SHT45 (I2C 0x44) 드라이버: 기준 온습도
//
// 출처: SHT4x 데이터시트 v7.3 (2026-06). 1바이트 명령 (§4.5 Table 8), 시간은 Table 5 최대값보다 조금 길게
//   0x94 soft reset (tSR 최대 1ms → 2ms 대기)
//   0x89 read serial number → 2워드 + 각 CRC (§4.7). 처리 시간은 데이터시트에 없음 → 2ms 대기,
//     아직 바쁘면 센서가 read 헤더에 NACK (§4.1) → failInit 재시도
//   0xFD 고정밀 측정 (tMEAS,h 최대 8.3ms → 10ms 대기) → [T hi, lo, CRC, RH hi, lo, CRC] (§4.3)
//   T = −45 + 175·raw/65535 °C, RH = −6 + 125·raw/65535 %RH, 0~100으로 자르기 권장 (§4.6)
//   CRC-8 다항식 0x31, 초기값 0xFF (§4.4, Sensirion 공통). 클록 스트레칭 없음 (§4.1)
//   히터: 메뉴 › 센서 기능 '가열'(2초 누름)으로만 0x39 한 번 (200 mW 1초 뒤 고정밀 측정, §4.9 Table 8, tHeater 최대 1.1초).
//     그 뒤 kSht45HoldMs(5분) 동안 온습도를 내지 않음 (Readings temp_c·rh NAN, sht45_held) → 대표 온습도는 자동이면
//     SEN68 → SCD41로 넘어가고, SHT45 고정이면 값 없음 (bridge::pickTemperature). 상태는 그대로 (오류 아님).
//     최대 듀티 10% (§4.9) → 가열 시작끼리 kHeatMinGapMs 이상
//   원격 제어 멈춤 (0.4.2, POST /api/control sht45_stop/start, 최대 300초): 측정 명령을 안 보냄 (SHT45는 명령 사이 idle =
//     측정 전류 없음). 그동안 온습도는 가열 보류와 같이 내지 않음 (sht45_held → 대표 온습도는 다른 센서), 상태는 그대로
#pragma once

#include "driver_base.h"
#include "sensor_actions.h"

namespace sensors {

class Sht45Driver : public DriverBase {
 public:
  static const uint8_t kAddr = 0x44;
  static const uint32_t kPollMs = 2000;  // 측정 간격 기본 (설정 sht45_period_s 1·2·5·10·30초, 0.4.2)
  // 측정 간격 바꿈: 바로 적용 (기다리는 중이면 새 간격보다 길게 기다리지 않음). 0이면 무시
  void setPeriodMs(uint32_t now, uint32_t ms);
  uint32_t periodMs() const { return period_ms_; }
  // 보낸 명령의 응답을 기다리는 중이 아님 (측정 중이면 false: 측정 중 NACK이 정상이라 주기 점검을 미룸)
  bool quiet() const { return step_ == kIdle || step_ == kReset; }
  static const uint32_t kHeatMs = 1200;         // tHeater 최대 1.1초 + 측정 8.3ms + 여유
  static const uint32_t kHeatMinGapMs = 10000;  // 1초 가열 / 10초 = 듀티 10%
  static const uint8_t kHeatReadTries = 3;

  Sht45Driver(I2cBus& bus, Readings& out) : bus_(bus), out_(out) {}

  void begin(uint32_t now);
  void poll(uint32_t now);

  // 가열 (메뉴). 측정 순서 안이고 가열 중이 아니며 지난 가열 시작에서 kHeatMinGapMs가 지났을 때만 true
  bool canHeat(uint32_t now) const;
  bool startHeat(uint32_t now);
  bool heating() const { return heat_ != HeatPhase::None; }
  // 원격 제어 멈춤. 측정 순서 안이고 가열 중이 아닐 때만 true. resume은 멈춘 중이면 다음 poll에 측정
  bool startPause(uint32_t now);
  void resume(uint32_t now);
  bool paused() const { return paused_; }
  // 가열 뒤 값을 쓰지 않는 남은 시간 (0 = 써도 됨)
  uint32_t holdLeftMs(uint32_t now) const;
  enum class HeatResult : uint8_t { None, Done, Failed };
  HeatResult takeHeatResult() {
    const HeatResult r = heat_result_;
    heat_result_ = HeatResult::None;
    return r;
  }

  static float tempC(uint16_t raw) { return -45.0f + 175.0f * static_cast<float>(raw) / 65535.0f; }
  static float rhPct(uint16_t raw);

 private:
  enum Step : uint8_t { kReset, kSerial, kSerialRead, kIdle, kMeasureRead, kHeatRead };
  enum class HeatPhase : uint8_t { None, Pending, Running };
  void clearValues() override;
  void restart() override;
  void sendHeat(uint32_t now);
  bool sendByte(uint8_t cmd);
  void measureFail(uint32_t now, Xfer x);

  I2cBus& bus_;
  Readings& out_;
  Step step_ = kReset;
  HeatPhase heat_ = HeatPhase::None;
  HeatResult heat_result_ = HeatResult::None;
  bool heated_ = false;        // 이번 부팅에 가열한 적 있음 (heat_ms_ 유효)
  uint32_t heat_ms_ = 0;       // 마지막 가열 명령 시각
  bool holding_ = false;       // 가열 뒤 값을 내지 않는 중 (시간이 지나도 다음 측정까지 유지 → 값 빈틈 없음)
  uint8_t heat_tries_ = 0;
  uint32_t period_ms_ = kPollMs;
  uint32_t meas_ms_ = 0;  // 마지막 측정 명령 시각
  bool paused_ = false;
};

}  // namespace sensors
