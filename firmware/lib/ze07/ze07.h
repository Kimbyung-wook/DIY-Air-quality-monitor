// Winsen ZE07-CO UART 파서 (매뉴얼 v1.7 2020-10-19, Table 3 9600 8N1, Table 4 주동 업로드 모드 기본, 1초마다 9바이트)
//
// 프레임: [0]=0xFF 시작, [1]=가스 종류 (0x04 = CO), [2]=단위, [3]=소수점 자릿수,
//         [4..5]=농도 High/Low, [6..7]=풀스케일 High/Low, [8]=체크섬
// 농도 = (High*256 + Low) / 10^소수점  → ZE07-CO는 소수점 1자리라 (High*256+Low)*0.1 ppm
// 체크섬 = 바이트 1~7 합의 2의 보수 (하위 8비트) — 매뉴얼 §3 FucCheckSum, 예시 프레임은 test_ze07
// 매뉴얼 예시: 단위 0x03(ppm), 소수점 0x01, 풀스케일 0x1388 = 5000 → 500.0ppm (측정 범위 0~500ppm, 분해능 0.1ppm)
// Q&A 모드(0x78 0x41)·질의(0x86)는 쓰지 않음 → ESP32 → ZE07 방향으로 보내는 것 없음
//
// 하드웨어 의존성이 없어서 native 환경에서 단위 테스트한다 (test/test_ze07).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ze07 {

constexpr size_t kFrameLen = 9;
constexpr uint8_t kStartByte = 0xFF;
constexpr uint8_t kGasCO = 0x04;
constexpr uint8_t kMaxDecimals = 3;

struct Reading {
  float ppm;             // CO 농도
  float full_scale_ppm;  // 프레임에 담긴 센서 측정 범위 (ZE07-CO는 500ppm)
};

// 바이트 1~7의 체크섬. frame은 kFrameLen 바이트 이상이어야 한다.
uint8_t checksum(const uint8_t* frame);

// 완성된 9바이트 프레임 하나를 해석한다. 시작 바이트·가스 종류·소수점·체크섬이
// 맞지 않으면 false를 돌려주고 out은 건드리지 않는다.
bool decodeFrame(const uint8_t* frame, Reading* out);

// UART에서 받은 바이트를 하나씩 넣는 스트리밍 파서.
// 앞쪽 잡음, 중간에서 끊긴 프레임, 데이터 안의 0xFF를 만나도 다음 프레임에서 다시 맞춘다.
class Parser {
 public:
  // 유효한 프레임이 완성된 바이트에서만 true를 돌려주고 out을 채운다 (out은 nullptr 가능).
  bool feed(uint8_t byte, Reading* out);
  void reset();

  uint32_t frameCount() const { return frames_; }  // 유효 프레임 수
  uint32_t errorCount() const { return errors_; }  // 버린 9바이트 묶음 수

 private:
  void resync();

  uint8_t buf_[kFrameLen] = {};
  size_t len_ = 0;
  uint32_t frames_ = 0;
  uint32_t errors_ = 0;
};

}  // namespace ze07
