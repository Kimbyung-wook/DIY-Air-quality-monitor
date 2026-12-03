#include "sensirion_i2c.h"

#include "i2c_check.h"

namespace sensors {

bool sendCommand(I2cBus& bus, uint8_t addr, uint16_t cmd, const uint16_t* args, size_t nargs) {
  uint8_t buf[2 + 3 * 5];
  if (nargs > 5) return false;
  buf[0] = static_cast<uint8_t>(cmd >> 8);
  buf[1] = static_cast<uint8_t>(cmd & 0xFF);
  size_t n = 2;
  for (size_t i = 0; i < nargs; ++i) {
    buf[n] = static_cast<uint8_t>(args[i] >> 8);
    buf[n + 1] = static_cast<uint8_t>(args[i] & 0xFF);
    buf[n + 2] = i2c_check::sensirionCrc8(&buf[n], 2);
    n += 3;
  }
  return bus.write(addr, buf, n);
}

Xfer readWords(I2cBus& bus, uint8_t addr, uint16_t* words, size_t n, uint8_t* raw) {
  uint8_t buf[kMaxWords * 3];
  if (n == 0 || n > kMaxWords) return Xfer::Nack;
  if (!bus.read(addr, buf, n * 3)) return Xfer::Nack;
  if (raw)
    for (size_t i = 0; i < n * 3; ++i) raw[i] = buf[i];
  return i2c_check::sensirionWords(buf, n, words) ? Xfer::Ok : Xfer::Crc;
}

Xfer readString(I2cBus& bus, uint8_t addr, size_t words, char* out, size_t out_len) {
  uint8_t buf[kMaxWords * 3];
  if (words == 0 || words > kMaxWords) return Xfer::Nack;
  if (!bus.read(addr, buf, words * 3)) return Xfer::Nack;
  return i2c_check::sensirionString(buf, words, out, out_len) ? Xfer::Ok : Xfer::Crc;
}

}  // namespace sensors
