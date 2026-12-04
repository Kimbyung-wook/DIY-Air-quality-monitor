// 여러 모듈이 같이 쓰는 작은 도구 (하드웨어 무관, native 테스트: test/test_util)
//   crc32: 설정 저장(lib/settings)·그래프 기록 파일(lib/history) 무결성 검사
//   epochValid: 허브가 준 시각이 쓸 만한지 (기록·API·net, REQ-SYS-04, DEC-NET-02)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace util {

// CRC-32 (IEEE 802.3, 반사 다항식 0xEDB88320, 초기값·최종 XOR 0xFFFFFFFF). "123456789" → 0xCBF43926
uint32_t crc32(const uint8_t* data, size_t len);

// 시각이 유효한지 (2024-01-01 00:00 UTC 이후). 허브가 시각을 아직 안 줬으면 0 → false
constexpr uint32_t kEpochMin = 1704067200u;
inline bool epochValid(uint32_t t) { return t >= kEpochMin; }

}  // namespace util
