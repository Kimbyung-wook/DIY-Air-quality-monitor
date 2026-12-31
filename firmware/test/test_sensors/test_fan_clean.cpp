// test_sensors: SEN68 자동 팬 세정
#include "sensor_test_util.h"

// ---- SEN68 자동 팬 세정 (REQ-SEN-13·15) ------------------------------------------


void test_fan_clean_schedule() {
  FanCleanSchedule f;
  FanCleanRecord rec;
  f.begin(rec, 0, 0);
  TEST_ASSERT_FALSE(f.record().ever);
  TEST_ASSERT_EQUAL(0, f.days());  // 0 = 끔 그대로 (0.4.1, 7일로 바꾸지 않음)
  f.setDays(31);
  TEST_ASSERT_EQUAL(30, f.days());
  f.setDays(1);
  f.tick(86399000u);
  TEST_ASSERT_FALSE(f.due());
  f.tick(86400000u);
  TEST_ASSERT_TRUE(f.due());
  f.takeDirty();
  // 시각 모를 때 세정 → 0, 같은 부팅에서 시각 받으면 거꾸로 계산
  f.onCleaned();
  TEST_ASSERT_TRUE(f.takeDirty());
  TEST_ASSERT_TRUE(f.record().ever);
  TEST_ASSERT_EQUAL_UINT32(0, f.record().last_epoch);
  TEST_ASSERT_EQUAL_UINT32(0, f.record().since_s);
  f.tick(86400000u + 125500u);
  f.setClock(1800000000u, 86400000u + 125500u);
  TEST_ASSERT_EQUAL_UINT32(125, f.record().since_s);
  TEST_ASSERT_EQUAL_UINT32(1800000000u - 125, f.record().last_epoch);
  TEST_ASSERT_TRUE(f.takeDirty());
  // 시각을 아는 동안 세정 → 그 시각
  f.tick(86400000u + 225500u);
  f.onCleaned();
  TEST_ASSERT_EQUAL_UINT32(1800000100u, f.record().last_epoch);
  // 실패 → 1시간 뒤 다시
  f.requestNow();
  TEST_ASSERT_TRUE(f.due());
  f.onFailed();
  TEST_ASSERT_FALSE(f.due());
  f.requestNow();
  TEST_ASSERT_FALSE(f.due());  // 실패 대기 중
  f.tick(86400000u + 225500u + 3600000u);
  TEST_ASSERT_TRUE(f.due());
}

void test_fan_clean_record_restored_unknown_epoch() {
  // 시각 전에 세정하고 재부팅 → 일시 '모름' 유지, 경과는 이어 셈
  FanCleanSchedule f;
  FanCleanRecord rec;
  rec.last_epoch = 0;
  rec.since_s = 5000;
  rec.ever = true;
  f.begin(rec, 7, 4294900000u);  // millis 넘침 근처에서 시작
  f.tick(4294900000u + 400000u);  // 넘침 지나 400초 뒤
  TEST_ASSERT_EQUAL_UINT32(5400, f.record().since_s);
  f.setClock(1800000000u, 4294900000u + 400000u);
  TEST_ASSERT_EQUAL_UINT32(0, f.record().last_epoch);
  TEST_ASSERT_TRUE(f.record().ever);  // 일시는 '모름'이지만 기록은 있음
  TEST_ASSERT_FALSE(f.takeDirty());
  // 가동 1시간마다 저장 요청
  f.tick(4294900000u + 400000u + 3600000u);
  TEST_ASSERT_TRUE(f.takeDirty());
}

