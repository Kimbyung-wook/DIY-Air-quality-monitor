// 값 갱신 신호 (사용자 2026-12-25): 센서 값 화면 센서 제목 앞, 메인 칸 이름 앞(선택 구성 아래 줄은 왼쪽 아래 구석),
// I2C ID 스캔 센서 이름 앞. 점(회색·초록) 또는 붉은 X, 같은 자리·같은 칸 (2r+1)².
// 화면을 그릴 때 점 자리를 적어 두고, 다음 전체 그리기 전까지는 상태가 바뀐 점만 LCD에 바로 그림
// (전체 다시 그리기·센서 읽기 지연 없음). 판정은 lib/ui/heartbeat.h
#pragma once

#include "draw_util.h"
#include "heartbeat.h"

namespace screen {

constexpr uint16_t kBeatIdle = 0x4208;  // 기다리는 중: 어두운 회색
constexpr uint16_t kBeatWarm = 0x11F0;  // 예열 기다림: 어두운 파랑 (kAccent 0x2BFF의 절반쯤)

// 전체 그리기에 쓰는 지금 읽기 상태 (main.cpp가 매번 채움). updated_ms = sensors::Raw::updated_ms
struct BeatView {
  const uint32_t* updated_ms = nullptr;  // [ui::kSensorCount], nullptr = 점 안 그림
  uint32_t now_ms = 0;
  bool scd41_low_power = true;
  uint32_t sht45_period_ms = 2000;                      // SHT45 간격 (측정 설정)
  bool settled = true;                                  // 부팅 뒤 10초 지남 (전엔 '없음'도 회색)
  ui::SensorState state[ui::kSensorCount] = {};         // 드라이버 상태 (없음·오류면 X)
  uint8_t ignored = 0;                                  // 값 무시 (ui::IgnoreBit): 늘 회색 (X·!·깜빡임 없음)
  bool held[ui::kSensorCount] = {};                     // 일부러 멈춘 중 → 회색
  bool remote[ui::kSensorCount] = {};                   // 원격으로 멈춘 중 (held에도 들어감): 오류·없음 글자 대신 "원격 멈춤"
  uint32_t held_end_ms[ui::kSensorCount] = {};          // 마지막 멈춤이 끝난 millis (0 = 없음)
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
