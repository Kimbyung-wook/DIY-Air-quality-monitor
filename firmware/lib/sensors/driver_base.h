// I2C 센서 드라이버 공통: 막지 않는 단계 실행(명령 → 데이터시트 대기 → 읽기)과 오류·재시도 규칙.
//
// 상태 규칙 (sensors::State)
//   Missing : 부팅 후 한 번도 응답한 적 없음 (초기화 단계 실패). kRetryMs마다 다시 시도
//   Warmup  : 응답은 하지만 값이 아직 유효하지 않음 (센서별 정의)
//   Ok      : 값 갱신 중
//   Error   : 응답하던 장치가 kMaxFails번 연속 실패(NACK·CRC·타임아웃) → 값 NAN, 버스 복구 요청,
//             kRetryMs 뒤 초기화부터 다시
#pragma once

#include <stdint.h>

#include "readings.h"
#include "sensirion_i2c.h"

namespace sensors {

struct DriverStats {
  uint32_t ok = 0;        // 성공한 측정 읽기
  uint32_t nack = 0;      // NACK (쓰기·읽기)
  uint32_t crc = 0;       // CRC 오류
  uint32_t timeout = 0;   // 데이터가 제때 안 나옴
  uint32_t restarts = 0;  // 초기화부터 다시 시작한 횟수
};

class DriverBase {
 public:
  static const uint8_t kMaxFails = 3;       // 연속 실패 허용 횟수 (그 다음 Error)
  static const uint32_t kRetryMs = 5000;    // Missing·Error에서 다시 초기화하기까지
  static const uint32_t kInitRecoveries = 3;  // 한 번도 응답 안 한 장치의 초기화 실패 때 복구 요청 횟수
  static const uint32_t kFailRetryMs = 100; // 한 번 실패 후 다시 시도까지

  State state() const { return state_; }
  const DriverStats& stats() const { return stats_; }
  // 부팅 뒤 한 번이라도 응답(초기화 통과)했는지. 주기 I2C 점검이 미연결 센서를 문제로 세지 않으려고 씀
  bool everOk() const { return ever_ok_; }
  // Error로 넘어가게 한 마지막 실패 (Error 동안만, 정상이 되면 None)
  FailKind errorCause() const { return state_ == State::Error ? cause_ : FailKind::None; }
  FailKind lastError() const { return cause_; }  // 마지막 Error 원인 (정상이 돼도 남음, /api/info link last_error)
  // 초기화 순서를 처음부터 다시 (다른 코드가 센서에 직접 명령을 보낸 뒤 등). SEN68은 측정을 멈추지 않음
  void reinit(uint32_t now) {
    fails_ = 0;
    restart();
    due_ = now;
  }
  // 버스 복구(9펄스)가 필요하다고 판단함. SensorHub가 읽고 지움
  bool takeRecoveryRequest() {
    const bool r = want_recovery_;
    want_recovery_ = false;
    return r;
  }

 protected:
  bool due(uint32_t now) const { return timeReached(now, due_); }
  void waitMs(uint32_t now, uint32_t ms) { due_ = now + ms; }
  // 기다리는 시간이 ms보다 길면 지금부터 ms로 줄임 (주기 설정을 짧게 바꿨을 때 긴 대기를 다 기다리지 않게)
  void shortenWait(uint32_t now, uint32_t ms) {
    if (!due(now) && due_ - now > ms) due_ = now + ms;
  }

  void count(Xfer x) {
    if (x == Xfer::Nack) {
      ++stats_.nack;
      last_fail_ = FailKind::Nack;
    }
    if (x == Xfer::Crc) {
      ++stats_.crc;
      last_fail_ = FailKind::Crc;
    }
  }
  // 데이터가 제때 안 나옴
  void countTimeout() {
    ++stats_.timeout;
    last_fail_ = FailKind::Timeout;
  }
  // 측정이 정상으로 읽힘
  void noteOk() {
    fails_ = 0;
    ever_ok_ = true;
    ++stats_.ok;
  }
  // 초기화 단계 실패: 바로 Missing/Error로 두고 kRetryMs 뒤 처음부터
  void failInit(uint32_t now) {
    ++stats_.restarts;
    fails_ = 0;
    // 응답하던 장치가 실패하면 늘 복구 요청. 한 번도 응답 안 한 장치도 처음 kInitRecoveries번은 요청
    // (부팅 직후 SDA가 붙잡힌 경우 대비, 2026-12-23. 아예 없는 장치 때문에 계속 복구하지 않게 횟수 제한)
    if (ever_ok_ || stats_.restarts <= kInitRecoveries) want_recovery_ = true;
    enter(ever_ok_ ? State::Error : State::Missing);
    waitMs(now, kRetryMs);
    restart();
  }
  // 측정 중 실패: kMaxFails번까지는 잠깐 뒤 재시도(true 반환), 넘으면 Error + 초기화부터(false)
  bool failRun(uint32_t now) {
    ever_ok_ = true;  // 초기화는 통과했으니 '없음'이 아님
    if (++fails_ < kMaxFails) {
      waitMs(now, kFailRetryMs);
      return true;
    }
    failInit(now);
    return false;
  }
  // 상태 바꾸기. Error·Missing으로 가면 값을 NAN으로 (clear_values=false면 값 유지:
  // 통신은 되는데 센서 자체가 상태 레지스터로 오류를 알린 경우, SEN68)
  void enter(State s, bool clear_values = true) {
    if (s == state_) return;
    if (s == State::Error) cause_ = last_fail_;  // 넘어가게 한 마지막 실패 (횟수 비교로 추측하지 않음)
    state_ = s;
    if (clear_values && (s == State::Error || s == State::Missing)) clearValues();
  }
  virtual void clearValues() = 0;  // 값 NAN으로
  virtual void restart() = 0;      // 단계를 초기화 처음으로

  uint32_t due_ = 0;
  State state_ = State::Missing;
  uint8_t fails_ = 0;
  bool ever_ok_ = false;
  bool want_recovery_ = false;
  DriverStats stats_;
  FailKind last_fail_ = FailKind::None;  // 가장 최근 실패
  FailKind cause_ = FailKind::None;      // Error로 넘어갈 때의 last_fail_
};

}  // namespace sensors