void test_sen68_fan_cleaning_sequence() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  // 단계 중간이면 거절될 수 있으니 받아 줄 때까지
  while (!d.startFanCleaning(t)) { d.poll(t); t += 10; }
  const uint32_t t0 = t;
  TEST_ASSERT_TRUE(d.fanCleaning());
  TEST_ASSERT_FALSE(d.startFanCleaning(t));  // 이미 세정 중
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, r.pm25);  // 값 유지
  const FakeI2c::Device& dev = bus.device(Sen68Driver::kAddr);
  run(d, t, t0 + 1300);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0104));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x5607));  // stop 뒤 1.4초 기다림 (데이터시트 v1.0 §4.8.2)
  run(d, t, t0 + 1500);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x5607));
  run(d, t, t0 + 11400);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0021));  // 세정 10초 동안 측정 시작 안 함
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  run(d, t, t0 + 12500);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x0021));
  TEST_ASSERT_FALSE(d.fanCleaning());
  TEST_ASSERT_EQUAL(static_cast<int>(Sen68Driver::CleanResult::Done), static_cast<int>(d.takeCleanResult()));
  TEST_ASSERT_EQUAL(static_cast<int>(Sen68Driver::CleanResult::None), static_cast<int>(d.takeCleanResult()));
  // 명령 순서: stop → fan cleaning → start, 그 사이 다른 명령 없음
  const std::vector<uint16_t> seq = after(dev.commands(), 0x0104);
  TEST_ASSERT_TRUE(seq.size() >= 3);
  TEST_ASSERT_EQUAL_HEX16(0x0104, seq[0]);
  TEST_ASSERT_EQUAL_HEX16(0x5607, seq[1]);
  TEST_ASSERT_EQUAL_HEX16(0x0021, seq[2]);
  run(d, t, t0 + 16000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0104));  // 세정 밖에서는 stop 없음
}

void test_sen68_fan_cleaning_failure_recovers() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  while (!d.startFanCleaning(t)) { d.poll(t); t += 10; }
  run(d, t, t + 500);  // stop 보냄, 1초 대기 중
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x0104));
  bus.device(Sen68Driver::kAddr).present = false;  // 세정 명령 전에 끊김
  run(d, t, t + 1500);
  TEST_ASSERT_EQUAL(0, bus.device(Sen68Driver::kAddr).countCommand(0x5607));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
  TEST_ASSERT_FALSE(d.fanCleaning());
  TEST_ASSERT_EQUAL(static_cast<int>(Sen68Driver::CleanResult::Failed), static_cast<int>(d.takeCleanResult()));
  bus.device(Sen68Driver::kAddr).present = true;
  run(d, t, t + 10000);  // 초기화 순서가 측정을 다시 시작
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL(2, bus.device(Sen68Driver::kAddr).countCommand(0x0021));
}

void test_hub_fan_cleaning() {
  FakeI2c bus;
  fakeSen68(bus);
  HubConfig cfg;
  cfg.fan_clean_days = 1;
  cfg.fan_clean.last_epoch = 1700000000u;
  cfg.fan_clean.since_s = 86400 - 20;  // 20초 뒤 세정
  SensorHub hub(bus, nullptr, cfg);
  g_changes.clear();
  hub.setStateListener(onChange, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 15000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(0, bus.device(Sen68Driver::kAddr).countCommand(0x5607));
  FanCleanRecord saved;
  for (; t < 40000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x5607));
  FanCleanInfo f = hub.fanClean();
  TEST_ASSERT_FALSE(f.running);
  TEST_ASSERT_EQUAL_UINT32(1, f.done);
  TEST_ASSERT_EQUAL(1, f.days);
  TEST_ASSERT_EQUAL_UINT32(0, f.last_epoch);  // 시각 모름
  TEST_ASSERT_TRUE(f.since_s < 30);
  TEST_ASSERT_TRUE(hub.takeFanCleanSave(&saved));
  TEST_ASSERT_EQUAL_UINT32(0, saved.last_epoch);
  TEST_ASSERT_FALSE(hub.takeFanCleanSave(&saved));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.readings().state[kSen68]));
  bool to_warm = false;
  for (size_t i = 0; i < g_changes.size(); ++i)
    to_warm |= g_changes[i].id == kSen68 && g_changes[i].from == State::Ok && g_changes[i].to == State::Warmup;
  TEST_ASSERT_TRUE(to_warm);
  // 허브 시각을 받으면 일시를 거꾸로 채움
  hub.setClock(1800000000u, t);
  const uint32_t since = hub.fanClean().since_s;
  TEST_ASSERT_EQUAL_UINT32(1800000000u - since, hub.fanClean().last_epoch);
  TEST_ASSERT_TRUE(hub.takeFanCleanSave(&saved));
  TEST_ASSERT_EQUAL_UINT32(1800000000u - since, saved.last_epoch);
  // 다음 주기 전에는 다시 안 함
  for (; t < 70000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x5607));
}
