#include "beat_dots.h"

namespace screen {
namespace {

struct Spot {
  int16_t x, y;
  uint8_t r;
  int8_t sensor;
  Ink bg;
  ui::Beat last;
};
constexpr int kMaxSpots = 12;  // 메인 전체 10칸, 센서 값 화면 머리줄 4 + 붙은 머리줄 1, I2C 스캔 3
Spot g_spots[kMaxSpots];
int g_n = 0;
int g_clip0 = 0, g_clip1 = kHeight;

// col: 팔레트 번호(Ink) → 그릴 곳의 색. 버퍼는 번호 그대로, LCD는 lcd565 (uint16_t = RGB565).
// 색의 자료형이 곧 형식이라 (LovyanGFX는 uint8_t = 332, uint16_t = 565, uint32_t = 888) LCD에 번호를 주면 엉뚱한 색 (abe1bef)
template <typename Gfx, typename Col>
void paint(Gfx& g, int x, int y, int r, Ink bg, ui::Beat b, Col col) {
  // 칸 (2r+1)² 전체를 지움 (X 끝은 원 밖 모서리까지 감)
  g.fillRect(x - r, y - r, 2 * r + 1, 2 * r + 1, col(bg));
  switch (b) {
    case ui::Beat::Idle: g.fillCircle(x, y, r, col(kBeatIdle)); break;
    case ui::Beat::Flash: g.fillCircle(x, y, r, col(kOk)); break;
    case ui::Beat::Warm:
    case ui::Beat::WarmFlash: {
      // 속이 빈 파란 테두리 원 2px (예열·준비 중), 방금 새 값이면 밝게
      const auto c = col(b == ui::Beat::WarmFlash ? kAccent : kBeatWarm);
      g.drawCircle(x, y, r, c);
      g.drawCircle(x, y, r - 1, c);
      break;
    }
    case ui::Beat::Missing: {
      // 붉은 X (없음): 대각선 두 줄, 각각 2px 두께 (작아도 X로 읽히게), 칸 밖으로 안 나감
      const auto c = col(kDanger);
      g.drawLine(x - r, y - r, x + r, y + r, c);
      g.drawLine(x - r + 1, y - r, x + r, y + r - 1, c);
      g.drawLine(x - r, y + r, x + r, y - r, c);
      g.drawLine(x - r + 1, y + r, x + r, y - r + 1, c);
      break;
    }
    case ui::Beat::Fault: {
      // 붉은 ! (오류·값 멈춤): 2px 세로 막대 + 한 칸 띄고 2×2 점. X와 같은 칸
      const auto c = col(kDanger);
      g.fillRect(x - 1, y - r, 2, 2 * r - 2, c);
      g.fillRect(x - 1, y + r - 1, 2, 2, c);
      break;
    }
  }
}

Ink asIs(Ink i) { return i; }

}  // namespace

ui::Beat beatOf(const BeatView& v, int sensor) {
  if (v.updated_ms == nullptr || sensor < 0 || sensor >= ui::kSensorCount) return ui::Beat::Idle;
  if ((v.ignored >> sensor) & 1u) return ui::Beat::Idle;
  ui::BeatIn in;
  in.updated_ms = v.updated_ms[sensor];
  in.state = v.state[sensor];
  in.settled = v.settled;
  in.held = v.held[sensor];
  in.held_end_ms = v.held_end_ms[sensor];
  return ui::beatJudge(in, v.now_ms, ui::beatPeriodMs(sensor, v.scd41_low_power, v.sht45_period_ms));
}

void beatDot(lgfx::LGFX_Sprite& c, const BeatView& v, int x, int y, int r, Ink bg, int sensor) {
  if (v.updated_ms == nullptr || sensor < 0) return;
  const ui::Beat b = beatOf(v, sensor);
  paint(c, x, y, r, bg, b, asIs);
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

void beatRefresh(lgfx::LovyanGFX& dst, const BeatView& v) {
  bool started = false;
  for (int i = 0; i < g_n; ++i) {
    Spot& s = g_spots[i];
    const ui::Beat b = beatOf(v, s.sensor);
    if (b == s.last) continue;
    if (!started) {
      dst.startWrite();
      started = true;
    }
    paint(dst, s.x, s.y, s.r, s.bg, b, lcd565);
    s.last = b;
  }
  if (started) dst.endWrite();
}

}  // namespace screen
