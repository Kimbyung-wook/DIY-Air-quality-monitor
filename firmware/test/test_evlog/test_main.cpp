// 점검 기록 (lib/evlog, lib/bridge/evlog_bridge.h): 저장 거름·묶기·반쪽 줄·회전·끔·재부팅·삭제·공장 초기화
#include <unity.h>

#include <string.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "evlog.h"
#include "evlog_bridge.h"
#include "i2c_log.h"
#include "readings.h"

using namespace evlog;

struct MemIo : FileIo {
  std::map<std::string, std::vector<uint8_t>> files;
  int appends = 0, removes = 0;
  bool size(const char* p, size_t* n) override {
    auto it = files.find(p);
    if (it == files.end()) return false;
    *n = it->second.size();
    return true;
  }
  size_t readAt(const char* p, size_t pos, uint8_t* buf, size_t n) override {
    auto it = files.find(p);
    if (it == files.end() || pos >= it->second.size()) return 0;
    const size_t k = std::min(n, it->second.size() - pos);
    memcpy(buf, it->second.data() + pos, k);
    return k;
  }
  bool append(const char* p, const uint8_t* buf, size_t n) override {
    ++appends;
    auto& v = files[p];
    v.insert(v.end(), buf, buf + n);
    return true;
  }
  bool remove(const char* p) override {
    ++removes;
    files.erase(p);
    return true;
  }
  size_t total() const {
    size_t t = 0;
    for (auto& f : files) t += f.second.size();
    return t;
  }
};

struct MemStore : StateStore {
  bool has = false;
  Persist p;
  int saves = 0;
  bool load(Persist* o) override {
    if (!has) return false;
    *o = p;
    return true;
  }
  bool save(const Persist& o) override {
    has = true;
    p = o;
    ++saves;
    return true;
  }
  void clear() override {
    has = false;
    p = Persist();
  }
};

static std::vector<Record> readAll(const Logger& lg, uint32_t from = 0) {
  std::vector<Record> out;
  Record buf[16];
  for (;;) {
    uint32_t first = 0, end = 0;
    const int n = lg.read(from, buf, 16, &first, &end);
    for (int i = 0; i < n; ++i) out.push_back(buf[i]);
    if (n == 0) break;
    from = buf[n - 1].seq + 1;
  }
  return out;
}

void test_encode_decode() {
  Record r;
  r.seq = 77;
  r.boot = 12;
  r.uptime_ms = 123456;
  r.epoch = 1800000000u;
  r.kind = Kind::Recover;
  r.arg = 4;
  r.data = 0xABCD;
  r.count = 9;
  r.last_ms = 130000;
  uint8_t b[kRecordBytes];
  encode(r, b);
  Record o;
  TEST_ASSERT_TRUE(decode(b, &o));
  TEST_ASSERT_EQUAL_UINT32(77, o.seq);
  TEST_ASSERT_EQUAL_UINT16(12, o.boot);
  TEST_ASSERT_EQUAL_UINT32(123456, o.uptime_ms);
  TEST_ASSERT_EQUAL_UINT32(1800000000u, o.epoch);
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::Recover), static_cast<int>(o.kind));
  TEST_ASSERT_EQUAL_UINT8(4, o.arg);
  TEST_ASSERT_EQUAL_UINT32(0xABCD, o.data);
  TEST_ASSERT_EQUAL_UINT16(9, o.count);
  TEST_ASSERT_EQUAL_UINT32(130000, o.last_ms);
  b[20] ^= 1;
  TEST_ASSERT_FALSE(decode(b, &o));
  uint8_t z[kRecordBytes] = {0};
  TEST_ASSERT_FALSE(decode(z, &o));  // 반쪽 줄을 채운 0 칸
  TEST_ASSERT_EQUAL_STRING("recover", kindName(Kind::Recover));
  TEST_ASSERT_EQUAL_STRING("log_start", kindName(Kind::LogStart));
}

// 끔: 사건이 와도 플래시·NVS에 아무것도 안 씀
void test_off_writes_nothing() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 5);
  for (uint32_t t = 0; t < 120000; t += 100) {
    lg.add(t, Kind::Err, 1, static_cast<uint32_t>(t));
    lg.add(t, Kind::Boot, 1, 5);
    lg.tick(t, 1800000000u);
  }
  lg.flush(120000);
  TEST_ASSERT_EQUAL(0, io.appends);
  TEST_ASSERT_EQUAL(0, io.removes);
  TEST_ASSERT_EQUAL(0, st.saves);
  TEST_ASSERT_FALSE(lg.view(0).on);
  TEST_ASSERT_EQUAL_UINT32(0, lg.view(0).records);
}

