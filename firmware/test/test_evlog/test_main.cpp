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
  TEST_ASSERT_EQUAL_STRING("i2c_speed", kindName(Kind::I2cSpeed));
  TEST_ASSERT_EQUAL(41, static_cast<int>(Kind::I2cSpeed));  // 기기에 쌓인 기록과 번호가 같아야 함 (끝에만 더함)
  TEST_ASSERT_EQUAL_STRING("ota", kindName(Kind::Ota));
  TEST_ASSERT_EQUAL(42, static_cast<int>(Kind::Ota));
  TEST_ASSERT_TRUE(category(Kind::Ota) == Filter::Device);
  TEST_ASSERT_EQUAL(40, static_cast<int>(Kind::LogResume));
  TEST_ASSERT_EQUAL_STRING("direct", kindName(Kind::Direct));
  TEST_ASSERT_EQUAL(43, static_cast<int>(Kind::Direct));
  TEST_ASSERT_TRUE(category(Kind::Direct) == Filter::Device);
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
  TEST_ASSERT_EQUAL(static_cast<int>(LogState::Off), static_cast<int>(lg.view(0).state));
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
  TEST_ASSERT_EQUAL(static_cast<int>(LogState::Off), static_cast<int>(st.p.state));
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

// 삭제: Off에서만, 모든 회차, 번호 0부터. 회차 번호는 이어 감
void test_erase() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.start(0);
  for (uint32_t i = 0; i < 50; ++i) lg.add(i * 20000, Kind::Hub, 0, i);
  lg.flush(1000000);
  TEST_ASSERT_TRUE(lg.view(1000000).records > 40);
  TEST_ASSERT_FALSE(lg.erase(1000000));  // 기록 중엔 안 됨
  lg.pause(1000000);
  TEST_ASSERT_FALSE(lg.erase(1000000));  // 중지 중에도 안 됨
  lg.stop(1000000);
  TEST_ASSERT_TRUE(lg.erase(1000000));
  TEST_ASSERT_EQUAL(0, static_cast<int>(io.files.size()));
  TEST_ASSERT_EQUAL_UINT32(0, lg.view(1000000).records);
  lg.start(1000001);
  TEST_ASSERT_EQUAL_UINT16(2, lg.session());
  std::vector<Record> v = readAll(lg);
  TEST_ASSERT_EQUAL(1, static_cast<int>(v.size()));
  TEST_ASSERT_EQUAL_UINT32(0, v[0].seq);
  TEST_ASSERT_EQUAL_UINT16(2, v[0].session);
}

// 상태 셋: 시작(새 회차)·중지·재시작(같은 회차)·종료, 안 되는 전환은 false, 전환마다 한 줄 바로 씀.
// 중지 동안 사건·마지막 동작 시각 안 씀, 기록 시간은 Running만 셈, 전원을 껐다 켜도 상태 유지
void test_states() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  TEST_ASSERT_FALSE(lg.pause(0));
  TEST_ASSERT_FALSE(lg.resume(0));
  TEST_ASSERT_FALSE(lg.stop(0));
  TEST_ASSERT_TRUE(lg.start(0));
  TEST_ASSERT_FALSE(lg.start(0));
  TEST_ASSERT_EQUAL_UINT16(1, lg.session());
  TEST_ASSERT_EQUAL_UINT32(kRecordBytes, io.total());  // 시작 줄 바로
  lg.add(1000, Kind::Err, 0, 0);
  TEST_ASSERT_TRUE(lg.pause(60000));
  TEST_ASSERT_EQUAL(static_cast<int>(LogState::Paused), static_cast<int>(st.p.state));
  TEST_ASSERT_EQUAL_UINT32(3 * kRecordBytes, io.total());  // 오류 + 중지 줄 바로
  TEST_ASSERT_EQUAL_UINT32(60, lg.view(60000).run_s);
  const int a = io.appends, saves = st.saves;
  for (uint32_t t = 60000; t < 60000 + 30 * 60000ul; t += 1000) {
    lg.add(t, Kind::Err, 1, t);
    lg.tick(t, 0);
  }
  TEST_ASSERT_EQUAL(a, io.appends);      // 중지 동안 쓰기 0
  TEST_ASSERT_EQUAL(saves, st.saves);    // 마지막 동작 시각도 안 씀
  TEST_ASSERT_EQUAL_UINT32(60, lg.view(2000000).run_s);
  // 전원 끊김 → 중지 상태 유지
  Logger lg2;
  lg2.begin(&io, &st, true, 2);
  TEST_ASSERT_EQUAL(static_cast<int>(LogState::Paused), static_cast<int>(lg2.state()));
  lg2.add(5, Kind::Boot, 1, 2);
  TEST_ASSERT_EQUAL(a, io.appends);
  TEST_ASSERT_FALSE(lg2.start(10));
  TEST_ASSERT_TRUE(lg2.resume(10000));
  TEST_ASSERT_EQUAL_UINT32(60, lg2.view(9995).run_s);  // 화면이 몇 ms 앞선 now로 그려도 (전에는 49d17h)
  TEST_ASSERT_EQUAL_UINT16(1, lg2.session());  // 같은 회차
  lg2.add(20000, Kind::Wifi, 0, 0);
  TEST_ASSERT_EQUAL_UINT32(60 + 20, lg2.view(30000).run_s);
  TEST_ASSERT_TRUE(lg2.stop(30000));
  TEST_ASSERT_EQUAL(static_cast<int>(LogState::Off), static_cast<int>(lg2.state()));
  TEST_ASSERT_TRUE(lg2.start(40000));
  TEST_ASSERT_EQUAL_UINT16(2, lg2.session());  // 새 회차, 앞 회차 남김
  std::vector<Record> v = readAll(lg2);
  const Kind want[] = {Kind::LogStart, Kind::Err, Kind::LogPause, Kind::LogResume, Kind::Wifi, Kind::LogStop, Kind::LogStart};
  const uint16_t sess[] = {1, 1, 1, 1, 1, 1, 2};
  TEST_ASSERT_EQUAL(7, static_cast<int>(v.size()));
  for (int i = 0; i < 7; ++i) {
    TEST_ASSERT_EQUAL(static_cast<int>(want[i]), static_cast<int>(v[i].kind));
    TEST_ASSERT_EQUAL_UINT16(sess[i], v[i].session);
  }
  // 중지에서 바로 종료도 됨 (종료 줄 남김)
  lg2.pause(50000);
  TEST_ASSERT_TRUE(lg2.stop(51000));
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::LogStop), static_cast<int>(readAll(lg2).back().kind));
  TEST_ASSERT_EQUAL_STRING("paused", stateName(LogState::Paused));
}

