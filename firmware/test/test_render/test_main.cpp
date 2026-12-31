// 실제 펌웨어 그리기 코드(src/display)를 PC에서 그려 검사하고 PNG로 저장: pio test -e render
//
//  - '버퍼' = 기기와 같은 240×320 4비트 16색 팔레트 스프라이트 (screen::createCanvas), 'LCD' = 240×320 16비트 스프라이트 (패널 메모리 흉내)
//  - 그리는 순서는 main.cpp updateScreen과 같음: drawPage(버퍼) → LCD로 전송 → 상태 바뀜 → beatRefresh(LCD에 바로)
//  - 바로 그리는 길은 전체 그리기와 색 형식이 달라 따로 틀릴 수 있음 (abe1bef: 붉은 X가 초록, 3d5f682에서 고침)
//  - 그림: .pio/render/<이름>.png (LCD에 보이는 색, 2배), 한 장 모음 .pio/render/all.png
//  - 패널 자체 설정(반전·BGR·회전, lgfx_config.h)과 센서·통신은 여기서 안 봄. 센서 값은 render_test_util.h makeScene의 가짜 값
#include "render_test_util.h"
// (Unity가 실패 문구의 UTF-8을 이스케이프하므로 문구는 ASCII)

uint32_t stub_ms = 1000000;  // 지금 시각 (millis)
SPIClass SPI;

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_flip_touch_uses_same_calibration);
  RUN_TEST(test_palette_fits_16);
  RUN_TEST(test_pure_rgb_only_on_panel_confirm);
  RUN_TEST(test_full_draw_colors);
  RUN_TEST(test_partial_refresh_matches_full_draw);
  RUN_TEST(test_sensors_scroll_refresh);
  RUN_TEST(test_only_changed_sensor_is_redrawn);
  RUN_TEST(test_i2c_rows_fit);
  RUN_TEST(test_ignored_sensors_are_gray);
  RUN_TEST(test_ignored_voltage_never_shows);
  RUN_TEST(test_voltage_row_press_matches_drawing);
  RUN_TEST(test_voltage_graph_shows_when_ignored);
  RUN_TEST(test_revert_notice_overlay);
  RUN_TEST(test_save_png);
  return UNITY_END();
}
