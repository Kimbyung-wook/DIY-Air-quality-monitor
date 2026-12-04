// 기기 설정 (NVS에 한 덩어리로 저장). 하드웨어 무관, native 테스트: test/test_settings
//
// 저장 형식 (버전 있음, 필드 추가·삭제에 안전):
//   "AQCF" | 형식 버전 u8 | 본문 길이 u16 | 본문 = [태그 u8, 길이 u8, 값...]* | CRC32 (앞 전체)
//   모르는 태그는 건너뛰고, 없는 태그는 기본값. 값이 범위 밖이면 그 필드만 기본값으로 (sanitize)
// 쓰기 지연 (플래시 수명): 바뀐 뒤 3초 조용하면 저장, 저장 사이 최소 30초. 토큰·Wi-Fi·허브 주소는 바로 (flush)
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "settings_model.h"  // ui::Settings (터치·화면 배치 의존 없음)

namespace cfg {

constexpr uint8_t kFormatVersion = 1;
constexpr size_t kMaxBlob = 640;

struct Config {
  ui::Settings ui;                    // 화면·고도·경고 기준 (메뉴에서 편집)
  float sen68_temp_offset_c = 0.0f;   // -10 ~ 10 (케이스 발열 보정, 실측 필요)
  char hub_host[16] = "";             // /api/subscribe IPv4, "" = 등록 없음
  uint16_t hub_port = 0;
  char token[33] = "";                // API 토큰 (16진수 32자), "" = 아직 없음
  char wifi_ssid[33] = "";            // "" = Wi-Fi 설정 없음 → 설정 모드
  char wifi_pass[65] = "";
  float v5_scale = 1.0f;              // 전압 보정 배율 0.8 ~ 1.2 (멀티미터 실측 / 표시값)
  float v33_scale = 1.0f;
  int tz_offset_min = 540;            // 시간대 (분, -720 ~ 840, 15 단위). 취침 판정·화면 시각 (API로만 변경)
  int fan_clean_days = 7;             // SEN68 자동 팬 세정 주기 1 ~ 30일 (REQ-SEN-13, API로만 변경)
};

// 범위 밖 필드를 기본값으로 고친다. 고친 것이 있으면 true
bool sanitize(Config* c);

// 직렬화. 길이 (cap이 모자라면 0)
size_t serialize(const Config& c, uint8_t* out, size_t cap);
// 역직렬화. 헤더·CRC가 틀리면 false (*out은 기본값). 맞으면 true (필드 범위는 sanitize 적용)
bool deserialize(const uint8_t* in, size_t len, Config* out);

// 검사 도구 (API·포털에서도 씀)
bool isIpv4(const char* s);
bool isToken(const char* s);  // 16진수 소문자 32자
bool validSsid(const char* s);   // 1~32바이트
bool validPass(const char* s);   // "" (개방) 또는 8~63자

class SaveScheduler {
 public:
  static constexpr uint32_t kQuietMs = 3000;
  static constexpr uint32_t kMinIntervalMs = 30000;

  void markDirty(uint32_t now_ms) {
    dirty_ = true;
    changed_ms_ = now_ms;
  }
  void requestFlush() { flush_ = true; }  // 다음 due()에서 바로
  bool dirty() const { return dirty_; }
  bool due(uint32_t now_ms) const {
    if (!dirty_) return false;
    if (flush_) return true;
    if (now_ms - changed_ms_ < kQuietMs) return false;
    return !saved_once_ || now_ms - saved_ms_ >= kMinIntervalMs;
  }
  void saved(uint32_t now_ms) {
    dirty_ = flush_ = false;
    saved_once_ = true;
    saved_ms_ = now_ms;
  }

 private:
  bool dirty_ = false, flush_ = false, saved_once_ = false;
  uint32_t changed_ms_ = 0, saved_ms_ = 0;
};

}  // namespace cfg