// 묶기: 같은 사건이 10초 안에 되풀이되면 한 줄 (count, last_ms), 쓰기는 10초에 한 번 이하
void test_merge_storm() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 3);
  uint32_t t = 1000;
  lg.tick(t, 1800000000u);
  lg.start(t);
  for (int i = 0; i < 500; ++i, t += 100) {  // 50초 동안 0.1초마다 같은 오류
    lg.add(t, Kind::Err, 2, 1);
    lg.tick(t, 1800000000u + (t - 1000) / 1000);
  }
  const int appends_storm = io.appends;
  TEST_ASSERT_TRUE(appends_storm <= 6);  // 50초에 10초 간격 이하
  lg.add(t, Kind::Err, 2, 0);            // 다른 data → 새 줄
  t += 20000;
  lg.tick(t, 1800000000u);
  lg.flush(t);
  std::vector<Record> v = readAll(lg);
  TEST_ASSERT_EQUAL(3, static_cast<int>(v.size()));
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::LogStart), static_cast<int>(v[0].kind));
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::Err), static_cast<int>(v[1].kind));
  TEST_ASSERT_EQUAL_UINT16(500, v[1].count);
  TEST_ASSERT_EQUAL_UINT32(1000, v[1].uptime_ms);
  TEST_ASSERT_EQUAL_UINT32(1000 + 499 * 100, v[1].last_ms);
  TEST_ASSERT_EQUAL_UINT32(1800000000u, v[1].epoch);
  TEST_ASSERT_EQUAL_UINT16(3, v[1].boot);
  TEST_ASSERT_EQUAL_UINT32(0, v[2].data);
  TEST_ASSERT_EQUAL_UINT32(v[1].seq + 1, v[2].seq);
  // 11초 넘게 떨어진 같은 사건은 따로
  lg.add(t, Kind::Err, 2, 0);
  lg.flush(t);
  TEST_ASSERT_EQUAL(4, static_cast<int>(readAll(lg).size()));
}

// 부팅 줄은 바로 씀, 나머지는 10초 뒤
void test_boot_written_now() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.start(0);
  lg.tick(0, 0);
  const int a0 = io.appends;
  lg.add(5, Kind::Boot, 1, 9);
  TEST_ASSERT_TRUE(io.appends > a0);
  TEST_ASSERT_EQUAL(2, static_cast<int>(readAll(lg).size()));
  lg.add(10, Kind::Wifi, 1, 0);
  lg.tick(2000, 0);
  TEST_ASSERT_EQUAL_UINT32(2 * kRecordBytes, io.total());  // 아직 RAM
  TEST_ASSERT_EQUAL(3, static_cast<int>(readAll(lg).size()));  // 읽기는 RAM 줄 포함
  lg.tick(21000, 0);
  TEST_ASSERT_EQUAL_UINT32(3 * kRecordBytes, io.total());
}

// 사건이 끊이지 않으면 쓰기는 평균 시간당 60번 정도로 (플래시 수명), 줄은 잃지 않음
void test_flush_budget() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.start(0);
  uint32_t t = 0, i = 0;
  const int a0 = io.appends;
  for (; t < 3 * 3600000ul; t += 15000) {  // 3시간, 15초마다 다른 사건
    lg.add(t, Kind::Err, 0, ++i);
    lg.tick(t, 0);
  }
  const int writes = io.appends - a0;
  TEST_ASSERT_TRUE(writes <= 30 + 3 * 60 + 5);
  lg.flush(t);
  TEST_ASSERT_EQUAL(static_cast<int>(i + 1), static_cast<int>(readAll(lg).size()));
}

