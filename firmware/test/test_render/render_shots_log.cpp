// 그림 저장: 시각 설정·점검 기록·기록 보기
#include "render_shots.h"

namespace {

enum { kKnown, kUnknown };
using ui::LogState;

void logScene(Device& d, int time, LogState st, uint32_t records, bool fs_ok) {
  d.makeScene(kNormal);
  d.snap.log_state = st;
  d.snap.log_session = 3;
  d.snap.log_fs_ok = fs_ok;
  d.snap.log_records = records;
  d.snap.log_bytes = records * 32;
  d.snap.log_run_s = records ? 3 * 3600 + 12 * 60 : 0;
  d.snap.log_started_epoch = time == kKnown && records ? d.snap.epoch - d.snap.log_run_s : 0;
  if (time == kUnknown) {
    d.snap.epoch = 0;
    d.snap.time_synced = d.snap.time_from_hub = false;
    d.snap.log_last_epoch = 1798160000 - 86400;
  }
  d.menu.setDeviceStatus(d.snap, d.info.tz_offset_min);
}

}  // namespace

void saveLogPages() {
  // 시각 설정·점검 기록·기록 보기 (사용자 2026-12-26). 그림 이름 = 화면_상태
  const auto logShot = [&](const char* name, ui::MenuItem item, int time, LogState st, uint32_t records, bool fs_ok) {
    Device d;
    logScene(d, time, st, records, fs_ok);
    if (item == ui::MenuItem::kCount) {  // 메뉴: 시각 줄은 일반 끝, 점검 기록 줄은 개발자
      d.openMenu(time == kKnown);
      d.event(touch::EventType::Drag, 120, 200, -1000);
    }
    else d.open(item);
    d.drawSnap();
    shot(d, name);
  };
  logShot("clock", ui::MenuItem::Clock, kKnown, LogState::Off, 0, true);
  logShot("clock_unknown", ui::MenuItem::Clock, kUnknown, LogState::Off, 0, true);
  logShot("log_off", ui::MenuItem::EventLog, kKnown, LogState::Off, 1284, true);
  logShot("log_off_empty", ui::MenuItem::EventLog, kKnown, LogState::Off, 0, true);
  logShot("log_running", ui::MenuItem::EventLog, kKnown, LogState::Running, 1284, true);
  logShot("log_paused", ui::MenuItem::EventLog, kKnown, LogState::Paused, 1284, true);
  logShot("log_running_time_unknown", ui::MenuItem::EventLog, kUnknown, LogState::Running, 7, true);
  logShot("log_no_storage", ui::MenuItem::EventLog, kKnown, LogState::Off, 0, false);
  logShot("menu_dev_log_running", ui::MenuItem::kCount, kKnown, LogState::Running, 1284, true);
  logShot("menu_dev_log_paused", ui::MenuItem::kCount, kKnown, LogState::Paused, 1284, true);
  logShot("menu_end_time_unknown", ui::MenuItem::kCount, kUnknown, LogState::Off, 0, true);
}

void saveLogViews() {
  // 기록 보기: 짧은 가짜 기록 (오래된 것부터). 필터는 여기서 흉내 (실제 분류는 lib/evlog)
  using K = ui::LogKind;
  struct Ev { K kind; uint8_t arg; uint32_t data; uint16_t session, count; uint32_t at; ui::LogFilter group; };
  const ui::LogFilter gS = ui::LogFilter::Sensor, gI = ui::LogFilter::I2c, gD = ui::LogFilter::Device;
  const Ev evs[] = {{K::Start, 0, 0, 2, 1, 0, gD}, {K::Wifi, 1, static_cast<uint32_t>(-58), 2, 1, 6, gD}, {K::Line, 0, 1, 2, 1, 400, gI},
                    {K::Recover, 2, 1 + 2 + 16, 2, 3, 402, gI}, {K::Stop, 0, 0, 2, 1, 900, gD}, {K::Start, 0, 0, 3, 1, 5000, gD},
                    {K::Err, ui::kScd41, 0, 3, 12, 5210, gS}, {K::Scan, 5, 3, 3, 4, 5211, gI}, {K::Mode, 1, 500, 3, 1, 5211, gI},
                    {K::State, ui::kScd41, 3, 3, 1, 5230, gS}, {K::Line, 0, 1, 3, 1, 5241, gI}, {K::Recover, 2, 1, 3, 65535, 5242, gI},
                    {K::Line, 0, 0, 3, 1, 5260, gI}, {K::Restart, ui::kScd41, 0, 3, 1, 5262, gS}, {K::Boot, 9, 57, 3, 1, 6000, gD},
                    {K::Clock, 0, 0, 3, 1, 6012, gD}, {K::Heap, 0, 83000, 3, 1, 6100, gD}};
  const auto viewShot = [&](const char* name, int time, int filter, bool oldest, bool empty, int drag) {
    Device d;
    logScene(d, time, LogState::Running, 1284, true);
    d.open(ui::MenuItem::EventLog);
    const auto tapRect = [&](ui::Rect r) { d.tap(r.x + r.w / 2, r.y + r.h / 2); };
    tapRect(L::kLogOpen);
    if (filter) tapRect(L::kLogFilterBtn[filter]);
    if (oldest) tapRect(L::kLogOldest);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::EventLogView);
    std::vector<ui::LogRow> all;
    uint32_t seq = 100;
    for (const Ev& e : evs) {
      ui::LogRow r;
      r.seq = seq++;
      r.kind = e.kind; r.arg = e.arg; r.data = e.data; r.session = e.session; r.count = e.count;
      r.boot = e.session == 2 ? 56 : 57;
      r.uptime_ms = e.at * 1000;
      r.epoch = time == kKnown ? 1798160000 - 7000 + e.at : 0;
      if (!empty && (filter == 0 || static_cast<int>(e.group) == filter)) all.push_back(r);
    }
    if (!oldest) std::reverse(all.begin(), all.end());
    ui::LogRows rows;
    const auto fill = [&] {
      rows.generation = d.menu.logRequest().generation;
      rows.offset = d.menu.logRequest().offset;
      rows.total = static_cast<uint32_t>(all.size());
      rows.n = 0;
      for (size_t i = rows.offset; i < all.size() && rows.n < ui::kLogRowsMax; ++i) rows.rows[rows.n++] = all[i];
      d.menu.setLogRows(rows);
    };
    fill();
    if (drag) d.event(touch::EventType::Drag, 120, 200, -drag);
    if (d.menu.logRowsWanted(rows)) fill();
    d.log_rows = &rows;
    d.drawSnap();
    d.log_rows = nullptr;
    shot(d, name);
  };
  viewShot("logview_all_newest", kKnown, 0, false, false, 0);
  viewShot("logview_all_scrolled", kKnown, 0, false, false, 250);
  viewShot("logview_all_oldest", kKnown, 0, true, false, 0);
  viewShot("logview_i2c_only", kKnown, 2, false, false, 0);
  viewShot("logview_sensor_only", kKnown, 1, false, false, 0);
  viewShot("logview_device_only", kKnown, 3, false, false, 0);
  viewShot("logview_none", kKnown, 1, false, true, 0);
  viewShot("logview_time_unknown", kUnknown, 0, false, false, 0);
}
