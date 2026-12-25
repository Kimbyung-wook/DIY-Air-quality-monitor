#include "beat_dots.h"

namespace screen {
namespace {

struct Spot {
  int16_t x, y;
  uint8_t r;
  int8_t sensor;
  uint16_t bg;
  ui::Beat last;
};
constexpr int kMaxSpots = 12;  // 메인 전체 10칸, 센서 값 화면 머리줄 4 + 붙은 머리줄 1
Spot g_spots[kMaxSpots];
int g_n = 0;
int g_clip0 = 0, g_clip1 = kHeight;

uint8_t to332(uint16_t c) {
  return static_cast<uint8_t>(((c >> 13) << 5) | (((c >> 8) & 7) << 2) | ((c >> 3) & 3));
}

template <typename Gfx>
void paint(Gfx& g, int x, int y, int r, uint16_t bg, ui::Beat b, bool depth8) {
  auto fill = [&](int rr, uint16_t col) {
    if (depth8) g.fillCircle(x, y, rr, to332(col));
    else g.fillCircle(x, y, rr, col);
  };
  fill(r, bg);
  switch (b) {
    case ui::Beat::Never:
      if (depth8) g.drawCircle(x, y, r, to332(kFaint));
      else g.drawCircle(x, y, r, kFaint);
      break;
    case ui::Beat::Idle: fill(r, kBeatIdle); break;
    case ui::Beat::Flash: fill(r, kOk); break;
    case ui::Beat::Stale: fill(r, kDanger); break;
  }
}

}  // namespace

ui::Beat beatOf(const BeatView& v, int sensor) {
  if (v.updated_ms == nullptr || sensor < 0 || sensor >= ui::kSensorCount) return ui::Beat::Never;
  const bool sen = sensor == ui::kSen68;
  return ui::beatState(v.updated_ms[sensor], v.now_ms, ui::beatPeriodMs(sensor, v.scd41_low_power), sen && v.sen68_held,
                       sen ? v.sen68_held_end_ms : 0);
}

void beatDot(lgfx::LGFX_Sprite& c, const BeatView& v, int x, int y, int r, uint16_t bg, int sensor) {
  if (v.updated_ms == nullptr || sensor < 0) return;
  const ui::Beat b = beatOf(v, sensor);
  paint(c, x, y, r, bg, b, false);  // 버퍼에는 RGB565로 (8비트 버퍼면 LovyanGFX가 바꿈)
  if (y - r < g_clip0 || y + r >= g_clip1 || g_n >= kMaxSpots) return;  // 반쯤 가려진 점은 안 적음
  g_spots[g_n++] = {static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<uint8_t>(r), static_cast<int8_t>(sensor), bg, b};
}

void beatReset() {
  g_n = 0;
  g_clip0 = 0;
  g_clip1 = kHeight;
}

void beatClip(int y0, int y1) {
  g_clip0 = y0;
  g_clip1 = y1;
}

void beatForgetRows(int y0, int y1) {
  int k = 0;
  for (int i = 0; i < g_n; ++i)
    if (g_spots[i].y < y0 || g_spots[i].y >= y1) g_spots[k++] = g_spots[i];
  g_n = k;
}

void beatRefresh(lgfx::LovyanGFX& dst, const BeatView& v, bool depth8) {
  bool started = false;
  for (int i = 0; i < g_n; ++i) {
    Spot& s = g_spots[i];
    const ui::Beat b = beatOf(v, s.sensor);
    if (b == s.last) continue;
    if (!started) {
      dst.startWrite();
      started = true;
    }
    paint(dst, s.x, s.y, s.r, s.bg, b, depth8);
    s.last = b;
  }
  if (started) dst.endWrite();
}

}  // namespace screen
