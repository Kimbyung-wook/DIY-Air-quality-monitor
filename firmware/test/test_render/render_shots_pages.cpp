// 그림 저장: 메뉴, 그래프, 설정·보정·센서 기능 화면
#include "render_shots.h"

void saveMenus() {
  {
    Device d;
    d.openMenu();
    d.drawFull(kNormal);
    shot(d, "menu");
    d.event(touch::EventType::Drag, 120, 200, -1000);
    d.drawFull(kNormal);
    shot(d, "menu_scrolled");
  }
  for (const bool dev : {false, true}) {  // 개발자 메뉴, 제목을 누르는 중 (사용자 2026-12-26)
    Device d;
    d.openMenu(dev);
    TEST_ASSERT_EQUAL(dev, d.menu.devMenu());
    d.drawFull(kNormal);
    const auto before = d.pixels();
    if (dev) shot(d, "menu_dev");
    d.touch_view.down = true;
    d.touch_view.x = L::kMenuTitle.x + 50;
    d.touch_view.y = 10;
    d.drawFull(kNormal);
    shot(d, dev ? "menu_dev_title_pressed" : "menu_title_pressed");
    TEST_ASSERT_TRUE(before != d.pixels());
  }
}

void saveVoltGraphs() {
  // 전압 그래프 (사용자 2026-12-27): 세 기간, 3.3V, 기준선이 범위 안, 과거, 값 없음, 기록 없음, 전압 줄 누르는 중
  {
    Device d;
    d.fillVolts(5000, 4710, false);
    d.openVolt(0);
    static const char* const names[] = {"volt_5v_1m", "volt_5v_10m", "volt_5v_1h"};
    for (int p = 0; p < 3; ++p) {
      const ui::Rect r = L::periodButton(p);
      d.tap(r.x + 10, r.y + 10);
      d.drawFull(kNormal);
      shot(d, names[p]);
    }
    d.tap(10, 30);
    d.event(touch::EventType::SwipeRight, 120, 200, 0);
    d.drawFull(kNormal);
    shot(d, "volt_5v_past");
    d.event(touch::EventType::SwipeUp, 120, 200, 0);
    d.drawFull(kNormal);
    shot(d, "volt_33_none");
  }
  {
    ui::Settings st;
    st.ignore_mask = 0;
    Device d(st);
    d.fillVolts(95, 4625);
    d.openVolt(0);
    d.drawFull(kNormal);
    shot(d, "volt_5v_low");
    d.event(touch::EventType::SwipeUp, 120, 200, 0);
    d.drawFull(kNormal);
    shot(d, "volt_33");
  }
  {
    Device d;
    d.openVolt(0);
    d.drawFull(kNormal);
    shot(d, "volt_empty");
    d.tap(L::kBack.x + 5, 10);
    const ui::Rect r = d.voltRowOnScreen(0);
    d.touch_view.down = true;
    d.touch_view.x = 120;
    d.touch_view.y = r.y + 10;
    d.drawFull(kNormal);
    shot(d, "sensors_volt_pressed");
  }
}

void saveItemPages() {
  for (const bool flip : {false, true}) {  // 메뉴 › 화면: 화면 돌리기 끔·켬 (사용자 2026-12-29)
    ui::Settings st;
    st.screen_flip = flip;
    Device d(st);
    d.open(ui::MenuItem::Display);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Display);
    d.drawFull(kNormal);
    shot(d, flip ? "display_flip_on" : "display");
  }
  // 항목 그래프 (평균선·띠·기준선), 경고 기준 목록·편집
  {
    Device d;
    d.makeScene(kNormal);
    float v[hist::kItems];
    for (int t = 0; t < 1500; ++t) {
      for (int i = 0; i < hist::kItems; ++i) {
        const float x = ui::itemValue(d.snap, i);
        v[i] = i == ui::kCo2 ? 760 + 260 * sinf(t / 140.0f) + 25 * sinf(t * 1.7f) : x;
      }
      d.history.add(v, 1000u * (t + 1), 1798160000u + t);
    }
    for (int p = 0; p < hist::kPeriodCount; ++p) d.menu.setGraphAvailable(p, static_cast<int>(d.history.size(p)), d.history.pushed(p));
    const ui::Rect r = L::tileRect(ui::kCo2);
    d.tap(r.x + 20, r.y + 20);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Graph);
    d.drawFull(kNormal);
    shot(d, "graph_co2");
  }
  {
    Device d;
    d.open(ui::MenuItem::Thresholds);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Thresholds);
    d.drawFull(kNormal);
    shot(d, "thresholds");
    d.tap(120, L::thresholdRow(2).y + 10);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::ThrEdit);
    d.drawFull(kNormal);
    shot(d, "thr_edit");
  }
  {
    Device d;  // 연결 끊김 빗금, 2초 버튼 진행 막대 (주황·파랑)
    d.makeScene(kNormal);
    d.snap.wifi_connected = d.snap.hub_online = false;
    d.drawSnap();
    shot(d, "main_link_down");
    d.open(ui::MenuItem::Token);
    d.touch_view.down = true;
    d.touch_view.hold = 0.6f;
    d.touch_view.x = L::kTokenRegen.x + 5;
    d.touch_view.y = L::kTokenRegen.y + 5;
    d.drawFull(kNormal);
    shot(d, "token_hold");
  }
}

