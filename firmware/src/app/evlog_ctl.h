// 점검 기록 연결 (lib/evlog Logger ↔ main.cpp·화면·API, 사용자 2026-12-26 "특이사항만 로깅").
// 저장 형식·묶기·쓰기 간격은 lib/evlog, 화면 문구는 lib/ui/log_view. 여기서는 잇기만:
//   - 사건 모으기: I2C 사건 고리 버퍼(pumpI2c), Wi-Fi·허브 연결 바뀜(net::EdgeWatch), 여유 힙 새 최저(evlog::HeapWatch),
//     시각 맞춤(netio 시각 알림)
//   - 메뉴 동작 (시작·중지·재시작·종료·삭제), Snapshot log_* 채우기
//   - 기록 보기 쪽 캐시: 화면이 원하는 24줄보다 넓게 (kCacheRows) 한 번에 읽어 두고, 그 안이면 플래시를 안 읽음.
//     손을 댄 동안에는 캐시 가장자리 미리 읽기를 하지 않음 (끌기 중 끊김을 줄임)
// 기록 꺼짐(Off)·중지(Paused)면 Logger가 사건을 버리고 플래시에 쓰지 않음
#pragma once

#include <stdint.h>

#include "evlog.h"
#include "evlog_bridge.h"
#include "log_view.h"
#include "net_logic.h"
#include "sensor_hub.h"
#include "snapshot.h"

namespace app {

class EvlogCtl {
 public:
  // storage::historyBegin() 뒤 (LittleFS 마운트 결과를 씀)
  void begin(uint32_t boot_count);
  // loop마다: I2C 사건 옮기기, 1초마다 연결·힙 보기, Logger tick (묶음 쓰기·마지막 동작 시각)
  void tick(uint32_t now_ms, const sensors::SensorHub& hub, bool wifi_up, int rssi, bool hub_online,
            evlog::DirectRun direct);  // direct = 직결 상태 (직결 없는 빌드는 Other)
  // 시각을 맞춘 직후 (netio 시각 알림)
  void onClockSet(uint32_t before, uint32_t after, net::ClockSource src, uint32_t now_ms);
  // 메뉴 동작. 안 되는 상태면 false
  bool start(uint32_t now_ms) { return want_states_ = lg_.start(now_ms); }  // 다음 tick에 센서 상태 네 줄
  bool pause(uint32_t now_ms) { return lg_.pause(now_ms); }
  bool resume(uint32_t now_ms) { return want_states_ = lg_.resume(now_ms); }
  bool stop(uint32_t now_ms) { return lg_.stop(now_ms); }
  bool erase(uint32_t now_ms);
  // I2C 속도를 바꿈 (메뉴): 한 줄, arg = 전 kHz, data = 새 kHz
  void noteI2cSpeed(uint32_t from_khz, uint32_t to_khz, uint32_t now_ms) {
    lg_.add(now_ms, evlog::Kind::I2cSpeed, static_cast<uint8_t>(from_khz), to_khz);
  }
  // OTA 자동 복구로 이전 펌웨어에 돌아온 부팅 (사용자 2026-12-28): 한 줄
  void noteOtaRevert(uint32_t now_ms) { lg_.add(now_ms, evlog::Kind::Ota, 0, 0); }
  void flush(uint32_t now_ms) { lg_.flush(now_ms); }  // 재부팅·OTA 시작 전

  void fill(ui::Snapshot* s, uint32_t now_ms) const;
  // 기록 보기: 요청(req)대로 rows를 채움. pressed = 손을 댄 중 (미리 읽기 안 함). 플래시를 읽었으면 true
  bool fillRows(const ui::LogRowsRequest& req, ui::LogRows* rows, bool pressed);
  void leaveView();  // 기록 보기를 떠나면 캐시 메모리를 돌려줌

  const evlog::Logger& logger() const { return lg_; }

 private:
  static constexpr int kCacheRows = 96;   // 약 3KB, 기록 보기 동안만 잡음 (화면 요청 24줄의 4배)
  static constexpr int kPrefetchEdge = 8; // 캐시 가장자리에서 이만큼 안쪽까지 오면 (손을 뗐을 때) 미리 읽음
  static constexpr uint32_t kWatchMs = 1000;
  static constexpr uint32_t kBootCheckMs = 15000;  // 네 센서의 첫 응답(약 4초)보다 넉넉히
  bool load(const ui::LogRowsRequest& req, uint32_t start);
  bool covers(const ui::LogRowsRequest& req) const;

  evlog::Logger lg_;
  bridge::I2cPump pump_;
  evlog::HeapWatch heap_;
  evlog::DirectWatch direct_;
  net::EdgeWatch wifi_, hub_;
  uint32_t watch_ms_ = 0;
  bool want_states_ = false;  // [시작]·[재시작] 뒤 지금 센서 상태를 남김
  bool boot_checked_ = false; // 부팅 kBootCheckMs 뒤 응답 없는 센서를 남겼는지
  // 기록 보기 캐시: generation·filter·정렬이 같은 동안 end_seq를 고정 (새 줄이 와도 자리가 안 튐)
  evlog::Record* cache_ = nullptr;
  bool cache_ok_ = false;
  uint32_t cache_gen_ = 0, cache_start_ = 0, cache_end_seq_ = 0, cache_total_ = 0;
  int cache_n_ = 0;
};

}  // namespace app
