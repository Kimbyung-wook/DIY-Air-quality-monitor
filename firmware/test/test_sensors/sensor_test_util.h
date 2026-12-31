// test_sensors 공용: 가짜 센서 응답·시간 진행·상태 변화 기록 (시험은 주제별 test_*.cpp, 실행 목록은 test_main.cpp)
#pragma once

#include <math.h>
#include <string.h>
#include <unity.h>

#include <vector>

#include "fake_bus.h"
#include "heartbeat.h"
#include "sensor_hub.h"
#include "ze07.h"

using namespace sensors;

// ---- 가짜 센서 응답 -----------------------------------------------------------

inline void fakeSen68(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Sen68Driver::kAddr);
  d.respondString(0xD014, "SEN68", 16);
  d.respondString(0xD033, "0123456789ABCDEF", 16);
  d.respondWords(0x0202, {0x0001});
  // PM 3.2 / 5.1 / 6.0 / 6.8, RH 42.30, T 23.41, VOC 102, NOx 1, HCHO 12.5
  d.respondWords(0x0467, {32, 51, 60, 68, 4230, 4682, 1020, 10, 125});
  d.respondWords(0xD210, {0, 0});
  d.respondWords(0x0455, {4230, 4682, 30123, 16456});  // 원시값: RH, T, Raw VOC, Raw NOx
  d.respondWords(0x6181, {0x0102, 0x0304, 0x0506, 0x0708});  // VOC 알고리즘 상태 8바이트
}

inline void fakeScd41(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Scd41Driver::kAddr);
  d.respondWords(0x3682, {0xF896, 0x9F07, 0x3BB7});
  d.respondWords(0x202F, {0x1440});              // SCD41
  d.respondWords(0xE4B8, {0x8006});              // 준비됨
  d.respondWords(0xEC05, {500, 0x6667, 0x5EB9});  // 데이터시트 예: 500ppm, 25°C, 37%
  d.respondWords(0x362F, {0x7FCE});              // FRC 보정량 −50ppm
}

inline void fakeSht45(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Sht45Driver::kAddr);
  d.cmd_len = 1;
  d.respondWords(0x89, {0x1234, 0x5678});
  d.respondWords(0xFD, {0x6666, 0x8000});  // 25.0°C, 56.5%
}

inline std::vector<uint8_t> ze07Frame(uint16_t tenth_ppm) {
  std::vector<uint8_t> f = {0xFF, 0x04, 0x03, 0x01, static_cast<uint8_t>(tenth_ppm >> 8),
                            static_cast<uint8_t>(tenth_ppm & 0xFF), 0x13, 0x88, 0};
  f[8] = ze07::checksum(f.data());
  return f;
}

// t를 to까지 10ms씩 진행하며 poll
template <class D>
void run(D& drv, uint32_t& t, uint32_t to) {
  for (; t < to; t += 10) drv.poll(t);
}

struct Change {
  Id id;
  State from, to;
};
extern std::vector<Change> g_changes;  // test_main.cpp
inline void onChange(Id id, State from, State to, void*) { g_changes.push_back(Change{id, from, to}); }

// 명령 목록에서 첫 cmd 이후 순서
inline std::vector<uint16_t> after(const std::vector<uint16_t>& c, uint16_t first) {
  for (size_t i = 0; i < c.size(); ++i)
    if (c[i] == first) return std::vector<uint16_t>(c.begin() + i, c.end());
  return std::vector<uint16_t>();
}

// 주기 I2C 점검 (사용자 2026-12-25): 60초마다 주소만 ping, 드라이버 명령–응답 사이에 끼어들지 않음,
// 실패가 센서 상태·통계·버스 복구에 영향 없음, 누적
struct PatrolBus : FakeI2c {
  int pings = 0, interleaved = 0;
  int nack_ping_addr = -1;  // 이 주소는 ping만 NACK (드라이버 명령은 정상)
  bool sda = true, scl = true;
  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    if (len == 0) {
      ++pings;
      // 응답을 아직 안 읽은 명령이 있으면 끼어든 것 (SHT45 측정 중 포함)
      for (uint8_t a : {Sht45Driver::kAddr, Scd41Driver::kAddr, Sen68Driver::kAddr})
        if (has(a) && !device(a).pending.empty()) ++interleaved;
      if (addr == nack_ping_addr) return false;
    }
    return FakeI2c::write(addr, data, len);
  }
  bool readLines(bool* s, bool* c) override {
    *s = sda;
    *c = scl;
    return true;
  }
};
