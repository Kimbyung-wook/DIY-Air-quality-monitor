// 신호 칸·부분 갱신, 값 무시, 전압 그래프 표시
#include "render_test_util.h"

// 전체 그리기: 상태마다 칸 색·모양
void test_full_draw_colors() {
  for (const Screen& s : beatScreens()) {
      Device d(s.settings);
      openScreen(d, s);
      for (Beat b : kBeats) {
        d.drawFull(all(b));
        // 온습도 칸은 SHT45가 없으면 다른 출처를 따름: 모두 같은 상태라 모양은 같음
        checkCells(d.pixels(), s, all(b), "full");
      }
    }
}

// 상태 a로 전체 그리기 → 상태 b로 부분 갱신: 칸 색·모양이 전체 그리기와 같고(이전 모양 안 남음), 칸 밖은 그대로
void test_partial_refresh_matches_full_draw() {
  for (const Screen& s : beatScreens()) {
      Device d(s.settings);
      openScreen(d, s);
      std::vector<uint16_t> full[6];
      for (int b = 0; b < 6; ++b) {
        d.drawFull(all(kBeats[b]));
        full[b] = d.pixels();
      }
      for (int a = 0; a < 6; ++a)
        for (int b = 0; b < 6; ++b) {
          if (a == b) continue;
          d.drawFull(all(kBeats[a]));
          d.refresh(all(kBeats[b]));
          const std::vector<uint16_t> p = d.pixels();
          char path[40];
          snprintf(path, sizeof path, "refresh %s->", kBeatNames[a]);
          checkCells(p, s, all(kBeats[b]), path);
          std::vector<bool> in(W * H, false);
          for (const Cell& c : s.cells)
            for (int y = c.y - c.r; y <= c.y + c.r; ++y)
              for (int x = c.x - c.r; x <= c.x + c.r; ++x) in[y * W + x] = true;
          for (int i = 0; i < W * H; ++i) {
            // 센서 값 화면은 아래 머리줄도 보일 수 있어, 칸 밖에서 바뀐 점은 새 전체 그리기와 같으면 됨
            const bool ok = in[i] ? p[i] == full[b][i] : (p[i] == full[a][i] || p[i] == full[b][i]);
            if (ok) continue;
            char msg[160];
            snprintf(msg, sizeof msg, "%s %s->%s pixel (%d,%d): refresh 0x%04X, full draw 0x%04X", s.name, kBeatNames[a],
                     kBeatNames[b], i % W, i / W, p[i], full[b][i]);
            TEST_FAIL_MESSAGE(msg);
          }
        }
    }
}

// 센서 값 화면을 어디까지 스크롤해도: 부분 갱신이 바꾼 점은 모두 새 전체 그리기와 같음 (머리줄에 덮인 칸·잘린 칸에 안 그림)
void test_sensors_scroll_refresh() {
  Device d;
  d.open(ui::MenuItem::Sensors);
  int last = -1, steps = 0;
  while (d.menu.scroll() != last) {
    last = d.menu.scroll();
    d.drawFull(all(Beat::Missing));
    const std::vector<uint16_t> full = d.pixels();
    d.drawFull(all(Beat::Flash));
    const std::vector<uint16_t> before = d.pixels();
    d.refresh(all(Beat::Missing));
    const std::vector<uint16_t> p = d.pixels();
    int changed = 0;
    for (int i = 0; i < W * H; ++i) {
      if (p[i] == before[i]) continue;
      ++changed;
      if (p[i] == full[i]) continue;
      char msg[120];
      snprintf(msg, sizeof msg, "scroll %d pixel (%d,%d): refresh 0x%04X, full draw 0x%04X", last, i % W, i / W, p[i], full[i]);
      TEST_FAIL_MESSAGE(msg);
    }
    if (last == 0) TEST_ASSERT_GREATER_THAN(20, changed);
    d.event(touch::EventType::Drag, 120, 200, -5);
    ++steps;
  }
  TEST_ASSERT_GREATER_THAN(20, steps);
}

// 센서마다 상태가 달라도 자기 센서 칸만 바뀜 (SCD41만 없음)
void test_only_changed_sensor_is_redrawn() {
  for (const Screen& s : beatScreens()) {
    Device d(s.settings);
    openScreen(d, s);
    States st = all(Beat::Idle);
    d.drawFull(st);
    st.b[ui::kScd41] = Beat::Missing;
    st.b[ui::kSen68] = Beat::Flash;
    d.refresh(st);
    checkCells(d.pixels(), s, st, "mixed");
  }
}

