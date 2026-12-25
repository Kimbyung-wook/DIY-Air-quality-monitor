// 값 갱신 점 (사용자 2026-12-25): 센서 값 화면 센서 제목 앞, 메인 칸 이름 앞(선택 구성 아래 줄은 왼쪽 아래 구석).
// 화면을 그릴 때 점 자리를 적어 두고, 다음 전체 그리기 전까지는 상태가 바뀐 점만 LCD에 바로 그림
// (전체 다시 그리기·센서 읽기 지연 없음). 판정은 lib/ui/heartbeat.h
#pragma once

#include "draw_util.h"
#include "heartbeat.h"

namespace screen {

constexpr uint16_t kBeatIdle = 0x4208;  // 기다리는 중: 어두운 회색

// 전체 그리기에 쓰는 지금 읽기 상태 (main.cpp가 매번 채움). updated_ms = sensors::Raw::updated_ms
struct BeatView {
  const uint32_t* updated_ms = nullptr;  // [ui::kSensorCount], nullptr = 점 안 그림
  uint32_t now_ms = 0;
  bool scd41_low_power = true;
  bool sen68_held = false;          // SEN68 자동 팬 세정 중 → 빨강 대신 회색
  uint32_t sen68_held_end_ms = 0;   // 마지막 세정이 끝난 millis (0 = 없음), 그때부터 멈춤 기준을 다시 셈
};

ui::Beat beatOf(const BeatView& v, int sensor);
// 점을 그리고 자리를 적어 둠. bg = 점 둘레 배경 (상태가 바뀔 때 지우는 색)
void beatDot(lgfx::LGFX_Sprite& c, const BeatView& v, int x, int y, int r, uint16_t bg, int sensor);
void beatReset();                  // drawPage 처음
void beatForgetRows(int y0, int y1);  // y0 ≤ y < y1 자리를 버림 (센서 값 화면 붙은 머리줄이 덮은 점)
void beatClip(int y0, int y1);     // 이 범위 밖 점은 적지 않음 (센서 값 화면 스크롤 영역). beatReset이 풂
// 전체 그리기 사이: 상태가 바뀐 점만 dst(LCD)에 바로 그림. depth8 = 화면 버퍼가 8비트 (색을 버퍼와 같게 332로)
void beatRefresh(lgfx::LovyanGFX& dst, const BeatView& v, bool depth8);

}  // namespace screen
