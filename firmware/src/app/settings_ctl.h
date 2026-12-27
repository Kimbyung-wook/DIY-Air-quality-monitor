// 설정(cfg::Config)의 유일한 주인: 바꾸기 → 적용 알림 → NVS 저장 시점, API 토큰 만들기.
// 설정을 바꾸는 길은 change()·ensureToken()·regenerateToken()뿐 (메뉴·API·포털·시리얼 보정 공통).
// main.cpp에서 분리 (2026-12-04 리팩토링 C9). 동작은 그대로.
#pragma once

#include <stdint.h>

#include "config.h"
#include "tft_choice.h"

namespace app {

class SettingsCtl {
 public:
  // 바뀐 설정을 장치에 적용 (메뉴 사본·화면 정책·전압 배율·센서 고도/오프셋/세정 주기, 화면 다시 그리기).
  // old가 nullptr이면 처음 (전부 적용)
  using ApplyFn = void (*)(const cfg::Config& now, const cfg::Config* old);

  explicit SettingsCtl(ApplyFn apply) : apply_(apply) {}

  const cfg::Config& config() const { return cfg_; }

  // 부팅: NVS에서 읽기 (없으면 기본값). force_always_on = AQ_BRINGUP_ALWAYS_ON (저장하지 않음).
  // 적용은 센서가 준비된 뒤 applyAll()
  // 화면 칩 확인 상태도 여기서 한 단계 (cfg::tftBoot, 화면 켜기 전이라야 해서): 바뀌면 바로 저장
  bool load(bool force_always_on);
  cfg::TftBoot tftBoot() const { return tft_boot_; }
  void applyAll() { apply_(cfg_, nullptr); }

  // 설정을 바꾸고 적용, 저장 예약 (조용한 3초 뒤·30초 간격). flush = 다음 saveIfDue에서 바로
  void change(const cfg::Config& c, bool flush);
  void saveIfDue(uint32_t now_ms);
  void saveNow();  // 바로 저장 (포털 저장 뒤 재시작 전)

  // API 토큰이 없으면 새로 만든다 (Wi-Fi 첫 설정, REQ-SEC-03: 있으면 유지). 만들었으면 true
  bool ensureToken();
  // 새 토큰으로 바꾸고 바로 저장 (화면 [재생성] 2초). OTA 비밀번호·허브 연결 창 정리는 부른 쪽이
  void regenerateToken();

 private:
  ApplyFn apply_;
  cfg::Config cfg_;
  cfg::SaveScheduler save_;
  cfg::TftBoot tft_boot_ = cfg::TftBoot::Normal;
};

}  // namespace app