void test_category() {
  TEST_ASSERT_EQUAL(static_cast<int>(Filter::Sensor), static_cast<int>(category(Kind::Err)));
  for (Kind k : {Kind::Err, Kind::Restart, Kind::State, Kind::Status, Kind::Fan, Kind::Action})
    TEST_ASSERT_EQUAL(static_cast<int>(Filter::Sensor), static_cast<int>(category(k)));
  for (Kind k : {Kind::Line, Kind::Recover, Kind::Scan, Kind::Mode, Kind::Lost, Kind::I2cSpeed})
    TEST_ASSERT_EQUAL(static_cast<int>(Filter::Line), static_cast<int>(category(k)));
  for (Kind k : {Kind::Boot, Kind::Wifi, Kind::Hub, Kind::Heap, Kind::Clock, Kind::LogStart, Kind::LogPause,
                 Kind::LogResume, Kind::LogStop})
    TEST_ASSERT_EQUAL(static_cast<int>(Filter::Device), static_cast<int>(category(k)));
  TEST_ASSERT_TRUE(matches(Filter::All, Kind::Line));
  TEST_ASSERT_FALSE(matches(Filter::Sensor, Kind::Line));
}

// 한 줄씩 섞어 넣기: i % 3 == 0 Line(data i), 1 Err, 2 Wifi
static void fillMixed(Logger& lg, uint32_t n, uint32_t* t) {
  for (uint32_t i = 0; i < n; ++i, *t += 10) {
    const Kind k = i % 3 == 0 ? Kind::Line : i % 3 == 1 ? Kind::Err : Kind::Wifi;
    lg.add(*t, k, 0, i);
    if (i % 100 == 99) lg.flush(*t);
  }
}

static std::vector<Record> queryAll(const Logger& lg, Query q, int page, int* pages = nullptr) {
  std::vector<Record> out;
  Record buf[32];
  q.offset = 0;
  int np = 0;
  for (;;) {
    QueryResult r = lg.query(q, buf, page);
    q.end_seq = r.end_seq;
    ++np;
    for (int i = 0; i < r.n; ++i) out.push_back(buf[i]);
    q.offset += static_cast<uint32_t>(r.n);
    if (r.n < page || q.offset >= r.total) break;
  }
  if (pages) *pages = np;
  return out;
}