// 센서 값 무시 (사용자 2026-12-27): 없음·오류여도 점은 회색, 부분 갱신으로도 안 바뀜, 화면에 붉은색 없음
void test_ignored_sensors_are_gray() {
  const uint16_t red = onLcd(screen::kDanger);
  for (Screen s : beatScreens()) {
    s.settings.ignore_mask = ui::kIgnoreAll;
    Device d(s.settings);
    openScreen(d, s);
    for (Beat b : {Beat::Missing, Beat::Fault, Beat::WarmFlash, Beat::Flash}) {
      d.drawFull(all(b));
      const auto p = d.pixels();
      checkCells(p, s, all(Beat::Idle), "ignored");
      // I2C 화면의 스캔 응답("응답 없음")은 통신 점검이라 그대로 붉음
      if (s.page != ui::Page::I2cScan) TEST_ASSERT_TRUE_MESSAGE(std::find(p.begin(), p.end(), red) == p.end(), s.name);
      d.refresh(all(Beat::Missing));
      TEST_ASSERT_TRUE_MESSAGE(p == d.pixels(), s.name);
    }
  }
}

// 떠 있는 전압 핀 값이 무시 상태에서 화면 어디에도 안 보임: 값이 달라도 모든 화면이 같은 그림. '사용'이면 달라짐
void test_ignored_voltage_never_shows() {
  const ui::MenuItem items[] = {ui::MenuItem::Sensors, ui::MenuItem::Info, ui::MenuItem::TempSource, ui::MenuItem::IgnoreValues,
                                ui::MenuItem::I2cScan, ui::MenuItem::kCount};
  for (ui::MenuItem it : items)
    for (uint8_t mask : {static_cast<uint8_t>(ui::kIgnoreDefault), static_cast<uint8_t>(0)}) {
      std::vector<uint16_t> p[2];
      for (int k = 0; k < 2; ++k) {
        ui::Settings st;
        st.ignore_mask = mask;
        Device d(st);
        if (k) { d.v5 = 2.61f; d.v33 = 4.4f; }  // 유효 범위 안, 경고 기준 밖
        if (it != ui::MenuItem::kCount) d.open(it);
        if (it == ui::MenuItem::Sensors) d.event(touch::EventType::Drag, 120, 200, -1000);
        d.drawFull(all(Beat::Idle));
        p[k] = d.pixels();
      }
      const bool shows = mask == 0 && (it == ui::MenuItem::Sensors || it == ui::MenuItem::Info || it == ui::MenuItem::kCount);
      TEST_ASSERT_EQUAL_MESSAGE(shows, p[0] != p[1], ui::menuLabel(it));
    }
}

// 전압 줄 누름 자리 = 그린 자리: 누르는 중 색이 그 줄 안에서만 바뀜
void test_voltage_row_press_matches_drawing() {
  for (int ch = 0; ch < 2; ++ch) {
    Device d;
    d.open(ui::MenuItem::Sensors);
    d.event(touch::EventType::Drag, 120, 200, -2000);
    d.drawFull(all(Beat::Idle));
    const auto a = d.pixels();
    const ui::Rect r = d.voltRowOnScreen(ch);
    d.touch_view.down = true;
    d.touch_view.x = 120;
    d.touch_view.y = r.y + r.h / 2;
    d.drawFull(all(Beat::Idle));
    const auto b = d.pixels();
    int y0 = H, y1 = -1;
    for (int i = 0; i < W * H; ++i)
      if (a[i] != b[i]) { y0 = std::min(y0, i / W); y1 = std::max(y1, i / W); }
    TEST_ASSERT_EQUAL(r.y, y0);
    TEST_ASSERT_EQUAL(r.y + r.h - 2, y1);  // 맨 아래는 줄 사이 선
  }
}

// 무시로 두어도 그래프에 값·선이 나오고, 기준 밑이면 '사용'일 때만 숫자가 주황
void test_voltage_graph_shows_when_ignored() {
  const uint16_t warn = onLcd(screen::kWarn), avg = onLcd(screen::kAvg);
  for (int used = 0; used < 2; ++used) {
    ui::Settings st;
    st.ignore_mask = used ? 0 : ui::kIgnoreDefault;
    Device d(st);
    d.fillVolts(70, 4540);
    d.openVolt(0);
    d.drawFull(all(Beat::Idle));
    const auto p = d.pixels();
    TEST_ASSERT_TRUE(std::count(p.begin(), p.end(), avg) > 100);
    // 숫자 줄 (y 47~60)
    TEST_ASSERT_EQUAL(used == 1, std::find(p.begin() + 47 * W, p.begin() + 60 * W, warn) != p.begin() + 60 * W);
  }
}
