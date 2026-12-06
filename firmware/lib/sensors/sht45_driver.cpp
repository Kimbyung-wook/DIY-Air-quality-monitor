#include "sht45_driver.h"

#include <math.h>

#include "i2c_check.h"

namespace sensors {

namespace {
const uint8_t kCmdReset = 0x94;
const uint8_t kCmdSerial = 0x89;
const uint8_t kCmdMeasureHigh = 0xFD;
const uint32_t kResetMs = 2;
const uint32_t kSerialMs = 2;
const uint32_t kMeasureMs = 15;  // 고정밀 측정 데이터시트 최대 8.3ms (v7.3) + 호환 부품 여유: 0.2.0 실물에서 10ms면 첫 읽기 NACK 1회 (Wire 263)

Xfer read2(I2cBus& bus, uint16_t* w) {
  uint8_t b[6];
  if (!bus.read(Sht45Driver::kAddr, b, 6)) return Xfer::Nack;
  return i2c_check::sensirionWords(b, 2, w) ? Xfer::Ok : Xfer::Crc;
}
}  // namespace

float Sht45Driver::rhPct(uint16_t raw) {
  const float rh = -6.0f + 125.0f * static_cast<float>(raw) / 65535.0f;
  return rh < 0.0f ? 0.0f : (rh > 100.0f ? 100.0f : rh);
}

void Sht45Driver::begin(uint32_t now) {
  restart();
  waitMs(now, 2);  // power-up tPU 최대 1ms (v7.3 Table 5)
}

bool Sht45Driver::sendByte(uint8_t cmd) { return bus_.write(kAddr, &cmd, 1); }

void Sht45Driver::clearValues() { out_.temp_c = out_.rh = NAN; }

void Sht45Driver::measureFail(uint32_t now, Xfer x) {
  count(x);
  if (failRun(now)) step_ = kIdle;
}

void Sht45Driver::poll(uint32_t now) {
  if (!due(now)) return;
  switch (step_) {
    case kReset:
      if (!sendByte(kCmdReset)) return count(Xfer::Nack), failInit(now);
      step_ = kSerial;
      return waitMs(now, kResetMs);
    case kSerial:
      if (!sendByte(kCmdSerial)) return count(Xfer::Nack), failInit(now);
      step_ = kSerialRead;
      return waitMs(now, kSerialMs);
    case kSerialRead: {
      uint16_t w[2];
      const Xfer x = read2(bus_, w);
      if (x != Xfer::Ok) return count(x), failInit(now);
      out_.sht45_serial = (static_cast<uint64_t>(w[0]) << 16) | w[1];
      ever_ok_ = true;
      enter(State::Warmup);  // 첫 측정 전까지 (2초 이내)
      step_ = kIdle;
      return;
    }
    case kIdle:
      if (!sendByte(kCmdMeasureHigh)) return measureFail(now, Xfer::Nack);
      step_ = kMeasureRead;
      return waitMs(now, kMeasureMs);
    case kMeasureRead: {
      uint16_t w[2];
      const Xfer x = read2(bus_, w);
      if (x != Xfer::Ok) return measureFail(now, x);
      out_.temp_c = tempC(w[0]);
      out_.rh = rhPct(w[1]);
      out_.raw.sht45[0] = w[0];
      out_.raw.sht45[1] = w[1];
      out_.raw.updated_ms[kSht45] = now ? now : 1;
      noteOk();
      enter(State::Ok);
      step_ = kIdle;
      return waitMs(now, kPollMs);
    }
  }
}

}  // namespace sensors
