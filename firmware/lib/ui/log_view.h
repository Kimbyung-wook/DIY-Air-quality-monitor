// 점검 기록 보기 (사용자 2026-12-26 "로깅 보기 … 오름차순/내림차순 선택, 종류 별 선택해서 보기"). 하드웨어 무관.
// ui는 lib/evlog를 모름: 화면이 원하는 쪽(LogRowsRequest)을 내면 main이 evlog에서 읽어 LogRows에 담아 줌
//
// main이 할 일 (기록 보기 화면일 때 화면을 그리기 전마다):
//   if (menu.logRowsWanted(rows)) { rows를 menu.logRequest()대로 채움; }
//   menu.setLogRows(rows);  ctx.log_rows = &rows;
//   - generation이 rows와 다르면 그때의 기록 끝 번호를 rows.end_seq에 새로 고정하고 total을 셈.
//     같으면 rows.end_seq를 그대로 써서 읽음 (보는 동안 새 줄이 와도 자리가 안 튐)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ui {

// 기록 상태. evlog의 state와 같은 값
enum class LogState : uint8_t { Off, Running, Paused };
// 종류 필터 (어느 사건이 어디에 드는지는 lib/evlog 한 곳에서)
enum class LogFilter : uint8_t { All, Sensor, I2c, Device, kCount };
constexpr int kLogFilterCount = static_cast<int>(LogFilter::kCount);

// 사건 종류: evlog::Kind와 같은 값이어야 함 (main이 static_assert). 0~11은 sensors::I2cEv
enum class LogKind : uint8_t {
  Scan, Err, Recover, Co2, Fan, Status, Mode, Restart, State, Line, Boot, Action,
  Remote,  // 원격 제어 (arg = remote::Hold, data = sensors::I2cRemoteEv)
  Wifi = 32, Hub, Heap, Clock, Start, Stop, Lost, Pause, Resume, I2cSpeed,
  Ota,  // OTA 자동 복구: arg 0 = 이전 펌웨어로 돌아옴 (사용자 2026-12-28)
  Direct,  // 직결: arg 0 끊김·1 연결 (data = 끊겨 있던 초)·2 앱에서 삭제됨·3 시작 실패 (사용자 2026-12-31)
};

struct LogRow {
  uint32_t seq = 0;
  uint32_t epoch = 0;      // UTC, 0 = 모름
  uint32_t uptime_ms = 0;
  uint32_t data = 0;
  uint16_t boot = 0;
  uint16_t session = 0;    // 회차
  uint16_t count = 1;      // 묶인 횟수
  LogKind kind = LogKind::Scan;
  uint8_t arg = 0;
};

constexpr int kLogRowsMax = 24;  // 한 번에 읽는 줄 (보이는 줄 최대 8 + 위아래 여유)

struct LogRowsRequest {
  uint32_t generation = 0;  // 들어올 때, 필터·정렬을 누를 때마다 +1
  LogFilter filter = LogFilter::All;
  bool newest_first = true;
  uint32_t offset = 0;      // 필터·정렬한 목록에서 첫 줄 번호 (0부터)
  uint16_t count = kLogRowsMax;
};

struct LogRows {
  uint32_t generation = 0;  // 채운 요청의 generation·offset
  uint32_t offset = 0;
  uint32_t end_seq = 0;     // 고정한 기록 끝 (이 번호 앞까지만). main이 씀
  uint32_t total = 0;       // 필터에 맞는 전체 건수
  uint16_t n = 0;           // rows에 든 줄 수
  LogRow rows[kLogRowsMax];
};

const char* logStateLabel(LogState s);    // "꺼짐" "기록 중" "중지됨"
const char* logFilterLabel(LogFilter f);  // "전체" "센서 통신" "I2C 선" "기기"
// "12-26 14:05:33" (현지), 시각을 모르면 "부팅 12 +01:02:03"
void formatLogTime(char* buf, size_t n, const LogRow& r, int tz_offset_min);
// 우리말 내용 한 줄, 예: "SCD41 통신 오류: 응답 없음". 버퍼 96바이트면 충분
void formatLogText(char* buf, size_t n, const LogRow& r, int tz_offset_min);

}  // namespace ui