// I2C 사건 옮기기: 정상 스캔·Co2는 안 남김, 문제 스캔·나머지는 남김, 놓친 개수는 Lost
void test_pump_filters() {
  using namespace sensors;
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.start(0);
  I2cEventLog log;
  bridge::I2cPump pump;
  const uint16_t ok = kScanSdaHigh | kScanSclHigh;
  log.add(1, I2cEv::Boot, 1, 7);
  log.add(2, I2cEv::Scan, 7, ok);                  // 처음 (세 센서 응답) → 정상
  log.add(3, I2cEv::Co2, 0, 612);                  // 안 남김
  log.add(4, I2cEv::Scan, 7, ok);                  // 정상
  log.add(5, I2cEv::Scan, 3, ok | kScanSen68Busy); // 팬 세정 중 0x6B 안 함 → 정상
  log.add(6, I2cEv::Scan, 7, ok | kScanActionBusy);  // 정상
  log.add(7, I2cEv::Scan, 5, ok);                  // 0x62 빠짐 → 문제
  log.add(8, I2cEv::Scan, 0, kScanSclHigh | kScanSkipped);  // SDA LOW → 문제
  log.add(9, I2cEv::Err, kScd41, kErrNack);
  log.add(10, I2cEv::State, kZe07, 3);
  TEST_ASSERT_EQUAL_UINT32(0, bridge::pumpI2c(log, &pump, lg, 10));
  lg.flush(10);
  std::vector<Record> v = readAll(lg);
  TEST_ASSERT_EQUAL(6, static_cast<int>(v.size()));  // log_start, boot, scan×2, err, state
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::Boot), static_cast<int>(v[1].kind));
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::Scan), static_cast<int>(v[2].kind));
  TEST_ASSERT_EQUAL_UINT8(5, v[2].arg);
  TEST_ASSERT_EQUAL_UINT32(7, v[2].uptime_ms);
  TEST_ASSERT_EQUAL_UINT8(0, v[3].arg);
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::Err), static_cast<int>(v[4].kind));
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::State), static_cast<int>(v[5].kind));
  // 미연결 센서(한 번도 응답 안 함)는 빠져도 정상
  log.add(11, I2cEv::Scan, 7, ok);
  // 고리 버퍼가 넘칠 만큼 쌓인 뒤 읽으면 놓친 개수
  for (uint32_t i = 0; i < I2cEventLog::kCap + 20; ++i) log.add(100 + i, I2cEv::Co2, 0, 400);
  TEST_ASSERT_EQUAL_UINT32(21, bridge::pumpI2c(log, &pump, lg, 2000));
  lg.flush(2000);
  v = readAll(lg);
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::Lost), static_cast<int>(v.back().kind));
  TEST_ASSERT_EQUAL_UINT32(21, v.back().data);
  TEST_ASSERT_EQUAL_UINT32(log.end(), pump.since);
}

// 쓰다가 전원이 끊긴 파일: 반쪽 줄을 0으로 채워 칸을 맞추고 이어 씀, 번호도 이어짐
void test_partial_tail_resume() {
  MemIo io;
  MemStore st;
  {
    Logger lg;
    lg.begin(&io, &st, true, 1);
    lg.start(0);
    lg.add(1, Kind::Wifi, 1, 0);
    lg.add(2, Kind::Hub, 1, 0);
    lg.flush(3);
  }
  std::vector<uint8_t>& f = io.files[kFiles[0]];
  TEST_ASSERT_EQUAL(3 * kRecordBytes, f.size());
  // 넷째 줄을 쓰다가 13바이트에서 끊김
  uint8_t b[kRecordBytes];
  Record r;
  r.seq = 3;
  r.kind = Kind::Heap;
  encode(r, b);
  f.insert(f.end(), b, b + 13);
  Logger lg;
  lg.begin(&io, &st, true, 2);
  TEST_ASSERT_TRUE(lg.on());  // 켬 상태 이어 감
  TEST_ASSERT_EQUAL(3, static_cast<int>(readAll(lg).size()));
  lg.add(100, Kind::Boot, 1, 2);
  TEST_ASSERT_EQUAL(0u, io.files[kFiles[0]].size() % kRecordBytes);
  std::vector<Record> v = readAll(lg);
  TEST_ASSERT_EQUAL(4, static_cast<int>(v.size()));
  TEST_ASSERT_EQUAL_UINT32(3, v[3].seq);  // 깨진 줄 번호(3)는 저장 안 됐으니 다시 씀
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::Boot), static_cast<int>(v[3].kind));
  TEST_ASSERT_EQUAL_UINT16(2, v[3].boot);
  // 다시 부팅해도 같은 결과
  Logger lg2;
  lg2.begin(&io, &st, true, 3);
  TEST_ASSERT_EQUAL(4, static_cast<int>(readAll(lg2).size()));
}

