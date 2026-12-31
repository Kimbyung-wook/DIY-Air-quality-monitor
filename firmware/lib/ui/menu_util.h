// 메뉴 구현 파일(menu*.cpp)끼리만 쓰는 도우미
#pragma once

namespace ui {

inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

}  // namespace ui
