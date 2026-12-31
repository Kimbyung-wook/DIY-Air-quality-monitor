// 그림 저장: 상태별 화면: 원격 제어, 스마트싱스 연결, 값 무시·원격 멈춤, I2C, 추정 시각, OTA
#include "render_shots.h"

void saveRemote() {
  // 원격 제어 (사용자 2026-12-27): 메뉴 줄 세 상태, 화면 세 상태
  for (int j = 0; j < 4; ++j) {
    const bool more = j == 3;  // 여섯 줄 모두
    const int k = more ? 2 : j;
    static const char* const names[] = {"deny", "allow", "active", "all"};
    Device d;
    d.menu.replaceRemoteAllowed(k > 0, true);
    if (k == 2) {
      ui::RemoteView v;
      v.n = 2;
      v.item[0] = ui::RemoteItem();
      v.item[0].name = "SEN68 멈춤";
      v.item[0].left_s = 125;
      v.item[1].name = "화면 켬";
      v.item[1].left_s = 40;
      if (more) {
        const uint32_t left[remote::kHoldCount] = {300, 299, 61, 60, 9, 1};
        v = bridge::remoteViewOf(0x3F, left, false);
      }
      d.menu.setRemote(v);
    }
    d.openMenu(true);
    d.event(touch::EventType::Drag, 120, 200, -1000);
    d.drawFull(kNormal);
    shot(d, (std::string("menu_dev_remote_") + names[j]).c_str());
    d.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::Remote)).y + 14 - d.menu.scroll());
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Remote);
    d.drawFull(kNormal);
    shot(d, (std::string("remote_") + names[j]).c_str());
  }
}

void saveStDirect() {
  // 스마트싱스 연결 방식 (사용자 2026-12-28): 메뉴 줄, 고르기, 직결 상태, 상태바 아이콘
  {
    using P = st_mode::Path;
    using D = st_mode::Direct;
    struct St { const char* name; uint8_t mode; bool hub, time, wifi; P path; D direct; uint32_t retry; bool on; };
    const St cases[] = {
        {"hub", ui::kStModeHub, true, true, true, P::Hub, D::Off, 0, true},
        {"auto_hub", ui::kStModeAuto, true, true, true, P::Hub, D::Off, 0, true},
        {"auto_hub_enroll", ui::kStModeAuto, true, true, true, P::Hub, D::NeedCred, 0, true},
        {"auto_paused", ui::kStModeAuto, true, true, true, P::Hub, D::Paused, 0, true},
        {"auto_direct", ui::kStModeAuto, false, true, true, P::Direct, D::Connected, 0, true},
        {"auto_wait", ui::kStModeAuto, false, true, true, P::None, D::Off, 0, true},
        {"auto_none", ui::kStModeAuto, false, true, true, P::None, D::NeedCred, 0, true},
        {"direct_ok", ui::kStModeDirect, false, true, true, P::Direct, D::Connected, 0, true},
        {"direct_wait", ui::kStModeDirect, false, true, true, P::None, D::Connecting, 0, true},
        {"direct_wait_est", ui::kStModeDirect, false, false, true, P::None, D::Connecting, 0, true},
        {"direct_error", ui::kStModeDirect, false, true, true, P::None, D::Error, 95, true},
        {"direct_deleted", ui::kStModeDirect, false, true, true, P::None, D::Error, 0, true},
        {"direct_memory", ui::kStModeDirect, false, true, true, P::None, D::NoMemory, 30, true},
        {"direct_wifi", ui::kStModeDirect, false, true, false, P::None, D::NoWifi, 0, true},
        {"direct_enroll", ui::kStModeDirect, false, true, true, P::None, D::NeedCred, 0, true},
        {"direct_off", ui::kStModeDirect, false, true, true, P::None, D::Disabled, 0, false},
        {"direct_off_open", ui::kStModeDirect, false, true, true, P::Direct, D::Connected, 0, true},
        {"auto_off", ui::kStModeAuto, true, true, true, P::Hub, D::Disabled, 0, false},
        {"direct_time", ui::kStModeDirect, false, true, true, P::None, D::Error, 0, true},
    };
    stub_ms += ui::kHubWaitMs * 2;  // 허브 "켜짐"(기다림)이 아니게
    for (const St& k : cases) {
      ui::Settings st;
      st.st_mode = k.mode;
      st.st_direct_enabled = k.on;
      Device d(st);
      st_mode::Status v;
      v.mode = k.mode;
      v.path = k.path;
      v.direct = k.direct;
      v.retry_in_s = k.retry;
      v.time_error = std::string(k.name) == "direct_time";  // 서버가 시각으로 거절
      TEST_ASSERT_TRUE(d.menu.setStDirect(true, v));
      const auto draw = [&](const std::string& name) {
        d.makeScene(kNormal);
        d.snap.hub_online = k.hub;
        d.snap.wifi_connected = k.wifi;
        d.snap.time_synced = k.time;
        d.snap.time_estimated = !k.time;
        d.drawSnap();
        shot(d, name.c_str());
      };
      const std::string n = k.name;
      draw("st_main_" + n);
      d.openMenu();
      draw("st_menu_" + n);
      d.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::Token)).y + 14);
      TEST_ASSERT_TRUE(d.menu.page() == (k.mode == ui::kStModeDirect ? ui::Page::StDirect : ui::Page::Token));
      if (n == "direct_off_open") {  // 연결된 채 끔
        d.tap(L::kStToggle.x + 10, L::kStToggle.y + 10);
        v.path = P::None;
        v.direct = D::Disabled;
        d.menu.setStDirect(true, v);
      }
      draw("st_page_" + n);
      d.tap(5, 10);
      d.tap(L::kMenuTitle.x + 50, 10);
      draw("st_dev_" + n);
      d.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::StMode), true).y + 14);
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::StMode);
      draw("st_mode_" + n);
      d.tap(5, 10);
      d.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::ApiToken), true).y + 14);
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::ApiToken);
      if (k.mode == ui::kStModeHub) draw("st_token");
    }
  }
}

