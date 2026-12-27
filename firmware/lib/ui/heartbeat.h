// 값 갱신 신호: 센서에서 새 값을 읽는 데 성공한 순간에만 잠깐 초록 점, 값을 못 내면 붉은 X (사용자 2026-12-25, PM 전달).
// 타이머로 깜빡이지 않음: 마지막 읽기 시각(sensors::Raw::updated_ms)만 보고 판정. 하드웨어 무관, test_ui
#pragma once

#include <stdint.h>

#include "items.h"
#include "snapshot.h"

namespace ui {

// 사용자 2026-12-25: "못 띄우고 있는 값은 … 붉은 X", "예열중이면 … 테두리만 파란 원으로 깜빡이게",
// "오류 이면 붉은 느낌표 ! 으로 … 어떤 오류인지 확인할 수 있게" (PM 전달)
enum class Beat : uint8_t {
  Idle,       // 어두운 회색 점: 다음 값을 기다림 · 일부러 멈춤 (팬 청소·재부팅·가열 뒤 5분·SCD41 동작)
  Flash,      // 밝은 초록 점: 방금 새 값 (kBeatFlashMs 동안)
  Warm,       // 어두운 파랑 테두리 원: 예열 중·켠 직후 첫 값 전 ('준비 중')
  WarmFlash,  // 밝은 파랑 테두리 원: 예열 중 방금 새 값
  Missing,    // 붉은 X: 없음 (부팅 뒤 한 번도 응답 없음이 정해짐)
  Fault,      // 붉은 !: 오류 (통신 실패·SEN68 상태 비트·ZE07 끊김) 또는 값 멈춤 (주기 × 3, 최소 5초 넘게 새 값 없음)
};

constexpr uint32_t kBeatFlashMs = 300;
constexpr uint32_t kBeatStaleMinMs = 5000;
// 부팅 뒤 이 시간까지는 '없음'도 X로 안 봄 (드라이버가 첫 초기화를 시도하는 중). 센서 초기화는 2초 안팎
constexpr uint32_t kBeatSettleMs = 10000;

// 센서 정상 읽기 주기 (드라이버): SEN68 1초, SCD41 저전력 30초 (보통 측정 5초), SHT45 설정 간격 (측정 설정, 기본 2초), ZE07 1초 (능동 송신)
inline uint32_t beatPeriodMs(int sensor, bool scd41_low_power = true, uint32_t sht45_ms = 2000) {
  switch (sensor) {
    case kSen68: return 1000;
    case kScd41: return scd41_low_power ? 30000 : 5000;
    case kSht45: return sht45_ms;
    case kZe07: return 1000;
    default: return 1000;
  }
}

inline uint32_t beatStaleMs(uint32_t period_ms) {
  const uint32_t t = period_ms * 3;
  return t > kBeatStaleMinMs ? t : kBeatStaleMinMs;
}

// 판정 재료 (센서 하나)
struct BeatIn {
  uint32_t updated_ms = 0;                  // 마지막으로 새 값을 읽은 millis (0 = 아직 없음)
  SensorState state = SensorState::Missing; // 드라이버 상태
  bool settled = true;                      // 부팅 뒤 kBeatSettleMs 지남 (false면 '없음'은 첫 값 기다림)
  bool held = false;                        // 일부러 멈춘 중
  uint32_t held_end_ms = 0;                 // 마지막 멈춤이 끝난 millis (0 = 없음). 끝난 뒤부터 멈춤 기준을 다시 셈
};

inline bool beatStale(const BeatIn& in, uint32_t now_ms, uint32_t period_ms) {
  uint32_t ref = in.updated_ms;
  if (in.held_end_ms != 0 && static_cast<int32_t>(in.held_end_ms - in.updated_ms) > 0) ref = in.held_end_ms;
  return now_ms - ref > beatStaleMs(period_ms);
}

inline Beat beatJudge(const BeatIn& in, uint32_t now_ms, uint32_t period_ms) {
  const bool recent = in.updated_ms != 0 && now_ms - in.updated_ms < kBeatFlashMs;  // millis 넘침에도 맞음
  if (in.held) return recent ? Beat::Flash : Beat::Idle;  // 일부러 멈춤이 예열보다 먼저
  switch (in.state) {
    case SensorState::Missing: return in.settled ? Beat::Missing : Beat::Warm;
    case SensorState::Error: return Beat::Fault;
    case SensorState::Warmup:
      if (in.updated_ms == 0) return Beat::Warm;  // 첫 값 전 (SCD41 첫 30초 등)
      if (recent) return Beat::WarmFlash;
      return beatStale(in, now_ms, period_ms) ? Beat::Fault : Beat::Warm;  // 예열 중 읽기가 끊김
    default: break;
  }
  if (in.updated_ms == 0) return Beat::Warm;  // Ok인데 아직 값 없음 (곧 옴)
  if (recent) return Beat::Flash;
  return beatStale(in, now_ms, period_ms) ? Beat::Fault : Beat::Idle;
}

// SEN68 상태 레지스터 오류 비트 이름 (데이터시트 v1.0 Device Status, 짧게). 여럿이면 앞 순서가 먼저
inline const char* sen68StatusText(uint32_t s) {
  if (s & (1ul << 4)) return "팬 오류";
  if (s & (1ul << 11)) return "PM 오류";
  if (s & (1ul << 7)) return "가스 오류";
  if (s & (1ul << 10)) return "HCHO 오류";
  if (s & (1ul << 6)) return "온습도 오류";
  if (s & (1ul << 21)) return "팬 속도 이상";
  return "상태 오류";
}

// 오류 종류 고정 문구 (센서 값 화면 머리줄·I2C 스캔, 메인은 ! 만). 오류가 아니면 nullptr (정상이 되면 사라짐)
//   상태가 Error면 Error로 넘어가게 한 원인, Ok·예열인데 값이 멈췄으면 "값 멈춤"
inline const char* faultText(SensorState st, FaultKind k, uint32_t sen68_status, Beat b) {
  if (st == SensorState::Error) {
    switch (k) {
      case FaultKind::Nack: return "응답 없음";
      case FaultKind::Crc: return "CRC 오류";
      case FaultKind::Timeout: return "시간 초과";
      case FaultKind::Status: return sen68StatusText(sen68_status);
      case FaultKind::NoSignal: return "신호 없음";
      case FaultKind::BadData: return "수신 오류";
      default: return "오류";
    }
  }
  if (b == Beat::Fault) return "값 멈춤";
  return nullptr;
}

// 센서별 멈춤이 끝난 시각 기억 (main이 매번 held[]로 부름)
struct BeatHold {
  bool was[kSensorCount] = {};
  uint32_t end_ms[kSensorCount] = {};
  void update(const bool held[kSensorCount], uint32_t now_ms) {
    for (int i = 0; i < kSensorCount; ++i) {
      if (was[i] && !held[i]) end_ms[i] = now_ms ? now_ms : 1;
      was[i] = held[i];
    }
  }
};

// 부팅 뒤 kBeatSettleMs가 지났는지 (한 번 지나면 millis가 넘쳐도 그대로)
struct BeatSettle {
  bool done = false;
  bool update(uint32_t now_ms) {
    if (!done && now_ms >= kBeatSettleMs) done = true;
    return done;
  }
};

// 메인 칸의 값을 낸 센서 (-1 = 없음). 온습도는 지금 대표 온습도 출처를 따라감 (SHT45 → SEN68 → SCD41, REQ-SEN-03)
inline int itemSensor(int item, TempSource temp_source) {
  switch (item) {
    case kTemp:
    case kRh:
      switch (temp_source) {
        case TempSource::Sht45: return kSht45;
        case TempSource::Sen68: return kSen68;
        case TempSource::Scd41: return kScd41;
        default: return kSht45;  // 출처 없음: 본래 센서 (못 읽었으면 X)
      }
    case kCo2: return kScd41;
    case kCo: return kZe07;
    case kPm1:
    case kPm25:
    case kPm10:
    case kVoc:
    case kNox:
    case kHcho: return kSen68;
    default: return -1;
  }
}

}  // namespace ui
