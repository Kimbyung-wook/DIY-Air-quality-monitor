// ZE07-CO (UART 9600, 주동 업로드 1초마다) 드라이버: lib/ze07 파서 + 상태
//
// 상태
//   Missing : 부팅 후 프레임을 한 번도 못 받음 (배선·전원 확인)
//   Error   : 받다가 kTimeoutMs 동안 프레임 없음 → 값 NAN
//   Warmup  : begin 후 preheat_ms 동안 (값은 채우지만 아직 믿기 어려움)
//   Ok
// 예열 시간: Winsen 매뉴얼에서 확인 못 함 (데이터시트 확인 필요) → 기본 3분, SensorHub 설정으로 조정
#pragma once

#include "bus.h"
#include "readings.h"
#include "ze07.h"

namespace sensors {

class Ze07Driver {
 public:
  static const uint32_t kTimeoutMs = 5000;
  static const uint32_t kDefaultPreheatMs = 180000;

  Ze07Driver(ByteStream* in, Readings& out) : in_(in), out_(out) {}

  void begin(uint32_t now, uint32_t preheat_ms = kDefaultPreheatMs);
  void poll(uint32_t now);  // 받은 바이트를 모두 파서에 넣음 (막지 않음)

  State state() const { return state_; }
  uint32_t frames() const { return parser_.frameCount(); }
  uint32_t badFrames() const { return parser_.errorCount(); }
  uint32_t bytes() const { return bytes_; }

 private:
  ByteStream* in_;
  Readings& out_;
  ze07::Parser parser_;
  State state_ = State::Missing;
  uint32_t begin_ms_ = 0;
  uint32_t preheat_ms_ = kDefaultPreheatMs;
  uint32_t last_frame_ms_ = 0;
  bool ever_ = false;
  uint32_t bytes_ = 0;
};

}  // namespace sensors
