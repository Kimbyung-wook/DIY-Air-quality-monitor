// 센서 명령 순서·시각 고정 시험 (리팩토링 3단계 R3): 가짜 버스가 받은 I2C 거래를 시각과 함께 줄로 남겨
// golden/<이름>.txt와 한 글자씩 비교한다. 드라이버·SensorHub를 고친 뒤 이 시험이 그대로 통과해야 함.
//   - 기록: 쓰기(주소·바이트·ACK), 읽기(길이·결과), 주소만 보내기(ping), 버스 복구, 센서 상태·Error 원인 변화,
//     I2C 사건 기록(hub.i2cLog), 센서 기능·FRC 결과 변화, 주요 값(CO2·PM2.5·온습도·예열 끝 시각) 변화
//   - 기준 다시 만들기 (동작을 일부러 바꿨을 때만): AQ_TRACE_WRITE=1 pio test -e native -f test_sensor_trace
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unity.h>

#include <functional>
#include <string>
#include <vector>

#include "fake_bus.h"
#include "sensor_hub.h"

using namespace sensors;

namespace {

// 가짜 버스를 감싸 거래를 기록 (선 수준은 시나리오가 정함)
class TraceBus : public I2cBus {
 public:
  explicit TraceBus(FakeI2c& f) : f_(f) {}
  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    const bool ok = f_.write(addr, data, len);
    char b[96];
    int n = snprintf(b, sizeof b, "%u %s %02X", static_cast<unsigned>(now), len ? "W" : "P", addr);
    for (size_t i = 0; i < len && n < 80; ++i) n += snprintf(b + n, sizeof b - n, " %02X", data[i]);
    snprintf(b + n, sizeof b - n, " %s\n", ok ? "ack" : "nack");
    out += b;
    return ok;
  }
  bool read(uint8_t addr, uint8_t* data, size_t len) override {
    const bool ok = f_.read(addr, data, len);
    char b[64];
    snprintf(b, sizeof b, "%u R %02X %u %s\n", static_cast<unsigned>(now), addr, static_cast<unsigned>(len),
             ok ? "ok" : "nack");
    out += b;
    return ok;
  }
  bool recover() override {
    char b[32];
    snprintf(b, sizeof b, "%u recover\n", static_cast<unsigned>(now));
    out += b;
    return f_.recover();
  }
  bool readLines(bool* sda, bool* scl) override {
    if (!lines) return false;
    *sda = sda_high;
    *scl = scl_high;
    return true;
  }
  void note(const char* s) {
    out += std::to_string(now) + " # " + s + "\n";
  }

  uint32_t now = 0;
  std::string out;
  bool lines = true, sda_high = true, scl_high = true;

 private:
  FakeI2c& f_;
};

void fakeSen68(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Sen68Driver::kAddr);
  d.respondString(0xD014, "SEN68", 16);
  d.respondString(0xD033, "0123456789ABCDEF", 16);
  d.respondWords(0x0202, {0x0001});
  d.respondWords(0x0467, {32, 51, 60, 68, 4230, 4682, 1020, 10, 125});
  d.respondWords(0xD210, {0, 0});
  d.respondWords(0x0455, {4230, 4682, 30123, 16456});
  d.respondWords(0x6181, {0x0102, 0x0304, 0x0506, 0x0708});
}

void fakeScd41(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Scd41Driver::kAddr);
  d.respondWords(0x3682, {0xF896, 0x9F07, 0x3BB7});
  d.respondWords(0x202F, {0x1440});
  d.respondWords(0xE4B8, {0x8006});
  d.respondWords(0xEC05, {500, 0x6667, 0x5EB9});
  d.respondWords(0x362F, {0x7FCE});
  d.respondWords(0x3639, {0x0000});
}

void fakeSht45(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Sht45Driver::kAddr);
  d.cmd_len = 1;
  d.respondWords(0x89, {0x1234, 0x5678});
  d.respondWords(0xFD, {0x6666, 0x8000});
  d.respondWords(0x39, {0x7000, 0x7000});
}

// 시나리오 한 개: 시각 t에 할 일
struct Step {
  uint32_t t;
  std::function<void()> fn;
};

std::string fmtF(float v) {
  if (isnan(v)) return "nan";
  char b[24];
  snprintf(b, sizeof b, "%.2f", static_cast<double>(v));
  return b;
}