// 필터·정렬·쪽 경계: 쪽을 이어 붙이면 전체와 같고, 겹침·빠짐 없음 (파일 2개 + RAM에 걸침)
void test_query_filter_order_pages() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.start(0);  // seq 0 = LogStart (Device)
  uint32_t t = 10;
  const uint32_t per = kFileBytes / kRecordBytes;
  fillMixed(lg, per + 50, &t);  // 두 파일에 걸침
  lg.flush(t);
  fillMixed(lg, 7, &t);         // 일부는 RAM에
  const std::vector<Record> all = readAll(lg);
  for (Filter f : {Filter::All, Filter::Sensor, Filter::Line, Filter::Device}) {
    std::vector<Record> want;
    for (const Record& r : all)
      if (matches(f, r.kind)) want.push_back(r);
    for (bool newest : {true, false}) {
      for (int page : {1, 7, 16, 32}) {
        Query q;
        q.filter = f;
        q.newest_first = newest;
        Record one[32];
        const QueryResult r0 = lg.query(q, one, page);
        TEST_ASSERT_EQUAL_UINT32(want.size(), r0.total);
        std::vector<Record> got = queryAll(lg, q, page);
        TEST_ASSERT_EQUAL(static_cast<int>(want.size()), static_cast<int>(got.size()));
        for (size_t i = 0; i < got.size(); ++i) {
          const Record& w = newest ? want[want.size() - 1 - i] : want[i];
          TEST_ASSERT_EQUAL_UINT32(w.seq, got[i].seq);
        }
      }
    }
  }
  // 맞는 게 없으면 0
  Logger empty;
  MemIo io2;
  MemStore st2;
  empty.begin(&io2, &st2, true, 1);
  Query q;
  q.filter = Filter::Line;
  Record b[4];
  QueryResult r = empty.query(q, b, 4);
  TEST_ASSERT_EQUAL(0, r.n);
  TEST_ASSERT_EQUAL_UINT32(0, r.total);
  // offset이 total을 넘으면 0
  q.offset = 999999;
  TEST_ASSERT_EQUAL(0, lg.query(q, b, 4).n);
}

// 보는 도중 새 줄·회전: end_seq로 고정한 최신순 쪽은 자리가 안 튐, 겹침 없음
void test_query_while_adding_and_rotating() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.start(0);
  uint32_t t = 10;
  const uint32_t per = kFileBytes / kRecordBytes;
  fillMixed(lg, per - 20, &t);
  lg.flush(t);
  Query q;  // 최신순·전체
  Record a[10], b[10];
  QueryResult r1 = lg.query(q, a, 10);
  q.end_seq = r1.end_seq;
  const uint32_t total1 = r1.total;
  fillMixed(lg, 300, &t);  // 새 줄 (쓰는 파일 끝·RAM), 회전 한 번
  lg.flush(t);
  fillMixed(lg, 5, &t);    // RAM
  QueryResult again = lg.query(q, b, 10);
  TEST_ASSERT_EQUAL_UINT32(total1, again.total);  // 아직 회전으로 버린 줄 없음 (오래된 파일은 비어 있었음)
  for (int i = 0; i < 10; ++i) TEST_ASSERT_EQUAL_UINT32(a[i].seq, b[i].seq);
  q.offset = 10;
  QueryResult r2 = lg.query(q, b, 10);
  TEST_ASSERT_EQUAL_UINT32(a[9].seq - 1, b[0].seq);  // 다음 쪽이 바로 이어짐
  TEST_ASSERT_EQUAL(10, r2.n);
  // 회전으로 오래된 파일이 지워지면: 최신순 앞쪽은 그대로, total만 줄어듦
  fillMixed(lg, per + 10, &t);
  lg.flush(t);
  q.offset = 0;
  QueryResult r3 = lg.query(q, b, 10);
  TEST_ASSERT_TRUE(r3.total < total1 + 1);
  for (int i = 0; i < r3.n; ++i) TEST_ASSERT_TRUE(b[i].seq < q.end_seq);
}

// 최대 용량(두 파일 가득)에서 한 번 읽는 양 (보고용 메시지)
void test_query_read_cost() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  lg.start(0);
  uint32_t t = 10;
  const uint32_t per = kFileBytes / kRecordBytes;
  fillMixed(lg, 2 * per - 1, &t);  // 두 파일 가득 (회전 직전)
  lg.flush(t);
  TEST_ASSERT_EQUAL_UINT32(kCapBytes, io.total());
  Logger lg2;  // 부팅: 파일 전체를 한 번 읽음
  lg2.begin(&io, &st, true, 2);
  Record b[16];
  char msg[160];
  struct C { Filter f; bool newest; uint32_t off; const char* name; } cases[] = {
      {Filter::All, true, 0, "all newest p0"},
      {Filter::All, false, 0, "all oldest p0"},
      {Filter::Line, true, 0, "line newest p0"},
      {Filter::All, true, 3000, "all newest last page"},
      {Filter::Device, false, 1000, "device oldest p1000"},
  };
  for (const C& c : cases) {
    Query q;
    q.filter = c.f;
    q.newest_first = c.newest;
    q.offset = c.off;
    const QueryResult r = lg2.query(q, b, 16);
    TEST_ASSERT_TRUE(r.bytes_read <= kCapBytes);
    snprintf(msg, sizeof msg, "query %s: read %lu B, rows %d, total %lu", c.name,
             static_cast<unsigned long>(r.bytes_read), r.n, static_cast<unsigned long>(r.total));
    TEST_MESSAGE(msg);
  }
  Query q;
  TEST_ASSERT_TRUE(lg2.query(q, b, 16).bytes_read <= 2 * 16 * kRecordBytes);  // 최신순 첫 쪽은 거의 바로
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

