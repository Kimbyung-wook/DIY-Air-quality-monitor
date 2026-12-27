#include "app/settings_ctl.h"

#include <Arduino.h>
#include <esp_random.h>

#include "net_logic.h"  // makeToken
#include "storage/storage.h"

namespace app {

namespace {

// API 토큰 생성은 여기 한 곳 (하드웨어 난수 128비트 → 32자, net::makeToken)
void newToken(char out[33]) {
  uint8_t rnd[16];
  esp_fill_random(rnd, sizeof rnd);
  net::makeToken(rnd, out);
}

}  // namespace

bool SettingsCtl::load(bool force_always_on) {
  const bool loaded = storage::loadConfig(&cfg_);
  Serial.printf("[cfg] NVS 설정 %s\n", loaded ? "읽음" : "없음 → 기본값");
  // 옛 전압 배율 → 오프셋 (0.4.2): 한 번만. 배율이 1이 되어 다음 부팅엔 그대로 → 바로 저장 (두 번 적용 없음)
  if (cfg::migrateVoltScale(&cfg_)) {
    const bool ok = storage::saveConfig(cfg_);
    Serial.printf("[cfg] 전압 배율 → 오프셋 5V %+d mV, 3.3V %+d mV, 저장 %s\n", cfg_.v5_offset_mv, cfg_.v33_offset_mv,
                  ok ? "OK" : "실패");
  }
  if (force_always_on) cfg_.ui.always_on = true;
  return loaded;
}

void SettingsCtl::change(const cfg::Config& c, bool flush) {
  const cfg::Config old = cfg_;
  cfg_ = c;
  apply_(cfg_, &old);
  save_.markDirty(millis());
  if (flush) save_.requestFlush();
}

void SettingsCtl::saveIfDue(uint32_t now_ms) {
  if (!save_.due(now_ms)) return;
  const bool ok = storage::saveConfig(cfg_);
  Serial.printf("[cfg] NVS 저장 %s\n", ok ? "OK" : "실패");
  save_.saved(now_ms);  // 실패해도 다음 변경까지 다시 쓰지 않음 (플래시 보호)
}

void SettingsCtl::saveNow() {
  save_.markDirty(millis());
  save_.requestFlush();
  saveIfDue(millis());
}

bool SettingsCtl::ensureToken() {
  if (cfg_.token[0] != '\0') return false;
  cfg::Config c = cfg_;
  newToken(c.token);
  change(c, true);
  return true;
}

void SettingsCtl::regenerateToken() {
  cfg::Config c = cfg_;
  newToken(c.token);
  change(c, true);
}

}  // namespace app
