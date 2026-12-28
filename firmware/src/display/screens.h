// 화면 그리기 (UI_DESIGN.md §3). 현재 페이지는 ui::Menu가 정하고 drawPage가 골라 그린다.
#pragma once

#include "alert.h"
#include "beat_dots.h"
#include "bus.h"
#include "draw_util.h"
#include "graph_history.h"
#include "items.h"
#include "menu.h"
#include "voltage_history.h"

// 그래프 기록은 메인 항목 순서 그대로 10개 (lib/history는 lib/ui를 모름 → 여기서 맞춤 확인)
static_assert(hist::kItems == ui::kItemCount, "graph_history 항목 수 = ui::kItemCount");

namespace screen {

// I2C ID 스캔 화면 (REQ-UI-25). 드라이버 sensors::I2cScanResult를 main.cpp가 옮겨 담음
struct I2cView {
  bool done = false;            // 한 번이라도 스캔했는지
  bool driver = false;          // 드라이버 연결됨 (아니면 "센서 드라이버 없음")
  struct Dev {
    uint8_t addr = 0;
    const char* name = "";
    bool found = false;
    char model[16] = "";   // 센서가 알려 준 변종·제품명 (SHT45 없음)
    char serial[33] = "";  // 못 읽었으면 ""
  } dev[3];
  uint8_t extra[8] = {};        // 예상 밖 주소
  int n_extra = 0;
  uint32_t recoveries = 0;
  sensors::LineState sda = sensors::LineState::Unknown;  // 스캔 직전 선 점검 (내부 풀업·풀다운)
  sensors::LineState scl = sensors::LineState::Unknown;
  uint32_t scans = 0;    // 부팅 뒤 스캔 횟수 ("n번째 스캔")
  uint32_t scan_ms = 0;  // 마지막 스캔 끝난 millis
  uint16_t khz = 0;      // 지금 I2C 속도 (0 = 모름 → 빌드 값). main이 그릴 때마다
};

// 기기 정보 화면의 추가 줄
struct InfoView {
  const char* reset_reason = "?";
  uint32_t boot_count = 0;
  uint32_t brownout_count = 0;
  // SEN68 팬 세정 (REQ-UI-26, DES-SEN-05)
  bool fan_known = false;     // 드라이버 있음
  bool fan_ever = false;      // false = 기록 없음
  bool fan_running = false;
  uint32_t fan_since_s = 0;   // 세정 뒤 누적 가동 초
  int fan_days = 7;
  int tz_offset_min = 540;    // 현지 시각 표시 (REQ-SYS-10)
  // OTA 자동 복구 (사용자 2026-12-28): 바로 앞에 확정됐던 버전, 확정 못 하고 되돌아온 버전 (빈 글자 = 없음)
  const char* ota_previous = "";
  const char* ota_reverted = "";
};

struct PageContext {
  const ui::Snapshot* snapshot;
  const ui::Menu* menu;
  const hist::Recorder* history;   // 10분/1시간/24시간 기록
  const ui::LevelTracker* levels;  // 항목별 경고·위험 (히스테리시스 적용)
  const char* token;               // API 토큰 (없으면 nullptr)
  const I2cView* i2c;
  const InfoView* info;
  TouchView touch;
  // 허브 연결 창 (REQ-SEC-11·12, DEC-SEC-06): 남은 초 (0 = 닫힘), 방금 토큰을 건넴
  int pair_seconds;  // 기본 초기값 없음: C++11 집합 초기화 (빠진 필드는 0)
  bool pair_done;
  // 허브에 등록된 적 있음 = 저장된 구독 주소(cfg hub_host)가 있음. false면 메뉴 허브 연결 줄 "설정 필요" (사용자 2026-12-25)
  bool hub_registered;
  const ui::LogRows* log_rows;  // 기록 보기에 읽어 둔 쪽 (nullptr = 아직 없음, lib/ui/log_view.h)
  BeatView beat;  // 값 갱신 점 (사용자 2026-12-25). updated_ms nullptr면 점 없음
  const power::VoltageHistory* voltage;  // 전압 그래프 기록 (nullptr = 없음)
  const float* offset_raw;  // 보정 전 값 kOffsetItems개 (ui::OffsetItem 순서, 없는 값 NAN). nullptr = 모두 없음
  // OTA 되돌림 안내 (사용자 2026-12-28): 되돌린 버전. nullptr = 안내 없음. 있으면 어느 화면 위에든 상자, 누르면 닫힘 (main)
  const char* revert_notice;
};

// 센서 값 화면 내용 높이 (스크롤 한계, Menu::setScrollContentHeight)
int sensorsContentHeight();

void drawStatusBar(lgfx::LGFX_Sprite& c, const ui::Snapshot& s, const ui::Menu& m, int tz_offset_min, const TouchView& t);
void drawMain(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawPage(lgfx::LGFX_Sprite& c, const PageContext& ctx);

}  // namespace screen
