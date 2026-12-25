// PC 화면 그리기(env:render)용 빈 Stream (LovyanGFX Bus_Stream이 컴파일되는 데만 필요)
#pragma once
#include "Print.h"

class Stream : public Print {
 public:
  virtual int available() { return 0; }
  virtual int read() { return -1; }
  virtual void flush() {}
  size_t readBytes(uint8_t*, size_t) { return 0; }
};