void saveIgnored() {
  // 센서 값 무시 (사용자 2026-12-27): 기본, SCD41·ZE07도 무시 (SCD41 없음·ZE07 오류인데 붉은 표시 없음)
  {
    Device d;
    d.open(ui::MenuItem::IgnoreValues);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::IgnoreValues);
    d.drawFull(kNormal);
    shot(d, "ignore_default");
    const ui::Rect r = L::ignoreRow(3);
    d.tap(120, r.y + 14);
    d.drawFull(kNormal);
    shot(d, "ignore_scd41");
  }
  {
    const States bad{{Beat::Flash, Beat::Missing, Beat::Idle, Beat::Fault}};
    ui::Settings st;
    st.ignore_mask = ui::kIgnoreDefault | ui::kIgnoreScd41 | ui::kIgnoreZe07;
    for (int k = 0; k < 6; ++k) {
      static const char* const names[] = {"main_ignored", "main_select_ignored", "sensors_ignored", "sensors_ignored_end", "i2c_ignored",
                                          "info_ignored"};
      st.main_layout = k == 1 ? ui::kLayoutSelect : ui::kLayoutAll;
      Device d(st);
      if (k == 2 || k == 3) d.open(ui::MenuItem::Sensors);
      if (k == 4) d.open(ui::MenuItem::I2cScan);
      if (k == 5) d.open(ui::MenuItem::Info);
      if (k == 2) d.event(touch::EventType::Drag, 120, 200, -200);
      if (k == 3) d.event(touch::EventType::Drag, 120, 200, -1000);
      d.drawFull(bad);
      shot(d, names[k]);
    }
  }
  // 원격으로 멈춘 센서 (사용자 2026-12-27): 없음·오류 상태여도 회색, "원격 멈춤"
  for (int k = 0; k < 4; ++k) {
    static const char* const names[] = {"main_remote_stop", "sensors_remote_stop", "sensors_remote_stop_end", "i2c_remote_stop"};
    const States bad{{Beat::Fault, Beat::Missing, Beat::Fault, Beat::Flash}};
    Device d;
    for (int i : {ui::kSen68, ui::kScd41, ui::kSht45}) d.remote_stop[i] = true;
    if (k == 1 || k == 2) d.open(ui::MenuItem::Sensors);
    if (k == 2) d.event(touch::EventType::Drag, 120, 200, -1000);
    if (k == 3) d.open(ui::MenuItem::I2cScan);
    d.drawFull(bad);
    shot(d, names[k]);
    for (int i : {ui::kSen68, ui::kScd41, ui::kSht45}) {
      const Beat b = screen::beatOf(d.beat(), i);
      TEST_ASSERT_TRUE(b == Beat::Idle || b == Beat::Flash);
    }
  }
}