// 매 poll 뒤 바뀐 것만 기록
class Watcher {
 public:
  Watcher(TraceBus& b, SensorHub& h) : b_(b), h_(h) {}
  void check() {
    const Readings& r = h_.readings();
    char s[200];
    for (int i = 0; i < kCount; ++i) {
      const int st = static_cast<int>(r.state[i]), f = static_cast<int>(r.fault[i]);
      if (st != state_[i] || f != fault_[i]) {
        state_[i] = st;
        fault_[i] = f;
        snprintf(s, sizeof s, "state %d=%d fault %d", i, st, f);
        b_.note(s);
      }
    }
    const I2cEventLog& lg = h_.i2cLog();
    for (; seen_ < lg.end(); ++seen_) {
      const I2cEvent& e = lg.at(seen_);
      snprintf(s, sizeof s, "ev %u kind %d arg %u data %u", static_cast<unsigned>(e.ms), static_cast<int>(e.kind),
               e.arg, e.data);
      b_.note(s);
    }
    const ActionStatus& a = h_.actionStatus();
    const FrcResult& frc = h_.frcResult();
    snprintf(s, sizeof s, "action %d %d %u %u %u frc %d %u %d", static_cast<int>(a.action), static_cast<int>(a.state),
             static_cast<unsigned>(a.started_ms), static_cast<unsigned>(a.finished_ms), a.detail,
             static_cast<int>(frc.status), frc.target_ppm, frc.correction_ppm);
    if (act_ != s) {
      act_ = s;
      b_.note(s);
    }
    std::string v = "vals co2 " + fmtF(r.co2_ppm) + " pm25 " + fmtF(r.pm25) + " voc " + fmtF(r.voc_index) +
                    " t " + fmtF(r.temp_c) + " rh " + fmtF(r.rh) + " t68 " + fmtF(r.sen68_temp_c) + " t41 " +
                    fmtF(r.scd41_temp_c) + (r.sht45_held ? " held" : "");
    char w[256];
    snprintf(w, sizeof w, " warm %u %u %u %u %u %u learn %u %u st %u var %s sn41 %08x%08x sn45 %08x", r.warm_until_ms[0],
             r.warm_until_ms[1], r.warm_until_ms[2], r.warm_until_ms[3], r.warm_until_ms[4], r.warm_until_ms[5],
             r.learn_until_ms[kWarmVoc], r.learn_until_ms[kWarmNox], r.sen68_status, r.scd41_variant,
             static_cast<unsigned>(r.scd41_serial >> 32), static_cast<unsigned>(r.scd41_serial & 0xFFFFFFFFu),
             static_cast<unsigned>(r.sht45_serial));
    v += w;
    if (v != vals_) {
      vals_ = v;
      b_.note(v.c_str());
    }
  }

 private:
  TraceBus& b_;
  SensorHub& h_;
  int state_[kCount] = {-1, -1, -1, -1};
  int fault_[kCount] = {-1, -1, -1, -1};
  uint32_t seen_ = 0;
  std::string act_, vals_;
};

std::string goldenPath(const char* name) {
  std::string f = __FILE__;
  const size_t p = f.find_last_of("/\\");
  std::string dir = p == std::string::npos ? std::string(".") : f.substr(0, p);
  return dir + "/golden/" + name + ".txt";
}

bool readFile(const std::string& path, std::string* out) {
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return false;
  char buf[4096];
  size_t n;
  out->clear();
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) out->append(buf, n);
  fclose(f);
  return true;
}

void compareGolden(const char* name, const std::string& got) {
  const std::string path = goldenPath(name);
  const char* w = getenv("AQ_TRACE_WRITE");
  if (w && w[0] == '1') {
    FILE* f = fopen(path.c_str(), "wb");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, path.c_str());
    fwrite(got.data(), 1, got.size(), f);
    fclose(f);
    return;
  }
  std::string want;
  TEST_ASSERT_TRUE_MESSAGE(readFile(path, &want), ("기준 파일 없음: " + path).c_str());
  if (want == got) return;
  // 처음 다른 줄을 알려 줌
  size_t line = 1, i = 0;
  for (; i < want.size() && i < got.size() && want[i] == got[i]; ++i)
    if (want[i] == '\n') ++line;
  const size_t ws = want.rfind('\n', i == 0 ? 0 : i - 1), gs = got.rfind('\n', i == 0 ? 0 : i - 1);
  const size_t wb = ws == std::string::npos ? 0 : ws + 1, gb = gs == std::string::npos ? 0 : gs + 1;
  std::string msg = std::string(name) + " line " + std::to_string(line) + "\n want: " +
                    want.substr(wb, want.find('\n', wb) - wb) + "\n got:  " + got.substr(gb, got.find('\n', gb) - gb);
  const std::string dump = path + ".got";
  FILE* f = fopen(dump.c_str(), "wb");
  if (f) {
    fwrite(got.data(), 1, got.size(), f);
    fclose(f);
  }
  TEST_FAIL_MESSAGE(msg.c_str());
}

