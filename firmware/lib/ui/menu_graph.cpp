// 메뉴 상태 머신: 메인 화면 누름, 그래프·전압 그래프의 기간 버튼·끌기·관성
#include "menu.h"

#include <math.h>

#include "menu_util.h"

namespace ui {

Action Menu::tapMain(int x, int y) {
  const int item = mainItemAt(settings_, x, y, mainPage());  // 지금 구성(전체/선택)·쪽의 타일·줄 (REQ-UI-41, B2)
  if (item >= 0) {
    graph_item_ = item;
    go(Page::Graph);
    return Action();
  }
  if (layout::kMenuButton.contains(x, y)) {
    go(Page::Menu);
    menu_dev_ = false;  // 메인에서 열면 늘 일반 메뉴, 맨 위부터
    menu_scroll_ = 0;
  } else if (layout::kWifiIconButton.contains(x, y) || layout::kHubIconButton.contains(x, y)) {
    // 상태바 아이콘 바로 가기 (REQ-UI-42, DEC-UI-33). 뒤로는 메인으로
    go(layout::kWifiIconButton.contains(x, y) ? Page::Wifi : (stMode() == kStModeDirect ? Page::StDirect : Page::Token));
    back_to_main_ = true;
  }
  return Action();
}

Action Menu::tapGraph(int x, int y) {
  for (int i = 0; i < kPeriodCount; ++i)
    if (layout::periodButton(i).contains(x, y)) {
      graph_period_ = i;
      graph_offset_ = 0;  // 기간 버튼 = '지금'으로 (같은 기간을 다시 눌러도)
    }
  return Action();
}

Action Menu::tapVoltageGraph(int x, int y) {
  for (int i = 0; i < kVoltPeriodCount; ++i)
    if (layout::periodButton(i).contains(x, y)) {
      volt_period_ = i;
      graph_offset_ = 0;
    }
  return Action();
}

int Menu::graphMaxOffset() const {
  const int extra = graph_avail_[slot()] - viewPoints();  // 한 화면을 넘는 점
  return extra > 0 ? extra : 0;  // 가장 오래된 점이 왼쪽 끝에 닿을 때까지 (DEC-UI-43)
}

// 가로로 끌면 손가락을 따라 점 단위로 시간 이동 (DEC-UI-43). 오른쪽으로 끌면 과거 (종이를 끌어 왼쪽 것을 보듯)
void Menu::onGraphDrag(const touch::Event& ev) {
  if (ev.first) {
    // 첫 Drag(움직임 20px 넘음)에서 방향을 정함. 이때까지 움직인 20px는 버림 (그래프가 갑자기 튀지 않게)
    const int ax = ev.dx < 0 ? -ev.dx : ev.dx, ay = ev.dy < 0 ? -ev.dy : ev.dy;
    drag_axis_ = ax >= ay ? kDragTime : kDragItem;
    drag_start_off_ = graph_offset_;
    drag_raw_px_ = drag_pos_px_ = drag_dir_ = 0;
    vel_n_ = 0;
    return;
  }
  if (drag_axis_ != kDragTime) return;  // 세로: 뗄 때 SwipeUp/Down으로 항목
  drag_raw_px_ += ev.dx;
  // 떨림 거르기: 같은 방향은 바로 따라가고, 거꾸로는 kGraphJitterPx를 넘어야 따라감
  const int d = drag_raw_px_ - drag_pos_px_;
  if (d > 0 && (drag_dir_ >= 0 || d > kGraphJitterPx)) {
    drag_pos_px_ = drag_raw_px_;
    drag_dir_ = 1;
  } else if (d < 0 && (drag_dir_ <= 0 || -d > kGraphJitterPx)) {
    drag_pos_px_ = drag_raw_px_;
    drag_dir_ = -1;
  }
  graph_offset_ = clampi(drag_start_off_ + dragPoints(drag_pos_px_), 0, graphMaxOffset());
  // 관성 속도용 기록 (B3)
  vel_t_[vel_n_ % kVelSamples] = now_ms_;
  vel_px_[vel_n_ % kVelSamples] = drag_pos_px_;
  ++vel_n_;
}

// px → 점: 점 간격 = 그래프 폭 / (한 화면 점 − 1). 반올림
int Menu::dragPoints(int px) const {
  const int span = viewPoints() - 1, w = layout::kGraphPlotW;
  const int num = px * span;
  return num >= 0 ? (num + w / 2) / w : -((-num + w / 2) / w);
}

// 떼기 직전 kGlideWindowMs 동안의 평균 속도로 관성 시작 (B3). 멈췄다 뗐거나 느리면 없음
void Menu::startGlide() {
  glide_v_ = 0.0f;
  const int n = vel_n_ < kVelSamples ? vel_n_ : kVelSamples;
  if (n < 2) return;
  const int last = (vel_n_ - 1) % kVelSamples;
  if (now_ms_ - vel_t_[last] > kGlideStillMs) return;
  int first = last;
  for (int i = 1; i < n; ++i) {
    const int j = (vel_n_ - 1 - i) % kVelSamples;
    if (vel_t_[last] - vel_t_[j] > kGlideWindowMs) break;
    first = j;
  }
  const uint32_t dt = vel_t_[last] - vel_t_[first];
  if (dt == 0) return;
  float v = static_cast<float>(vel_px_[last] - vel_px_[first]) / static_cast<float>(dt);
  if (fabsf(v) < kGlideMinV) return;
  if (v > kGlideMaxV) v = kGlideMaxV;
  if (v < -kGlideMaxV) v = -kGlideMaxV;
  glide_v_ = v;
  glide_px_ = static_cast<float>(drag_pos_px_);
  glide_ms_ = now_ms_;
}

// 관성 한 걸음: 위치를 옮기고 속도를 줄임. 화면이 바뀌면 true. 기록 끝(0·최대)에 닿거나 속도가 0이면 멈춤
bool Menu::stepGlide(uint32_t now) {
  uint32_t dt = now - glide_ms_;
  glide_ms_ = now;
  if (dt > 100) dt = 100;  // 오래 못 불렸어도 한 번에 멀리 가지 않게
  const float dv = kGlideDecel * static_cast<float>(dt);
  const float v0 = glide_v_;
  float v1 = v0 > 0 ? v0 - dv : v0 + dv;
  if ((v0 > 0) != (v1 > 0)) v1 = 0.0f;
  glide_px_ += (v0 + v1) * 0.5f * static_cast<float>(dt);
  glide_v_ = v1;
  const int before = graph_offset_, max = graphMaxOffset();
  const int target = drag_start_off_ + dragPoints(static_cast<int>(lroundf(glide_px_)));
  graph_offset_ = clampi(target, 0, max);
  if (target <= 0 || target >= max) glide_v_ = 0.0f;
  return graph_offset_ != before;
}

void Menu::setGraphAvailable(int period, int n, uint32_t pushed) {
  if (period >= 0 && period < kPeriodCount) setAvailable(period, n, pushed);
}

void Menu::setVoltAvailable(int period, int n, uint32_t pushed) {
  if (period >= 0 && period < kVoltPeriodCount) setAvailable(kPeriodCount + period, n, pushed);
}

void Menu::setAvailable(int period, int n, uint32_t pushed) {
  graph_avail_[period] = n < 0 ? 0 : n;
  // 끄는 중(과거를 보는 중) 새 점이 들어오면 그만큼 더 옛날로: 보던 점이 손가락 밑에 그대로 (DEC-UI-43)
  if (pushed != 0 && graph_pushed_[period] != 0 && pushed > graph_pushed_[period] && period == slot() &&
      (drag_axis_ == kDragTime || glide_v_ != 0.0f) && graph_offset_ > 0) {
    const int d = static_cast<int>(pushed - graph_pushed_[period]);
    graph_offset_ += d;
    drag_start_off_ += d;
  }
  if (pushed != 0) graph_pushed_[period] = pushed;
  if (period == slot()) graph_offset_ = clampi(graph_offset_, 0, graphMaxOffset());
}

}  // namespace ui