// 가득 차면 오래된 파일을 비우고 다른 파일에 (합 96KB 이하, 번호 순서 유지)
void test_rotation() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.start(0);
  const uint32_t per = kFileBytes / kRecordBytes;
  const uint32_t total = per * 2 + 100;
  uint32_t t = 0;
  for (uint32_t i = 1; i < total; ++i, t += 10) {
    lg.add(t, Kind::Err, 0, i);  // 모두 다른 data → 묶이지 않음
    if (i % 200 == 0) lg.flush(t);
  }
  lg.flush(t);
  TEST_ASSERT_TRUE(io.files[kFiles[0]].size() <= kFileBytes);
  TEST_ASSERT_TRUE(io.files[kFiles[1]].size() <= kFileBytes);
  TEST_ASSERT_TRUE(io.total() <= kCapBytes);
  std::vector<Record> v = readAll(lg);
  TEST_ASSERT_TRUE(v.size() > per);
  TEST_ASSERT_TRUE(v.size() <= 2 * per);
  for (size_t i = 1; i < v.size(); ++i) TEST_ASSERT_EQUAL_UINT32(v[i - 1].seq + 1, v[i].seq);
  TEST_ASSERT_EQUAL_UINT32(total - 1, v.back().seq);
  TEST_ASSERT_TRUE(v.front().seq > 0);  // 가장 오래된 쪽이 버려짐
  uint32_t first = 0, end = 0;
  Record one;
  lg.read(0, &one, 1, &first, &end);
  TEST_ASSERT_EQUAL_UINT32(v.front().seq, first);
  TEST_ASSERT_EQUAL_UINT32(total, end);
  // 다시 부팅: 쓰는 파일·번호 이어 감
  Logger lg2;
  lg2.begin(&io, &st, true, 2);
  lg2.add(t, Kind::Boot, 1, 2);
  std::vector<Record> w = readAll(lg2);
  TEST_ASSERT_EQUAL_UINT32(total, w.back().seq);
  TEST_ASSERT_TRUE(io.total() <= kCapBytes);
}

// 재부팅 뒤 켬 유지, 기록 시간 합침, 마지막 동작 시각 10분마다 (줄은 안 늘어남), 종료하면 끔 유지
void test_reboot_keeps_on_and_alive() {
  MemIo io;
  MemStore st;
  {
    Logger lg;
    lg.begin(&io, &st, true, 10);
    lg.tick(0, 1800000000u);
    lg.start(0);
    TEST_ASSERT_EQUAL_UINT32(1800000000u, lg.view(0).started_epoch);
    for (uint32_t t = 0; t <= 25 * 60000ul; t += 1000) lg.tick(t, 1800000000u + t / 1000);
    TEST_ASSERT_EQUAL_UINT32(1800000000u + 20 * 60, st.p.alive.epoch);  // 10분·20분에 저장
    TEST_ASSERT_EQUAL_UINT32(20 * 60, st.p.alive.uptime_s);
    TEST_ASSERT_EQUAL_UINT32(10, st.p.alive.boot);
    TEST_ASSERT_EQUAL(1, static_cast<int>(readAll(lg).size()));  // log_start만
    // 전원 끊김 (flush 없음)
  }
  Logger lg;
  lg.begin(&io, &st, true, 11);
  TEST_ASSERT_TRUE(lg.on());
  TEST_ASSERT_EQUAL_UINT32(20 * 60, lg.lastAlive().uptime_s);  // 지난 부팅의 마지막
  TEST_ASSERT_EQUAL_UINT32(1800000000u, lg.view(0).started_epoch);
  lg.tick(0, 0);  // 시각 모름 (전원을 뺐다 켬)
  TEST_ASSERT_EQUAL_UINT32(20 * 60 + 30, lg.view(30000).run_s);
  lg.add(100, Kind::Boot, 1, 11);
  std::vector<Record> v = readAll(lg);
  TEST_ASSERT_EQUAL(2, static_cast<int>(v.size()));
  TEST_ASSERT_EQUAL_UINT32(0, v[1].epoch);
  lg.stop(60000);
  TEST_ASSERT_FALSE(st.p.on);
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::LogStop), static_cast<int>(readAll(lg).back().kind));
  // 끔으로 다시 부팅 → 쓰기 0
  const int a = io.appends;
  Logger lg3;
  lg3.begin(&io, &st, true, 12);
  TEST_ASSERT_FALSE(lg3.on());
  lg3.add(5, Kind::Boot, 1, 12);
  lg3.tick(20 * 60000ul, 0);
  TEST_ASSERT_EQUAL(a, io.appends);
  TEST_ASSERT_EQUAL(3, static_cast<int>(readAll(lg3).size()));  // 지난 기록은 읽을 수 있음
}

