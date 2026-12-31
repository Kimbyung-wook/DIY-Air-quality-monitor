// SPI TFT 컨트롤러 판별 (ILI9341 / ST7789). 부팅 때 MISO로 ID를 읽어 고른다.
//
// 판매 페이지에 "ILI9341 ST7789 480*320 240*320" 처럼 여러 모델이 한꺼번에 적혀 있어
// 받은 모듈이 어느 쪽인지 코드에서 확인한다. 판별 규칙은 LovyanGFX 자동 감지와 같음:
//   RDDID(0x04) 첫 바이트 0x85                       → ST7789 (ID 85 85 52)
//   RDDID 첫 두 바이트 0x81 0x81                    → ST7789 (손 케이스 aqmon-2d70 모듈, 0xFFB38181 실측 2026-12-23. 색 반전 안 켬)
//   RDDID 첫 바이트 0x00 이고 RDDST(0x09)가 0이 아님 → ILI9341 (RDDID가 모두 0)
//   그 밖 (MISO 미연결 등으로 0 또는 0xFF만 읽힘)     → 모름 → 빌드 기본값 사용
#pragma once

#include <stdint.h>

namespace ui {

enum class PanelKind : uint8_t { Unknown, ILI9341, ST7789 };

// rddid, rddst: 읽은 바이트를 순서대로 하위 바이트부터 채운 값 (첫 바이트 = 비트 0~7)
PanelKind classifyPanel(uint32_t rddid, uint32_t rddst);

// ST7789의 색 반전(INVON)을 켤지. 대부분 켜야 정상이나 0x81 0x81로 읽히는 모듈은 끄는 것이 정상
bool st7789NeedsInvert(uint32_t rddid);

const char* panelName(PanelKind k);

// LovyanGFX setRotation 값: 빌드 방향(AQ_TFT_ROTATION, 0 또는 2)에서 '화면 돌리기'면 180° 반대.
// 터치 보정값은 회전 0 기준으로 저장되고(calibrate_touch) 읽을 때마다 지금 회전으로 바뀜(convertRawXY) → 다시 보정하지 않음
constexpr uint8_t screenRotation(uint8_t build_rotation, bool flip) {
  return flip ? static_cast<uint8_t>(build_rotation ^ 2) : build_rotation;
}

}  // namespace ui