// 시나리오 실행: 10ms마다 poll, 할 일은 그 시각의 poll 전에
struct Rig {
  FakeI2c fake;
  TraceBus bus{fake};
  FakeStream ze07;
  HubConfig cfg;
  SensorHub* hub = nullptr;

  void run(uint32_t end_ms, std::vector<Step> steps) {
    SensorHub h(bus, &ze07, cfg);
    hub = &h;
    Watcher w(bus, h);
    bus.now = 0;
    h.begin(0);
    w.check();
    size_t k = 0;
    for (uint32_t t = 10; t <= end_ms; t += 10) {
      bus.now = t;
      while (k < steps.size() && steps[k].t <= t) {
        steps[k].fn();
        ++k;
      }
      h.poll(t);
      w.check();
    }
    hub = nullptr;
  }
  void note(const char* s) { bus.note(s); }
};

}  // namespace

void setUp() {}
void tearDown() {}

// 부팅 → 평소 측정 (세 센서 모두 응답, SCD41 30초 저전력). SEN68 VOC 상태 60초 주기·SCD41 예열 두 값까지
void test_trace_boot_normal() {
  Rig g;
  fakeSen68(g.fake);
  fakeScd41(g.fake);
  fakeSht45(g.fake);
  g.cfg.altitude_m = 120;
  g.cfg.sen68_temp_offset_c = -1.5f;
  // SEN68은 처음에 측정 중이 아님 (data ready 0) → 새로 켠 센서 예열
  g.fake.device(Sen68Driver::kAddr).respondWords(0x0202, {0x0000});
  g.run(130000, {
      {1700, [&] { g.note("sen68 ready"); g.fake.device(Sen68Driver::kAddr).respondWords(0x0202, {0x0001}); }},
  });
  compareGolden("boot_normal", g.bus.out);
}

// 부팅 때 센서 없음 → 나중에 나타남 (Missing 재시도·부팅 직후 복구 요청 횟수 제한)
void test_trace_missing_then_present() {
  Rig g;
  fakeSen68(g.fake);
  fakeScd41(g.fake);
  fakeSht45(g.fake);
  g.fake.device(Sen68Driver::kAddr).present = false;
  g.fake.device(Scd41Driver::kAddr).present = false;
  g.fake.device(Sht45Driver::kAddr).present = false;
  g.cfg.scd41_low_power = false;
  g.run(60000, {
      {23000, [&] { g.note("sht45 present"); g.fake.device(Sht45Driver::kAddr).present = true; }},
      {31000, [&] { g.note("sen68 present"); g.fake.device(Sen68Driver::kAddr).present = true; }},
      {38000, [&] { g.note("scd41 present"); g.fake.device(Scd41Driver::kAddr).present = true; }},
  });
  compareGolden("missing_then_present", g.bus.out);
}

// NACK·CRC 오류: 한두 번은 재시도, 연속 3번은 Error → 버스 복구 → 초기화부터. 장치가 잠깐 사라졌다 돌아옴.
// SCD41 5초 모드, 문제 때 빠른 점검(0.5초)
void test_trace_errors_restart() {
  Rig g;
  fakeSen68(g.fake);
  fakeScd41(g.fake);
  fakeSht45(g.fake);
  g.cfg.scd41_low_power = false;
  g.cfg.i2c_patrol_ms = 10000;
  FakeI2c::Device& sen = g.fake.device(Sen68Driver::kAddr);
  FakeI2c::Device& scd = g.fake.device(Scd41Driver::kAddr);
  FakeI2c::Device& sht = g.fake.device(Sht45Driver::kAddr);
  g.run(150000, {
      {20000, [&] { g.note("sen68 nack 1"); sen.nack_writes = 1; }},
      {25000, [&] { g.note("sen68 crc 2"); sen.corrupt_reads = 2; }},
      {30000, [&] { g.note("scd41 crc 1"); scd.corrupt_reads = 1; }},
      {35000, [&] { g.note("sht45 nack read 2"); sht.nack_reads = 2; }},
      {40000, [&] { g.note("sen68 gone"); sen.present = false; }},
      {48000, [&] { g.note("sen68 back"); sen.present = true; }},
      {60000, [&] { g.note("scd41 gone"); scd.present = false; }},
      {75000, [&] { g.note("scd41 back"); scd.present = true; }},
      {80000, [&] { g.note("sht45 gone"); sht.present = false; }},
      {86000, [&] { g.note("sht45 back"); sht.present = true; }},
      {90000, [&] { g.note("sda low"); g.bus.sda_high = false; }},
      {92000, [&] { g.note("sda high"); g.bus.sda_high = true; }},
      {100000, [&] { g.note("sen68 status error"); sen.respondWords(0xD210, {0, 1u << 4}); }},
      {115000, [&] { g.note("sen68 status ok"); sen.respondWords(0xD210, {0, 0}); }},
      {120000, [&] { g.note("sen68 nack 3"); sen.nack_reads = 3; }},
      {130000, [&] { g.note("scd41 variant nack + nack 3"); scd.nack_writes = 3; }},
  });
  compareGolden("errors_restart", g.bus.out);
}