void test_sensor_states_at_start() {
  MemIo io;
  MemStore st;
  Logger lg;
  lg.begin(&io, &st, true, 1);
  const sensors::State now[sensors::kCount] = {sensors::State::Ok, sensors::State::Missing, sensors::State::Ok, sensors::State::Warmup};
  bridge::addSensorStates(now, lg, 5, false);  // 꺼짐이면 안 남음
  TEST_ASSERT_EQUAL_UINT32(0, lg.end());
  TEST_ASSERT_TRUE(lg.start(1000));
  bridge::addSensorStates(now, lg, 1001, false);
  TEST_ASSERT_EQUAL_UINT32(1 + 4, lg.end());
  bridge::addSensorStates(now, lg, 30000, true);  // 응답 없는 SCD41만
  TEST_ASSERT_EQUAL_UINT32(1 + 4 + 1, lg.end());
  lg.flush(30000);
  Record r[8];
  uint32_t first = 0, end = 0;
  TEST_ASSERT_EQUAL(6, lg.read(0, r, 8, &first, &end));
  TEST_ASSERT_EQUAL(static_cast<int>(Kind::State), static_cast<int>(r[5].kind));
  TEST_ASSERT_EQUAL_UINT8(sensors::kScd41, r[5].arg);
  TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(sensors::State::Missing), r[5].data);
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

// 직결 연결·끊김 (사용자 2026-12-31): 바뀔 때만, 재시도마다 남기지 않음
void test_direct_watch() {
  DirectWatch w;
  uint32_t d = 9;
  const auto is = [&](DirectEv e, uint32_t now, DirectRun r) {
    TEST_ASSERT_EQUAL(static_cast<int>(e), static_cast<int>(w.update(now, r, &d)));
  };
  is(DirectEv::None, 0, DirectRun::Other);  // 허브만 쓰거나 접속 중
  is(DirectEv::None, 10, DirectRun::Disconnected);  // 한 번도 연결 안 됨
  is(DirectEv::Up, 1000, DirectRun::Connected);
  TEST_ASSERT_EQUAL_UINT32(0, d);
  is(DirectEv::None, 2000, DirectRun::Connected);
  is(DirectEv::Down, 5000, DirectRun::Disconnected);
  is(DirectEv::None, 6000, DirectRun::Other);
  is(DirectEv::None, 7000, DirectRun::Disconnected);
  is(DirectEv::Up, 77000, DirectRun::Connected);
  TEST_ASSERT_EQUAL_UINT32(72, d);
  is(DirectEv::Down, 80000, DirectRun::Other);
  is(DirectEv::Deleted, 81000, DirectRun::Deleted);
  is(DirectEv::None, 82000, DirectRun::Deleted);
  is(DirectEv::Up, 90000, DirectRun::Connected);
  TEST_ASSERT_EQUAL_UINT32(10, d);
  DirectWatch f;  // 시작 실패를 되풀이해도 한 줄
  TEST_ASSERT_TRUE(f.update(0, DirectRun::Failed, &d) == DirectEv::Failed);
  TEST_ASSERT_TRUE(f.update(1, DirectRun::Other, &d) == DirectEv::None);
  TEST_ASSERT_TRUE(f.update(2, DirectRun::Failed, &d) == DirectEv::None);
  TEST_ASSERT_TRUE(f.update(3, DirectRun::Connected, &d) == DirectEv::Up);
  TEST_ASSERT_EQUAL_UINT32(0, d);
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
  TEST_ASSERT_EQUAL_STRING("running", p.state);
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
  RUN_TEST(test_states);
  RUN_TEST(test_category);
  RUN_TEST(test_query_filter_order_pages);
  RUN_TEST(test_query_while_adding_and_rotating);
  RUN_TEST(test_query_read_cost);
  RUN_TEST(test_factory_wipe);
  RUN_TEST(test_no_fs);
  RUN_TEST(test_sensor_states_at_start);
  RUN_TEST(test_heap_watch);
  RUN_TEST(test_direct_watch);
  RUN_TEST(test_fill_page);
  return UNITY_END();
}

void setUp() {}
void tearDown() {}
