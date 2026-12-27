// I2C 사건 기록 (사용자 2026-12-25 "버스 이상 등에 대해서 동작 주기를 분석하기 위해서 고주기 계측이 필요해"):
// RAM 고리 버퍼. 번호(seq)는 부팅 뒤 0부터 계속 늘어남 → 읽는 쪽이 since로 이어 읽고, 덮어써져 놓친 개수를 앎.
// 한 칸 8바이트 × kCap. 0.5초 점검(초당 2개) + 오류가 섞여도 90초 넘게 남음. GET /api/i2c_log
#pragma once

#include <stdint.h>

namespace sensors {

enum class I2cEv : uint8_t {
  Scan,     // 주기 점검: arg = 응답 비트 (1 = 0x44, 2 = 0x62, 4 = 0x6B), data = I2cScanFlag
  Err,      // 드라이버 통신 실패: arg = Id (kSen68·kScd41·kSht45), data = I2cErrKind
  Recover,  // 버스 복구(9펄스) 함: arg = 요청한 센서 비트 (1 = SHT45, 2 = SCD41, 4 = SEN68), data = 1이면 문제로 셈
  Co2,      // SCD41 새 값 수신 (측정 순간 대신): data = ppm
  Fan,      // SEN68 팬 세정: data = I2cFanEv
  Status,   // SEN68 상태 레지스터 바뀜: data = packStatus (비트 0~14 그대로, 15 = 비트 21 팬 속도 경고)
  Mode,     // 점검 간격 바뀜: arg = 빠른 이유 비트 (1 = 문제, 2 = SEN68 팬 세정 구간), data = 간격 ms (500·60000)
  Restart,  // 드라이버가 초기화부터 다시 (응답하던 센서): arg = Id, data = 1 SCD41 빠른 복구 (0.4.2) / 0 그 밖
  State,    // 센서 상태 바뀜: arg = Id (ZE07 포함), data = sensors::State (다시 정상이 된 시각 = Ok로 바뀐 줄)
  Line,     // 쉬는 버스에서 선 LOW 시작·풀림: arg = 0 SDA / 1 SCL, data = 1 LOW 시작 / 0 풀림
  Boot,     // 첫 항목: arg = 리셋 이유(esp_reset_reason 값), data = 부팅 횟수 하위 16비트
  Action,   // 센서 기능 (메뉴, sensor_actions.h): arg = sensors::Action, data = I2cActEv
  Remote,   // 원격 제어 임시 상태 (0.4.2, lib/remote): arg = remote::Hold, data = I2cRemoteEv (전압 표본과 맞추는 시각)
};
enum I2cRemoteEv : uint16_t {
  kRemoteEnd = 0,      // *_start 명령으로 끝
  kRemoteStart = 1,    // 시작 (같은 명령을 다시 보내 시간만 새로 하면 다시 1)
  kRemoteTimeout = 2,  // hold_s가 지나 저절로 끝
  kRemoteRelease = 3,  // release 또는 원격 제어 금지로 바꿔 끝
};

enum I2cScanFlag : uint16_t {
  kScanSdaHigh = 1,
  kScanSclHigh = 2,
  kScanLinesUnknown = 4,  // 선을 못 읽는 버스
  kScanSkipped = 8,       // 선이 LOW라 ping 안 함 (붙잡힌 버스를 더 건드리지 않음, 시간 상한)
  kScanFast = 16,         // 빠른 점검(0.5초) 중
  kScanSen68Busy = 32,    // SEN68 팬 세정 중이라 0x6B는 ping 안 함 (나머지 주소·선은 점검)
  kScanActionBusy = 64,   // 센서 기능(SEN68 재부팅·SCD41 자가 진단·공장 초기화·SHT45 가열) 중인 주소는 ping 안 함
};
// Recover data 비트
enum I2cRecoverFlag : uint16_t {
  kRecProblem = 1,      // 응답하던 센서가 요청 (문제로 셈)
  kRecReleased = 2,     // 복구 뒤 SDA HIGH (풀림)
  kRecSdaBefore = 4,    // 복구 전 SDA HIGH
  kRecSclBefore = 8,
  kRecSdaAfter = 16,    // 복구 뒤 SDA HIGH
  kRecSclAfter = 32,
  kRecLinesUnknown = 64,
  kRecBoot = 128,       // 부팅 때 한 번 하는 복구 (화면 횟수에 안 셈)
};
enum I2cErrKind : uint16_t { kErrNack = 0, kErrCrc = 1, kErrTimeout = 2 };
enum I2cFanEv : uint16_t { kFanStart = 0, kFanDone = 1, kFanFailed = 2 };
enum I2cActEv : uint16_t { kActStart = 0, kActDone = 1, kActFailed = 2 };

struct I2cEvent {
  uint32_t ms;
  I2cEv kind;
  uint8_t arg;
  uint16_t data;
};

// SEN68 상태 32비트 → 16비트 (정의된 비트: 4 팬 오류, 6 온습도, 7 가스, 9 CO2?, 10 HCHO, 11 PM, 21 팬 속도 경고.
// 12~20·22~31은 예약이라 버림)
inline uint16_t packSen68Status(uint32_t s) {
  return static_cast<uint16_t>((s & 0x7FFFu) | ((s & (1ul << 21)) ? 0x8000u : 0));
}
inline uint32_t unpackSen68Status(uint16_t d) {
  return (d & 0x7FFFu) | ((d & 0x8000u) ? (1ul << 21) : 0);
}

class I2cEventLog {
 public:
  static constexpr uint32_t kCap = 512;

  void clear() {
    end_ = 0;
  }
  void add(uint32_t ms, I2cEv kind, uint8_t arg, uint16_t data) {
    I2cEvent& e = ev_[end_ % kCap];
    e.ms = ms;
    e.kind = kind;
    e.arg = arg;
    e.data = data;
    ++end_;
  }
  // 다음에 쓸 번호 (= 지금까지 쓴 개수)
  uint32_t end() const { return end_; }
  // 남아 있는 가장 오래된 번호
  uint32_t first() const { return end_ > kCap ? end_ - kCap : 0; }
  // first() <= seq < end()일 때만
  const I2cEvent& at(uint32_t seq) const { return ev_[seq % kCap]; }

 private:
  I2cEvent ev_[kCap] = {};
  uint32_t end_ = 0;
};

}  // namespace sensors