// SCD41 빠른 복구: 준비 안 됨이 이어짐 → 기한에 한 번 빠른 재시작 → 그래도 없음 → Error + 버스 복구. 그 뒤 회복.
// 빠른 복구 끈 경우와 data timeout(2주기 + 10초)도
void test_trace_scd41_quick_recover() {
  Rig g;
  fakeSen68(g.fake);
  fakeScd41(g.fake);
  fakeSht45(g.fake);
  FakeI2c::Device& scd = g.fake.device(Scd41Driver::kAddr);
  g.run(600000, {
      {100000, [&] { g.note("scd41 not ready"); scd.respondWords(0xE4B8, {0x8000}); }},
      {250000, [&] { g.note("scd41 ready"); scd.respondWords(0xE4B8, {0x8006}); }},
      {300000, [&] { g.note("quick off"); g.hub->setScd41Recover(false); }},
      {310000, [&] { g.note("scd41 not ready"); scd.respondWords(0xE4B8, {0x8000}); }},
      {450000, [&] { g.note("scd41 ready, quick on"); scd.respondWords(0xE4B8, {0x8006}); g.hub->setScd41Recover(true); }},
      {500000, [&] { g.note("sht45 heat (hold quick)"); g.hub->startAction(Action::Sht45Heat, 500000); }},
      {500010, [&] { scd.respondWords(0xE4B8, {0x8000}); }},
      {560000, [&] { scd.respondWords(0xE4B8, {0x8006}); }},
  });
  compareGolden("scd41_quick_recover", g.bus.out);
}

// 특수 동작: 팬 청소·SEN68 재부팅·SHT45 가열·SCD41 자가 진단·공장 초기화·FRC
void test_trace_actions() {
  Rig g;
  fakeSen68(g.fake);
  fakeScd41(g.fake);
  fakeSht45(g.fake);
  g.cfg.scd41_low_power = false;
  FakeI2c::Device& scd = g.fake.device(Scd41Driver::kAddr);
  auto act = [&](Action a, uint32_t t) {
    char s[48];
    snprintf(s, sizeof s, "start action %d -> %d", static_cast<int>(a), g.hub->startAction(a, t) ? 1 : 0);
    g.note(s);
  };
  auto frc = [&](uint16_t ppm, uint32_t t) {
    char s[48];
    snprintf(s, sizeof s, "frc %u -> %d", ppm, static_cast<int>(g.hub->forceRecalibration(ppm, t)));
    g.note(s);
  };
  g.run(540000, {
      {15000, [&] { act(Action::Sen68FanClean, 15000); }},
      {16000, [&] { act(Action::Sen68Reset, 16000); }},  // 바쁨 → 거절
      {40000, [&] { act(Action::Sen68Reset, 40000); }},
      {60000, [&] { act(Action::Sht45Heat, 60000); }},
      {65000, [&] { act(Action::Sht45Heat, 65000); }},  // 간격 안 됨
      {80000, [&] { act(Action::Scd41SelfTest, 80000); }},
      {100000, [&] { act(Action::Scd41FactoryReset, 100000); }},
      {120000, [&] { g.note("self test fail value"); scd.respondWords(0x3639, {0x0004}); act(Action::Scd41SelfTest, 120000); }},
      {140000, [&] { g.note("scd41 nack during self test"); scd.nack_writes = 1; act(Action::Scd41SelfTest, 140000); }},
      {200000, [&] { frc(420, 200000); }},
      {201000, [&] { frc(350, 201000); }},
      {310000, [&] { g.note("sen68 fan clean nack"); g.fake.device(Sen68Driver::kAddr).nack_writes = 0; act(Action::Sen68FanClean, 310000); }},
      {311500, [&] { g.fake.device(Sen68Driver::kAddr).nack_writes = 3; }},
      {330000, [&] { frc(420, 330000); }},
      {331000, [&] { frc(420, 331000); }},  // 진행 중 → Busy
      {520000, [&] { g.note("frc fail value"); scd.respondWords(0x362F, {0xFFFF}); frc(420, 520000); }},
  });
  compareGolden("actions", g.bus.out);
}

