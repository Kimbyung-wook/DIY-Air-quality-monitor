#include "app/snapshot_ctl.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <soc/soc_memory_layout.h>  // esp_ptr_executable (그래프 점 버퍼가 IRAM에 잡혔는지)
#include <new>

#include "app/parts.h"
#include "app/uncorrected.h"
#include "config.h"
#include "items.h"
#include "minmax_window.h"
#include "net/net.h"
#include "net_logic.h"
#include "offset_bridge.h"
#include "panel_id.h"
#include "readings_bridge.h"
#include "storage/storage.h"

#ifndef AQ_DEMO_VALUES
#define AQ_DEMO_VALUES 0
#endif

namespace app {

namespace {

constexpr uint32_t kSnapshotMs = 1000;  // 스냅샷을 새로 만드는 주기 (기록 표본·화면 갱신과 같은 1초, D7)

ui::LevelTracker g_levels;
hist::Recorder* g_rec = nullptr;

// 그래프 점 버퍼 할당 (0.3.2, OTA 실패 원인): ESP32(클래식)는 IRAM 남는 곳이 32비트 접근 전용 힙으로 잡힘.
// ESP.getFreeHeap()(MALLOC_CAP_INTERNAL)은 이 IRAM까지 세므로 여유가 커 보이지만 malloc(8비트)은 못 씀.
// 0.3.1은 점 버퍼 80KB가 일반 RAM에 있어 8비트 힙이 모자라 Updater 4KB malloc·lwIP 송신이 실패함
// → 점 버퍼(Tier는 uint32 읽기·쓰기만)를 MALLOC_CAP_32BIT로 잡아 IRAM 먼저, 없으면 일반 RAM
size_t g_tier_iram_bytes = 0, g_tier_dram_bytes = 0, g_tier_fail = 0;
void* tierAllocIramFirst(size_t bytes) {
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_32BIT);
  if (p == nullptr) p = heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
  if (p == nullptr) {
    ++g_tier_fail;
  } else if (esp_ptr_executable(p)) {  // IRAM 주소
    g_tier_iram_bytes += bytes;
  } else {
    g_tier_dram_bytes += bytes;
  }
  return p;
}
uint32_t g_last_sample_ms = 0;
bool g_frc_seen_running = false;

void fillDemo(ui::Snapshot& s) {
  // 응답 없는 센서 자리에만 (화면 배치 확인용)
  if (s.sensors[ui::kSen68] == ui::SensorState::Missing && !s.sensorIgnored(ui::kSen68)) {
    s.pm1 = 3.2f; s.pm25 = 5.1f; s.pm4 = 6.0f; s.pm10 = 6.8f;
    s.voc_index = 102; s.nox_index = 1; s.hcho_ppb = 12.5f;
    s.demo = true;
  }
  if (s.sensors[ui::kScd41] == ui::SensorState::Missing && !s.sensorIgnored(ui::kScd41)) { s.co2_ppm = 612; s.demo = true; }
  // 온습도는 대표 값이 없을 때만 (SHT45가 없어도 SEN68·SCD41 대체 값이 있으면 그것을 보임, REQ-SEN-03)
  if (s.temp_source == ui::TempSource::None && !s.sensorIgnored(ui::kSht45)) { s.temp_c = 23.4f; s.rh = 42.3f; s.demo = true; }
  if (s.sensors[ui::kZe07] == ui::SensorState::Missing && !s.sensorIgnored(ui::kZe07)) { s.co_ppm = 0.4f; s.demo = true; }
}

sysstat::MinMaxWindow g_heap24;  // 여유 힙 최근 24시간 최소·최대 (B9 0.3.1, collect에서 표본)

bridge::Uncorrected g_uncorrected;  // 보정 전 값 (app::uncorrected, collect가 채움)

// 실제 값 스냅샷 (데모 값·AP 비밀번호 없음 = API·기록용). 만드는 곳은 refreshSnapshot 하나뿐
ui::Snapshot collect(uint32_t now) {
  ui::Snapshot s;
  const uint8_t ignore = part::settings().config().ui.ignore_mask;
  // 보정 오프셋은 여기 한 곳 (0.4.2): 이 스냅샷을 화면·API·그래프·허브·경고가 같이 씀. 드라이버 값은 보정 전 그대로
  sensors::Readings r = part::hub().readings();
  bridge::applyOffsets(&r, bridge::offsetsOf(part::settings().config()), &g_uncorrected);
  g_uncorrected.v5 = part::v5().rawValue();
  g_uncorrected.v3v3_sensor = part::v33().rawValue();
  bridge::fillSnapshot(r, &s, part::settings().config().ui.temp_source_mode, ignore);  // 온습도 출처 (REQ-SEN-03)
  bridge::applyWarmup(r, &s, now);  // 예열 중 값은 NAN + 남은 시간 (REQ-SEN-17)
  bridge::applyVocMean(r, &s, now);  // 센서 값 화면 VOC 원시값 이동평균 (사용자 2026-12-25)
  s.v5 = part::v5().value();
  s.v5_min = part::v5().min();
  s.v5_max = part::v5().max();
  s.v3v3_sensor = part::v33().value();
  s.v3v3_min = part::v33().min();
  s.v3v3_max = part::v33().max();
  s.v5_pin_mv = part::v5().pinMv();
  s.v3v3_pin_mv = part::v33().pinMv();
  bridge::applyIgnore(ignore, &s);  // 센서 값 무시: 측정값을 모두 채운 뒤 (화면·기록·경고·API가 이 스냅샷만 봄)
  const netio::Status& ns = netio::status();
  s.wifi_connected = ns.connected;
  s.wifi_rssi = ns.rssi;
  snprintf(s.ip, sizeof s.ip, "%s", ns.ip);
  snprintf(s.ssid, sizeof s.ssid, "%s", ns.ssid);
  snprintf(s.mac, sizeof s.mac, "%s", ns.mac);
  s.ap_active = ns.ap_active;
  snprintf(s.ap_name, sizeof s.ap_name, "%s", ns.ap_name);
  s.ap_secret_visible = ns.ap_secret_visible;
  s.ap_secret_seconds = ns.ap_secret_seconds;
  s.ap_seconds_left = ns.ap_seconds_left;
  s.time_synced = ns.time_synced;
  s.time_estimated = ns.time_estimated;
  s.epoch = ns.epoch;
  s.time_from_hub = ns.epoch != 0 && netio::clockSource() == net::ClockSource::Hub;  // 시각 설정 화면 안내
  part::evlog().fill(&s, now);  // 점검 기록 log_*
  // 허브 연결 끔(B11)이면 오프라인 (허브 요청은 API가 거부하지만 마지막 폴링 뒤 120초 동안 online으로 남지 않게)
  s.hub_online = cfg::hubActive(part::settings().config()) && part::hubLink().online(now);
  s.uptime_s = now / 1000;
  s.panel = ui::panelName(part::lcd().selectedPanel());
  s.fw_version = parts().fw_version;
  // 여유 RAM = 8비트 힙 (0.3.2): malloc·Wi-Fi·lwIP·OTA가 쓰는 내부 RAM. ESP.getFreeHeap()(MALLOC_CAP_INTERNAL)은
  // IRAM 32비트 전용 힙까지 세서 실제 여유보다 큼 (0.3.1 OTA 실패 때 free_heap 49KB인데 4KB malloc 실패)
  s.free_heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  s.heap_total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  // 여유 힙 24시간 최소·최대 (B9 0.3.1): 스냅샷마다(1초) 표본 → 1시간 칸 24개
  g_heap24.add(s.free_heap, now);
  s.free_heap_min_24h = g_heap24.min();
  s.free_heap_max_24h = g_heap24.max();
  s.free_psram = ESP.getFreePsram();
  return s;
}

// 스냅샷은 1초에 한 번만 만들어 기록·경고 단계·화면·API가 같이 쓴다 (D7).
// force = 바로 새로 (기록 표본, 누르는 중이 아닐 때 상태가 바뀌어 다시 그릴 때)
ui::Snapshot g_snap;
uint32_t g_snap_ms = 0;
bool g_snap_valid = false;

}  // namespace