void saveTuning() {
  // 측정 설정·화면 칩 (사용자 2026-12-27)
  {
    ui::Tuning tn;
    tn.sht45_period_s = 30;
    tn.v33_low_mv = 3300;
    for (int k = 0; k < 2; ++k) {
      Device d;
      if (k) d.menu.replaceTuning(tn);
      d.openMenu(true);
      d.drawFull(kNormal);
      if (k) shot(d, "menu_dev_tuning");
      const ui::Rect r = L::menuRow(static_cast<int>(ui::MenuItem::Tuning));
      d.tap(120, r.y + 14);
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Tuning);
      d.drawFull(kNormal);
      shot(d, k ? "tuning_changed" : "tuning");
      d.event(touch::EventType::Drag, 120, 200, -1000);
      d.drawFull(kNormal);
      shot(d, k ? "tuning_changed_end" : "tuning_end");
    }
    Device v;
    power::setLimits(4600, 3300, 3400);
    v.fillVolts(70);
    v.openVolt(1);
    v.drawFull(kNormal);
    shot(v, "volt_33_limits");
    power::setLimits(4600, 3200, 3400);
    Device p;
    p.openMenu(true);
    p.event(touch::EventType::Drag, 120, 200, -1000);
    p.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::PanelChip)).y + 14 - p.menu.scroll());
    TEST_ASSERT_TRUE(p.menu.page() == ui::Page::PanelChip);
    p.drawFull(kNormal);
    shot(p, "panel_chip");
    p.tap(L::panelButton(2).x + 5, L::panelButton(2).y + 5);
    p.drawFull(kNormal);
    shot(p, "panel_chip_changed");
    p.menu.setPanelLocked(true, true);
    p.drawFull(kNormal);
    shot(p, "panel_chip_locked");
    p.menu.setPanelConfirm(27);
    p.drawFull(kNormal);
    shot(p, "panel_confirm");
  }
}

void saveOffsets() {
  // 보정 (사용자 2026-12-27): 메뉴 줄, 목록(값 없음·있음·끝), 편집
  {
    ui::Offsets of;
    of.v[1] = -119;
    of.v[5] = -1.5f;
    for (int k = 0; k < 2; ++k) {
      Device d;
      if (k) d.menu.replaceOffsets(of);
      d.openMenu();
      d.event(touch::EventType::Drag, 120, 200, -1000);
      d.drawFull(kNormal);
      shot(d, k ? "menu_offsets" : "menu_offsets_none");
      const ui::Rect r = L::menuRow(static_cast<int>(ui::MenuItem::Offsets));
      d.tap(120, r.y + 14 - d.menu.scroll());
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Offsets);
      d.drawFull(kNormal);
      shot(d, k ? "offsets" : "offsets_none");
      d.event(touch::EventType::Drag, 120, 200, -1000);
      d.drawFull(kNormal);
      if (k) shot(d, "offsets_end");
    }
    static const char* const names[ui::kOffsetItems] = {"v5", "v33", "sht45_temp", "sht45_rh", "pm", "sen68_temp",
                                                        "sen68_rh", "hcho", "co2", "scd41_temp", "scd41_rh", "co"};
    for (int i = 0; i < ui::kOffsetItems; ++i) {
      Device d;
      d.menu.replaceOffsets(of);
      d.open(ui::MenuItem::Offsets);
      const ui::Rect r = L::offsetRow(i);
      if (r.y + r.h > H) d.event(touch::EventType::Drag, 120, 200, -1000);
      d.tap(120, r.y + 14 - d.menu.scroll());
      TEST_ASSERT_EQUAL(i, d.menu.offsetEditItem());
      d.drawFull(kNormal);
      shot(d, (std::string("offset_edit_") + names[i]).c_str());
      if (i != 5 && i != 0) continue;
      if (i == 0) d.offset_raw[0] = NAN;  // 값 없음, 끝 값
      for (int n = 0; n < 60; ++n) d.tap(L::kOffsetMinus.x + 5, L::kOffsetMinus.y + 5);
      if (i == 5) for (int n = 0; n < 60; ++n) d.tap(L::kOffsetMinus.x + 5, L::kOffsetMinus.y + 5);
      d.drawFull(kNormal);
      shot(d, i == 0 ? "offset_edit_no_value" : "offset_edit_limit");
    }
  }
}

void saveSensorPages() {
  {
    Device d;  // 맨 위: SEN68 PM·VOC·VOC 기준선 줄
    d.open(ui::MenuItem::Sensors);
    d.event(touch::EventType::Drag, 120, 200, 1000);
    d.drawFull(kNormal);
    shot(d, "sensors_top");
  }
  {
    Device d;
    d.open(ui::MenuItem::SensorFn);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::SensorFn);
    d.drawFull(kNormal);
    shot(d, "fn_list");
  }
  const char* const fn[ui::kFnRowCount] = {"fn_fan", "fn_reset", "fn_heat", "fn_test", "fn_interval", "fn_asc", "fn_factory"};
  for (int i = 0; i < ui::kFnRowCount; ++i) {
    Device d;
    d.open(ui::MenuItem::SensorFn);
    const ui::Rect r = L::fnRow(i);
    d.tap(120, r.y + r.h / 2);
    TEST_ASSERT_TRUE_MESSAGE(d.menu.page() == ui::fnPage(static_cast<ui::FnRow>(i)), fn[i]);
    d.drawFull(kNormal);
    shot(d, fn[i]);
  }
}