// 설정 바꿈: 고도·ASC·SCD41 간격·SEN68 온도 오프셋·SHT45 간격·점검 간격. 원격 제어 멈춤·다시 시작, 자동 팬 세정
void test_trace_settings_pause_autoclean() {
  Rig g;
  fakeSen68(g.fake);
  fakeScd41(g.fake);
  fakeSht45(g.fake);
  g.cfg.fan_clean_days = 1;
  g.cfg.fan_clean.last_epoch = 1700000000u;
  g.cfg.fan_clean.since_s = 86400 - 150;
  auto pause = [&](Id id, uint32_t t) {
    char s[48];
    snprintf(s, sizeof s, "pause %d -> %d", static_cast<int>(id), g.hub->pauseSensor(id, t) ? 1 : 0);
    g.note(s);
  };
  g.run(330000, {
      {20000, [&] { g.note("altitude 300"); g.hub->setAltitude(300); }},
      {50000, [&] { g.note("asc off"); g.hub->setScd41Asc(false); }},
      {60000, [&] { g.note("offset -2.25"); g.hub->setSen68TempOffset(-2.25f); }},
      {70000, [&] { g.note("scd41 fast"); g.hub->setScd41Fast(true); }},
      {75000, [&] { g.note("sht45 period 5000"); g.hub->setSht45PeriodMs(5000, 75000); }},
      {80000, [&] { g.note("patrol 20000/1000"); g.hub->setI2cPatrol(20000, 1000, 80000); }},
      {90000, [&] { pause(kSen68, 90000); pause(kScd41, 90000); pause(kSht45, 90000); }},
      {100000, [&] { g.note("resume all"); g.hub->resumeSensor(kSen68, 100000); g.hub->resumeSensor(kScd41, 100000); g.hub->resumeSensor(kSht45, 100000); }},
      {120000, [&] { g.note("clock"); g.hub->setClock(1800000000u, 120000); }},
      {125000, [&] { g.note("scd41 slow, sht45 1000"); g.hub->setScd41Fast(false); g.hub->setSht45PeriodMs(1000, 125000); }},
      {260000, [&] { pause(kScd41, 260000); }},
      {262000, [&] { g.note("resume scd41 + cancel sen68"); g.hub->resumeSensor(kScd41, 262000); pause(kSen68, 262000); g.hub->resumeSensor(kSen68, 262000); }},
      {300000, [&] {
         FanCleanRecord rec;
         char s[64];
         const bool d = g.hub->takeFanCleanSave(&rec);
         snprintf(s, sizeof s, "fan save %d %u %u %d", d ? 1 : 0, rec.last_epoch, rec.since_s, rec.ever ? 1 : 0);
         g.note(s);
       }},
  });
  compareGolden("settings_pause_autoclean", g.bus.out);
}

// 주소 스캔 (막는 함수): 동작 중인 센서는 ping 안 함
void test_trace_scan() {
  Rig g;
  fakeSen68(g.fake);
  fakeSht45(g.fake);
  g.fake.device(0x29);  // 예상 밖 장치
  g.run(12000, {
      {5000, [&] {
         const I2cScanResult r = g.hub->scanI2c();
         char s[160];
         snprintf(s, sizeof s, "scan n %d first %02X found %d %d %d rec %u", r.n_found, r.n_found ? r.found[0] : 0,
                  r.expected[0].found ? 1 : 0, r.expected[1].found ? 1 : 0, r.expected[2].found ? 1 : 0, r.recoveries);
         g.note(s);
         snprintf(s, sizeof s, "ids %s|%s %s|%s %s|%s", r.expected[0].model, r.expected[0].serial, r.expected[1].model,
                  r.expected[1].serial, r.expected[2].model, r.expected[2].serial);
         g.note(s);
       }},
  });
  compareGolden("scan", g.bus.out);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_trace_boot_normal);
  RUN_TEST(test_trace_missing_then_present);
  RUN_TEST(test_trace_errors_restart);
  RUN_TEST(test_trace_scd41_quick_recover);
  RUN_TEST(test_trace_actions);
  RUN_TEST(test_trace_settings_pause_autoclean);
  RUN_TEST(test_trace_scan);
  return UNITY_END();
}
