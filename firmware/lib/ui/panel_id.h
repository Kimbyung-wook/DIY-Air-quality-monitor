// SPI TFT 컨트롤러 판별 (ILI9341 / ST7789). 부팅 때 MISO로 ID를 읽어 고른다.
//
// 판매 페이지에 "ILI9341 ST7789 480*320 240*320" 처럼 여러 모델이 한꺼번에 적혀 있어
// 받은 모듈이 어느 쪽인지 코드에서 확인한다. 판별 규칙은 LovyanGFX 자동 감지와 같음:
//   RDDID(0x04) 첫 바이트 0x85                       → ST7789 (ID 85 85 52)
//   RDDID 첫 바이트 0x00 이고 RDDST(0x09)가 0이 아님 → ILI9341 (RDDID가 모두 0)
//   그 밖 (MISO 미연결 등으로 0 또는 0xFF만 읽힘)     → 모름 → 빌드 기본값 사용
#pragma once

#include <stdint.h>

namespace ui {

enum class PanelKind : uint8_t { Unknown, ILI9341, ST7789 };

// rddid, rddst: 읽은 바이트를 순서대로 하위 바이트부터 채운 값 (첫 바이트 = 비트 0~7)
PanelKind classifyPanel(uint32_t rddid, uint32_t rddst);

const char* panelName(PanelKind k);

}  // namespace ui
