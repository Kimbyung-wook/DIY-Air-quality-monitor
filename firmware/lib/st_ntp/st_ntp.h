// 직결 시각 받기 순서 (DEC-NET-17, 사용자 2026-12-28 "정 안되면 아예 틀린 시간을 삼성 서버에 던져서 얻어오는 것도 좋을 것 같은데."
// → "응 그 순서대로 만들어줘 / NTP 서버 요청이 그닥 맘에 들진 않지만.. 그렇게 일단 해보자."). 하드웨어 무관, native 시험 test/test_st_ntp
//   1. NTP: 직결을 쓰는 동안만. 직결 시작 직전 한 번 + 그 뒤 12시간마다 (시계 밀림을 배우는 동안은 1시간마다, 사용자 2026-12-29) (연결은 그대로, 시계만). 실패하면 간격을 늘려 다시
//      서버 time.kriss.re.kr → pool.ntp.org (src/app/st_ntp_ctl, 직결 빌드 AQ_ST_DIRECT에서만)
//   2. NTP가 안 되고 우리 시각이 확정이 아니면, 부팅마다 한 번만 일부러 오래된 시각을 SDK에 보여 줘 서버가 expired.jwt +
//      currentTime을 주게 함 (lib/st_port aq_st_port_set_fake_time). 우리 시계·화면은 안 바꿈
//   3. 둘 다 안 되면 저장된 추정 시각으로 접속 (화면은 추정)
//   우선순위: 허브 > NTP·서버 > 추정 (net::ClockKeeper)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace stntp {

constexpr int kPacketLen = 48;
constexpr uint16_t kPort = 123;
constexpr uint32_t kUnixFromNtp = 2208988800u;  // 1900-01-01 → 1970-01-01
constexpr uint32_t kFallbackFloor = 1700000000u;  // 빌드 날짜를 모를 때 아래 한계 (2023-11-15)
constexpr uint32_t kSpanS = 631152000u;           // 20년 (lib/st_port AQ_ST_SERVER_TIME_SPAN_S와 같음)
constexpr uint32_t kReplyTimeoutMs = 1500;        // 서버 하나 응답 기다림
constexpr uint32_t kPeriodMs = 12u * 60 * 60 * 1000;  // 성공 뒤 다음 요청 (48시간 구간에 표본 5개 → 밀림 학습의 최소 4개를 넘김)
constexpr uint32_t kLearnPeriodMs = 60u * 60 * 1000;  // 시계 밀림을 배우는 동안 (공용 서버라 허브처럼 60초마다 묻지 않음)
constexpr uint32_t kSampleMaxRttUs = 300000;          // 왕복이 이보다 길면 시계만 맞추고 밀림 학습에는 안 씀
constexpr double kSamplePrecisionS = 0.05;            // 밀림 학습 표본의 흔들림 (왕복의 절반까지 치우칠 수 있음)
constexpr uint32_t kRetryFirstMs = 5u * 60 * 1000;    // 실패 뒤 첫 재시도, 두 배씩
constexpr uint32_t kRetryMaxMs = 6u * 60 * 60 * 1000;
constexpr uint32_t kFakeBackS = 7u * 86400;           // 일부러 오래된 시각 = 아는 시각 − 7일
constexpr uint32_t kFakeMaxMs = 3u * 60 * 1000;       // 서버가 답하지 않으면 이만큼 뒤 거둠 (다음 시도는 아는 시각)

// 요청: LI 0, VN 4, Mode 3 (client), 보낸 시각 칸에 nonce (응답의 originate와 맞춰 봄)
void buildRequest(uint8_t out[kPacketLen], uint32_t nonce_hi, uint32_t nonce_lo);

enum class Check : uint8_t {
  Ok,
  Short,           // 48바이트 미만
  NotServer,       // 모드가 4 (server)가 아님
  BadVersion,      // VN 3·4가 아님
  Unsynced,        // LI 3 (시계 안 맞음)
  KissOfDeath,     // stratum 0 (거절·속도 제한)
  BadStratum,      // stratum 16 이상
  OriginMismatch,  // 우리가 보낸 nonce가 아님 (다른 응답·위조)
  OutOfRange,      // 빌드 날짜 앞·20년 넘음
};
const char* checkKey(Check c);
// 응답 검사. 맞으면 *unix_epoch = 서버가 보낸 시각 (transmit timestamp, 2036년 넘김 처리)
Check parse(const uint8_t* p, size_t n, uint32_t nonce_hi, uint32_t nonce_lo, uint32_t build_epoch,
            uint32_t* unix_epoch, double* frac_s = nullptr);  // frac_s = 초 아래 (0~1)
// 시계 밀림 학습 표본: 답을 받은 순간의 실제 시각 = 서버 보낸 시각 + 왕복/2. 왕복이 길면 false
bool driftRef(uint32_t unix_epoch, double frac_s, uint32_t rtt_us, double* ref_s);
bool epochInRange(uint64_t unix_epoch, uint32_t build_epoch);

// 언제 NTP를 보낼지. 직결을 쓰지 않으면(in_use false) 절대 due 아님
class Plan {
 public:
  // in_use = 직결을 쓰는 중 (시작 직전 포함). 처음이거나 예정 시각이 지났고 요청 중이 아니면 true
  bool due(uint32_t now_ms, bool in_use) const;
  void began() {
    busy_ = true;
    ++requests_;
  }
  // learning = 시계 밀림을 배우는 중 → 성공 뒤 1시간, 아니면 12시간
  void finished(uint32_t now_ms, bool ok, bool learning = false);
  bool busy() const { return busy_; }
  bool tried() const { return tried_; }
  bool lastOk() const { return last_ok_; }
  uint32_t requests() const { return requests_; }
  uint32_t nextInMs(uint32_t now_ms) const;  // 다음 요청까지 (처음 전 0)

 private:
  bool busy_ = false;
  bool tried_ = false;
  bool last_ok_ = false;
  uint32_t next_at_ms_ = 0;
  uint32_t gap_ms_ = 0;
  uint32_t requests_ = 0;
};

// 일부러 오래된 시각: 우리 시각이 확정이 아니고 이번 부팅에 아직 안 썼으면 한 번만
class Fake {
 public:
  // 직결 시작 때. 쓸 거면 true, *fake_epoch = 아는 시각(우리 시계가 빌드 날짜 이후면 그것, 아니면 빌드 날짜) − 7일
  bool take(bool time_confirmed, uint32_t our_epoch, uint32_t build_epoch, uint32_t now_ms, uint32_t* fake_epoch);
  // 아직 켜져 있는데 kFakeMaxMs 지남 → 거둘 때 (부르는 쪽이 aq_st_port_clear_fake_time)
  bool expired(bool still_active, uint32_t now_ms) const;
  bool used() const { return used_; }

 private:
  bool used_ = false;
  uint32_t at_ms_ = 0;
};

}  // namespace stntp
