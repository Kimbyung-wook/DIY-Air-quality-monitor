// native 테스트용 가짜 I2C 버스·UART (보드 빌드에서는 포함하지 않음)
//
//   FakeI2c bus;
//   bus.device(0x62).respondWords(0x3682, {0x1234, 0x5678, 0x9ABC});  // 명령 → 응답 (CRC 자동)
//   bus.device(0x62).nack_writes = 1;   // 다음 쓰기 1번 NACK
//   bus.device(0x62).corrupt_reads = 1; // 다음 읽기 1번 CRC 깨뜨림
//   bus.device(0x62).commands();        // 받은 명령 코드 목록
#pragma once

#include <deque>
#include <map>
#include <vector>

#include "bus.h"
#include "i2c_check.h"

namespace sensors {

class FakeI2c : public I2cBus {
 public:
  struct Device {
    bool present = true;
    uint8_t cmd_len = 2;  // 명령 바이트 수 (SHT45 = 1)
    std::map<uint16_t, std::vector<uint8_t>> responses;
    std::vector<uint8_t> pending;  // 마지막 명령의 응답 (읽으면 비움)
    std::vector<std::vector<uint8_t>> writes;
    int nack_writes = 0, nack_reads = 0, corrupt_reads = 0;
    int pings = 0, reads = 0;

    void respondBytes(uint16_t cmd, const std::vector<uint8_t>& b) { responses[cmd] = b; }
    void respondWords(uint16_t cmd, const std::vector<uint16_t>& w) { responses[cmd] = pack(w); }
    void respondString(uint16_t cmd, const char* s, size_t words) {
      std::vector<uint8_t> c(words * 2, 0);
      for (size_t i = 0; i < c.size() && s[i]; ++i) c[i] = static_cast<uint8_t>(s[i]);
      std::vector<uint16_t> w(words, 0);
      for (size_t i = 0; i < words; ++i) w[i] = static_cast<uint16_t>((c[2 * i] << 8) | c[2 * i + 1]);
      respondWords(cmd, w);
    }
    // 받은 명령 코드 (cmd_len 바이트)
    std::vector<uint16_t> commands() const {
      std::vector<uint16_t> c;
      for (size_t i = 0; i < writes.size(); ++i) c.push_back(code(writes[i]));
      return c;
    }
    int countCommand(uint16_t cmd) const {
      int n = 0;
      for (size_t i = 0; i < writes.size(); ++i) n += code(writes[i]) == cmd;
      return n;
    }
    // 그 명령의 마지막 인자 워드 (없으면 -1)
    long lastArg(uint16_t cmd, size_t idx = 0) const {
      for (size_t i = writes.size(); i-- > 0;) {
        if (code(writes[i]) != cmd) continue;
        const size_t p = cmd_len + idx * 3;
        if (writes[i].size() < p + 2) return -1;
        return (writes[i][p] << 8) | writes[i][p + 1];
      }
      return -1;
    }
    uint16_t code(const std::vector<uint8_t>& w) const {
      if (w.empty()) return 0;
      return cmd_len == 1 ? w[0] : static_cast<uint16_t>((w[0] << 8) | (w.size() > 1 ? w[1] : 0));
    }
  };

  static std::vector<uint8_t> pack(const std::vector<uint16_t>& w) {
    std::vector<uint8_t> b;
    for (size_t i = 0; i < w.size(); ++i) {
      uint8_t p[2] = {static_cast<uint8_t>(w[i] >> 8), static_cast<uint8_t>(w[i] & 0xFF)};
      b.push_back(p[0]);
      b.push_back(p[1]);
      b.push_back(i2c_check::sensirionCrc8(p, 2));
    }
    return b;
  }

  Device& device(uint8_t addr) { return devs_[addr]; }
  bool has(uint8_t addr) const { return devs_.count(addr) != 0; }

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    auto it = devs_.find(addr);
    if (it == devs_.end() || !it->second.present) return false;
    Device& d = it->second;
    if (d.nack_writes > 0) {
      --d.nack_writes;
      return false;
    }
    if (len == 0) {
      ++d.pings;
      return true;
    }
    std::vector<uint8_t> w(data, data + len);
    d.writes.push_back(w);
    auto r = d.responses.find(d.code(w));
    d.pending = r == d.responses.end() ? std::vector<uint8_t>() : r->second;
    return true;
  }

  bool read(uint8_t addr, uint8_t* data, size_t len) override {
    auto it = devs_.find(addr);
    if (it == devs_.end() || !it->second.present) return false;
    Device& d = it->second;
    ++d.reads;
    if (d.nack_reads > 0) {
      --d.nack_reads;
      return false;
    }
    if (d.pending.size() < len) return false;  // 응답할 것 없음 = NACK
    for (size_t i = 0; i < len; ++i) data[i] = d.pending[i];
    d.pending.clear();
    if (d.corrupt_reads > 0) {
      --d.corrupt_reads;
      data[len - 1] ^= 0x5A;  // 마지막 CRC 바이트
    }
    return true;
  }

  bool recover() override {
    ++recover_count;
    return true;
  }

  int recover_count = 0;

 private:
  std::map<uint8_t, Device> devs_;
};

class FakeStream : public ByteStream {
 public:
  void push(const std::vector<uint8_t>& b) { q_.insert(q_.end(), b.begin(), b.end()); }
  int read() override {
    if (q_.empty()) return -1;
    const int c = q_.front();
    q_.pop_front();
    return c;
  }

 private:
  std::deque<uint8_t> q_;
};

}  // namespace sensors