const bridge::Uncorrected& uncorrected() { return g_uncorrected; }

void recorderBegin() {
  // 그래프 기록 (점 버퍼 864점 × 60B = 51,840B (B8 0.3.1, 30일 없앤 0.3.2, 24시간 보관 0.3.3), DEC-UI-40) + LittleFS에서 1시간·24시간 복원.
  // 0.3.2: 점 버퍼는 단마다 따로, IRAM(32비트 접근 전용 힙) 먼저 → 일반 RAM (Wi-Fi·lwIP·OTA가 쓰는 8비트 힙을 남김).
  // Recorder 객체(누적기·Record 몇 KB)는 PSRAM 있으면 PSRAM, 없으면 일반 RAM
  hist::setTierAllocator(tierAllocIramFirst, nullptr);
  const uint32_t heap8_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  void* mem = ps_malloc(sizeof(hist::Recorder));
  if (mem == nullptr) mem = malloc(sizeof(hist::Recorder));
  if (mem != nullptr) g_rec = new (mem) hist::Recorder();
  // 실패하면 그 단은 비고 기록도 안 남음 (죽지는 않음)
  Serial.printf("[hist] 기록 %s: 점 버퍼 IRAM %u B + DRAM %u B (실패 %u), 객체 %u B. 8비트 힙 %lu → %lu B, 가장 큰 블록 %lu B\n",
                g_rec != nullptr && g_rec->tiersOk() ? "OK" : "할당 실패", static_cast<unsigned>(g_tier_iram_bytes),
                static_cast<unsigned>(g_tier_dram_bytes), static_cast<unsigned>(g_tier_fail),
                static_cast<unsigned>(sizeof(hist::Recorder)), static_cast<unsigned long>(heap8_before),
                static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                static_cast<unsigned long>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
  if (storage::historyBegin() && g_rec != nullptr) storage::historyRestore(*g_rec);
}

hist::Recorder* recorder() { return g_rec; }
uint32_t recorderIramBytes() { return static_cast<uint32_t>(g_tier_iram_bytes); }
const ui::LevelTracker& levels() { return g_levels; }
const ui::Snapshot& lastSnapshot() { return g_snap; }

const ui::Snapshot& refreshSnapshot(uint32_t now, bool force) {
  if (force || !g_snap_valid || now - g_snap_ms >= kSnapshotMs) {
    g_snap = collect(now);
    g_snap_ms = now;
    g_snap_valid = true;
    part::menu().setDeviceStatus(g_snap, part::settings().config().tz_offset_min);  // 시각·점검 기록 메뉴 상태
  }
  return g_snap;
}

ui::Snapshot collectForApi(uint32_t now) { return refreshSnapshot(now, false); }  // 1초 안이면 같은 스냅샷

// 화면용 = 실제 값 + 데모 값(응답 없는 센서 자리, AQ_DEMO_VALUES) + 설정 모드 AP 비밀번호 (화면에만, API에는 안 나감)
void screenSnapshot(const ui::Snapshot& real, ui::Snapshot* out) {
  *out = real;
  if (AQ_DEMO_VALUES) fillDemo(*out);
  const netio::Status& ns = netio::status();
  if (ns.ap_secret_visible) snprintf(out->ap_pass, sizeof out->ap_pass, "%s", ns.ap_pass);
}

void sampleHistory(uint32_t now) {
  if (now - g_last_sample_ms < 1000) return;
  g_last_sample_ms = now;
  const ui::Snapshot& real = refreshSnapshot(now, true);
  float vals[ui::kItemCount];
  for (int i = 0; i < ui::kItemCount; ++i) vals[i] = ui::itemValue(real, i);
  if (g_rec != nullptr) {
    // 추정 시각은 넘기지 않음 (0 = 모름): 꺼져 있던 길이를 모르고, 뒤의 허브 시각으로 건너뛸 때 빈 칸이 끼지 않게
    const uint8_t closed = g_rec->add(vals, now, netio::epochConfirmed());
    if (closed & (1u << hist::k1h)) {  // 1분 점 10개를 10분마다 한 번에 (DEC-DATA-02)
      int n = 0;
      const hist::Record* recs = g_rec->minuteBatch(&n);
      storage::historyAppendMany(hist::k1h, recs, n);
    }
    if (closed & (1u << hist::k24h)) storage::historyAppend(hist::k24h, g_rec->lastRecord());
  }
  // 경고 단계는 화면에 보이는 값 기준 (데모 값 포함). 데모가 없는 빌드면 실제 값 그대로
  const ui::Snapshot* lv = &real;
  ui::Snapshot shown;
  if (AQ_DEMO_VALUES) {
    screenSnapshot(real, &shown);
    lv = &shown;
  }
  // 학습 중(VOC·NOx)은 경고 판정 안 함 (DEC-SEN-10). 예열 중은 값이 NAN이라 저절로 빠짐
  // CO는 보정 전·후 중 높은 값 (음의 오프셋이 CO 경고를 늦추지 않게, 0.4.2)
  for (int i = 0; i < ui::kItemCount; ++i) {
    float v = ui::itemLearning(*lv, i) ? NAN : ui::itemValue(*lv, i);
    if (i == ui::kCo) v = bridge::coAlertValue(v, g_uncorrected);
    g_levels.update(i, v, part::settings().config().ui.thr[i]);
  }

  // FRC 결과 기록 (메뉴·API 공통)
  const sensors::FrcResult& r = part::hub().frcResult();
  if (r.status == sensors::FrcResult::Running) g_frc_seen_running = true;
  if (g_frc_seen_running && r.status != sensors::FrcResult::Running) {
    g_frc_seen_running = false;
    Serial.printf("[frc] 끝: %s, 보정량 %d ppm\n", r.status == sensors::FrcResult::Done ? "성공" : "실패",
                  r.correction_ppm);
  }
}

// 팬 세정 기록 저장 (세정 직후, 일시를 거꾸로 채웠을 때, 가동 1시간마다. REQ-SEN-15)
void saveFanCleanIfDue() {
  sensors::FanCleanRecord r;
  if (!part::hub().takeFanCleanSave(&r)) return;
  if (!storage::saveFanClean(r.last_epoch, r.since_s, r.ever)) Serial.println("[fan] 세정 기록 NVS 저장 실패");
}

}  // namespace app