// 삭제: 파일 지움, 켬이면 기록 계속 (번호 0부터, 시작 시각 새로)
void test_erase() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.tick(0, 1800000000u);
  lg.start(0);
  for (uint32_t i = 0; i < 50; ++i) lg.add(i * 20000, Kind::Hub, 0, i);
  lg.flush(1000000);
  TEST_ASSERT_TRUE(lg.view(1000000).records > 40);
  lg.tick(1000000, 1800001000u);
  lg.erase(1000000);
  TEST_ASSERT_EQUAL(0, static_cast<int>(io.files.size()));
  TEST_ASSERT_EQUAL_UINT32(0, lg.view(1000000).records);
  TEST_ASSERT_TRUE(lg.on());
  TEST_ASSERT_EQUAL_UINT32(1800001000u, lg.view(1000000).started_epoch);
  TEST_ASSERT_EQUAL_UINT32(0, lg.view(1000000).run_s);
  lg.add(1000001, Kind::Wifi, 0, 0);
  lg.flush(1000002);
  std::vector<Record> v = readAll(lg);
  TEST_ASSERT_EQUAL(1, static_cast<int>(v.size()));
  TEST_ASSERT_EQUAL_UINT32(0, v[0].seq);
}

// 공장 초기화: 파일·켬 상태 모두 지움 → 다음 부팅은 끔·빈 기록
void test_factory_wipe() {
  MemIo io;
  MemStore st;
  {
    Logger lg;
    lg.begin(&io, &st, true, 1);
    lg.start(0);
    lg.add(1, Kind::Boot, 1, 1);
  }
  Logger::wipe(&io, &st);
  TEST_ASSERT_EQUAL(0, static_cast<int>(io.files.size()));
  TEST_ASSERT_FALSE(st.has);
  Logger lg;
  lg.begin(&io, &st, true, 2);
  TEST_ASSERT_FALSE(lg.on());
  TEST_ASSERT_EQUAL(0, static_cast<int>(readAll(lg).size()));
}

// 파일 시스템 없음: 켬이어도 쓰지 않음 (RAM 줄은 가장 오래된 것부터 버림)
void test_no_fs() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, false, 1);
  lg.start(0);
  for (uint32_t i = 0; i < 100; ++i) lg.add(i * 20000, Kind::Err, 0, i);
  lg.flush(3000000);
  TEST_ASSERT_EQUAL(0, io.appends);
  TEST_ASSERT_FALSE(lg.view(0).fs_ok);
  TEST_ASSERT_EQUAL_UINT32(kPending, lg.view(0).records);
}

void test_heap_watch() {
  HeapWatch w;
  TEST_ASSERT_FALSE(w.note(70000));  // 처음 = 기준
  TEST_ASSERT_FALSE(w.note(68000));  // 2KB만
  TEST_ASSERT_TRUE(w.note(65904));   // 4096 이상
  TEST_ASSERT_FALSE(w.note(70000));
  TEST_ASSERT_FALSE(w.note(62000));
  TEST_ASSERT_TRUE(w.note(61808));
  TEST_ASSERT_EQUAL_UINT32(61808, w.min());
}

// GET /api/log 쪽 채우기
void test_fill_page() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 4);
  lg.start(0);
  for (uint32_t i = 0; i < 40; ++i) lg.add(i * 20000, Kind::Clock, 1, i);
  api::EvLogPage p;
  bridge::fillEvLogPage(lg, false, 0, &p);
  TEST_ASSERT_TRUE(p.on);
  TEST_ASSERT_EQUAL(api::EvLogPage::kMax, p.n);
  TEST_ASSERT_EQUAL_UINT32(0, p.first);
  TEST_ASSERT_EQUAL_UINT32(41, p.end);
  TEST_ASSERT_EQUAL_STRING("log_start", p.rec[0].kind);
  TEST_ASSERT_EQUAL_STRING("clock", p.rec[1].kind);
  bridge::fillEvLogPage(lg, true, 30, &p);
  TEST_ASSERT_EQUAL(11, p.n);
  TEST_ASSERT_EQUAL_UINT32(30, p.rec[0].seq);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_encode_decode);
  RUN_TEST(test_off_writes_nothing);
  RUN_TEST(test_merge_storm);
  RUN_TEST(test_boot_written_now);
  RUN_TEST(test_flush_budget);
  RUN_TEST(test_pump_filters);
  RUN_TEST(test_partial_tail_resume);
  RUN_TEST(test_rotation);
  RUN_TEST(test_reboot_keeps_on_and_alive);
  RUN_TEST(test_erase);
  RUN_TEST(test_factory_wipe);
  RUN_TEST(test_no_fs);
  RUN_TEST(test_heap_watch);
  RUN_TEST(test_fill_page);
  return UNITY_END();
}

void setUp() {}
void tearDown() {}
