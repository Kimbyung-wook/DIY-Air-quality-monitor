#include "ze07.h"

namespace ze07 {

uint8_t checksum(const uint8_t* frame) {
  uint8_t sum = 0;
  for (size_t i = 1; i <= 7; ++i) sum = static_cast<uint8_t>(sum + frame[i]);
  return static_cast<uint8_t>(-sum);
}

bool decodeFrame(const uint8_t* frame, Reading* out) {
  if (frame[0] != kStartByte || frame[1] != kGasCO || frame[3] > kMaxDecimals) return false;
  if (checksum(frame) != frame[8]) return false;

  float scale = 1.0f;
  for (uint8_t i = 0; i < frame[3]; ++i) scale *= 10.0f;
  const uint16_t conc = static_cast<uint16_t>((frame[4] << 8) | frame[5]);
  const uint16_t full = static_cast<uint16_t>((frame[6] << 8) | frame[7]);
  if (out != nullptr) {
    out->ppm = conc / scale;
    out->full_scale_ppm = full / scale;
  }
  return true;
}

bool Parser::feed(uint8_t byte, Reading* out) {
  if (len_ == 0 && byte != kStartByte) return false;  // 시작 바이트를 기다리는 중
  buf_[len_++] = byte;
  if (len_ < kFrameLen) return false;

  Reading r;
  if (decodeFrame(buf_, &r)) {
    len_ = 0;
    ++frames_;
    if (out != nullptr) *out = r;
    return true;
  }
  ++errors_;
  resync();
  return false;
}

void Parser::reset() { len_ = 0; }

// 깨진 묶음에서 다음 0xFF부터 다시 시작한다. 데이터 안의 0xFF에서 잘못 시작하더라도
// 그 묶음이 다시 실패해 한 칸씩 밀리므로 결국 진짜 프레임 경계에 맞춰진다.
void Parser::resync() {
  size_t start = 1;
  while (start < len_ && buf_[start] != kStartByte) ++start;
  const size_t keep = len_ - start;
  for (size_t i = 0; i < keep; ++i) buf_[i] = buf_[start + i];
  len_ = keep;
}

}  // namespace ze07
