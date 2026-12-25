// 값 갱신 신호 (점): 센서에서 새 값을 읽는 데 성공한 순간에만 잠깐 초록 (사용자 2026-12-25, PM 전달).
// 타이머로 깜빡이지 않음: 마지막 읽기 시각(sensors::Raw::updated_ms)만 보고 판정. 하드웨어 무관, test_ui
#pragma once

#include <stdint.h>

#include "items.h"
#include "snapshot.h"

namespace ui {

enum class Beat : uint8_t {
  Never,  // 한 번도 못 읽음 (연결 안 된 센서): 흐린 테두리, 고장으로 치지 않음
  Idle,   // 다음 값을 기다리는 중: 어두운 회색
  Flash,  // 방금 새 값 (kBeatFlashMs 동안): 밝은 초록
  Stale,  // 정상 주기의 3배(최소 kBeatStaleMinMs) 넘게 새 값 없음: 빨강 고정
};

constexpr uint32_t kBeatFlashMs = 300;
constexpr uint32_t kBeatStaleMinMs = 5000;

// 센서 정상 읽기 주기 (드라이버): SEN68 1초, SCD41 저전력 30초 (보통 측정 5초), SHT45 2초, ZE07 1초 (능동 송신)
inline uint32_t beatPeriodMs(int sensor, bool scd41_low_power = true) {
  switch (sensor) {
    case kSen68: return 1000;
    case kScd41: return scd41_low_power ? 30000 : 5000;
    case kSht45: return 2000;
    case kZe07: return 1000;
    default: return 1000;
  }
}

inline uint32_t beatStaleMs(uint32_t period_ms) {
  const uint32_t t = period_ms * 3;
  return t > kBeatStaleMinMs ? t : kBeatStaleMinMs;
}

// updated_ms = 마지막으로 새 값을 읽은 millis (0 = 아직 없음). 값이 같아도 새로 읽었으면 Flash
inline Beat beatState(uint32_t updated_ms, uint32_t now_ms, uint32_t period_ms) {
  if (updated_ms == 0) return Beat::Never;
  const uint32_t age = now_ms - updated_ms;  // millis 넘침에도 맞음
  if (age < kBeatFlashMs) return Beat::Flash;
  if (age > beatStaleMs(period_ms)) return Beat::Stale;
  return Beat::Idle;
}

// 측정을 일부러 멈춘 동안 (SEN68 자동 팬 세정 약 10초, DEC-SEN-07): 빨강 대신 회색 (PM 전달 2026-12-25).
// held_end_ms = 멈춤이 끝난 millis (0 = 없음). 끝난 뒤부터 멈춤 기준을 다시 셈 (마지막 읽기가 그보다 앞이면)
inline Beat beatState(uint32_t updated_ms, uint32_t now_ms, uint32_t period_ms, bool held, uint32_t held_end_ms) {
  if (updated_ms == 0) return Beat::Never;
  if (now_ms - updated_ms < kBeatFlashMs) return Beat::Flash;
  if (held) return Beat::Idle;
  uint32_t ref = updated_ms;
  if (held_end_ms != 0 && static_cast<int32_t>(held_end_ms - updated_ms) > 0) ref = held_end_ms;
  return now_ms - ref > beatStaleMs(period_ms) ? Beat::Stale : Beat::Idle;
}

// 메인 칸의 값을 낸 센서 (-1 = 없음). 온습도는 지금 대표 온습도 출처를 따라감 (SHT45 → SEN68 → SCD41, REQ-SEN-03)
inline int itemSensor(int item, TempSource temp_source) {
  switch (item) {
    case kTemp:
    case kRh:
      switch (temp_source) {
        case TempSource::Sht45: return kSht45;
        case TempSource::Sen68: return kSen68;
        case TempSource::Scd41: return kScd41;
        default: return kSht45;  // 출처 없음: 본래 센서 (못 읽었으면 Never·Stale로 보임)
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