void saveI2c() {
  // I2C 상태/설정 (사용자 2026-12-26): 속도 세 가지, 가장 긴 경우 (복구·선 이상·예상 밖 주소·오류 종류)와 겹치지 않는지
  for (uint8_t k : {25, 50, 100}) {
    ui::Settings st;
    st.i2c_khz = k;
    Device d(st);
    d.open(ui::MenuItem::I2cScan);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::I2cScan);
    d.makeScene(kNormal);
    d.i2c.khz = k;
    d.drawSnap();
    shot(d, (std::string("i2c_speed_") + std::to_string(k)).c_str());
  }
  {
    ui::Settings st;
    st.i2c_khz = 25;
    Device d(st);
    d.open(ui::MenuItem::I2cScan);
    d.makeScene(kCrc);
    d.i2c.khz = 25;
    d.i2c.recoveries = 123;
    d.i2c.sda = sensors::LineState::Floating;
    d.i2c.scl = sensors::LineState::Stuck;
    d.i2c.dev[1].found = false;
    d.i2c.dev[2].serial[0] = '\0';  // 시리얼 못 읽음 (세 센서 같은 문구)
    d.i2c.extra[0] = 0x3C;
    d.i2c.extra[1] = 0x50;
    d.i2c.extra[2] = 0x77;
    d.i2c.n_extra = 3;
    d.i2c.scans = 12;
    d.drawSnap();
    shot(d, "i2c_speed_fault");
  }
  {
    Device d;  // SCD41 자리에 다른 변종 (센서가 SCD40이라고 알림) → 붉은 "SCD40 감지, 시리얼 …"
    d.open(ui::MenuItem::I2cScan);
    d.makeScene(kNormal);
    snprintf(d.i2c.dev[1].model, sizeof d.i2c.dev[1].model, "SCD40");
    d.drawSnap();
    shot(d, "i2c_variant");
  }
}

void saveTimeEstimate() {
  // 추정 시각 (사용자 2026-12-26): 전원 켤 때 저장된 마지막 시각. 메인 시계 흐리게, 메뉴 "~26.12.26/…" 더 흐리게,
  // 시각 설정 "추정 (꺼져 있던 시간만큼 늦음)", 기기 정보 "~14:05 (UTC+9)" + "추정"
  {
    auto estimate = [](Device& d) {
      d.makeScene(kNormal);
      d.snap.time_synced = false;
      d.snap.time_estimated = true;
      d.snap.time_from_hub = false;
      d.drawSnap();
    };
    {
      Device d;
      estimate(d);
      shot(d, "time_est_main");
    }
    {
      Device d;
      d.openMenu();
      d.event(touch::EventType::Drag, 120, 200, -1000);
      estimate(d);
      shot(d, "time_est_menu");
    }
    {
      Device d;
      estimate(d);  // 들어갈 때 처음 값 = 추정 시각
      d.open(ui::MenuItem::Clock);
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Clock);
      estimate(d);
      shot(d, "time_est_clock");
    }
    {
      Device d;
      d.open(ui::MenuItem::Info);
      estimate(d);
      shot(d, "time_est_info");
    }
  }
}

void saveOta() {
  // OTA 안내 상자: LCD에 바로 그림 (버퍼 안 거침) → shot이 팔레트 색인지 확인
  {
    Device d;
    d.drawFull(kNormal);
    TEST_ASSERT_TRUE(screen::drawOtaBox(d.lcd, screen::OtaPhase::Start, 0));
    TEST_ASSERT_TRUE(screen::drawOtaBox(d.lcd, screen::OtaPhase::Progress, 40));
    shot(d, "ota_box_progress");
    TEST_ASSERT_EQUAL_HEX16(onLcd(screen::kAccent), d.lcd.readPixel(12, 150));  // 테두리
    TEST_ASSERT_TRUE(screen::drawOtaBox(d.lcd, screen::OtaPhase::Failed, 0, 3));
    shot(d, "ota_box_failed");
  }
  // OTA 자동 복구 (사용자 2026-12-28): 되돌림 안내 상자 (메인·메뉴 위), 기기 정보 "이전"·"되돌림" 줄
  {
    Device d;
    d.revert_notice = "0.4.2-1a2b";
    d.drawFull(kNormal);
    shot(d, "ota_revert_notice");
    d.openMenu();
    d.drawFull(kNormal);
    shot(d, "ota_revert_notice_menu");
  }
  for (const bool rev : {false, true}) {
    Device d;
    d.info.ota_previous = "0.4.1-3d5f";
    d.info.ota_reverted = rev ? "0.4.2-very-long-dev-name" : "";
    d.open(ui::MenuItem::Info);
    d.drawFull(kNormal);
    shot(d, rev ? "ota_info_reverted" : "ota_info_previous");
  }
}
