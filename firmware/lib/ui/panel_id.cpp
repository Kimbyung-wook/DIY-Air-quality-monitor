#include "panel_id.h"

namespace ui {

namespace {
bool isId8181(uint32_t rddid) { return (rddid & 0xFFFF) == 0x8181; }
}  // namespace

bool st7789NeedsInvert(uint32_t rddid) { return !isId8181(rddid); }

PanelKind classifyPanel(uint32_t rddid, uint32_t rddst) {
  const uint8_t first = rddid & 0xFF;
  if (first == 0x85 || isId8181(rddid)) return PanelKind::ST7789;
  if (first == 0x00 && (rddst & 0xFFFFFF) != 0 && (rddst & 0xFFFFFF) != 0xFFFFFF) return PanelKind::ILI9341;
  return PanelKind::Unknown;
}

const char* panelName(PanelKind k) {
  switch (k) {
    case PanelKind::ILI9341: return "ILI9341";
    case PanelKind::ST7789: return "ST7789";
    default: return "unknown";
  }
}

}  // namespace ui
