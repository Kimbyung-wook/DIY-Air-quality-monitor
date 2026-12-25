// SEN68 자동 팬 세정 주기와 기록 (REQ-SEN-13·15, DEC-SEN-07, DES-SEN-05). 하드웨어 무관
//
// - 주기: 세정 뒤 누적 가동시간(since_s)이 days×86400초가 되면 세정. 꺼져 있던 시간은 세지 않음
//   (SEN5x 자동 세정도 '연속 가동 168시간' 기준). since_s는 NVS에 저장해 재부팅 뒤에도 이어 셈
// - 마지막 세정 일시 last_epoch (UTC 초, 모르면 0)
//   · 허브 시각을 아는 동안 세정 → 그 시각
//   · 시각 전에 세정, 같은 부팅에서 시각을 받음 → 받은 시각 − since_s 로 거꾸로 채움
//   · 시각 전에 세정하고 재부팅 → 0('모름') 그대로, 경과는 since_s
// - 저장할 때: 세정 직후, 거꾸로 채웠을 때, 그리고 since_s가 1시간 늘 때마다 dirty
// - 세정 실패(명령 NACK 등)는 기록을 바꾸지 않고 1시간 뒤 다시 시도
#pragma once

#include <stdint.h>

namespace sensors {

// NVS에 저장할 값 (통합 쪽이 형식을 정해 저장, 부팅 때 HubConfig.fan_clean으로 되돌림)
struct FanCleanRecord {
  uint32_t last_epoch = 0;  // 마지막 세정 UTC epoch 초, 0 = 모름 (한 번도 안 했거나 시각 전)
  uint32_t since_s = 0;     // 마지막 세정 뒤 누적 가동시간 (초). 기록이 없으면 첫 부팅부터
  bool ever = false;        // 한 번이라도 세정함 (false면 화면 "기록 없음". last_epoch 0만으로는 '모름'과 구분 안 됨)
};

class FanCleanSchedule {
 public:
  static const uint8_t kDefaultDays = 7;  // DEC-SEN-07 (SEN5x 기본 168h. SEN6x 데이터시트 v1.0에는 권장 주기 없음)
  static const uint8_t kMinDays = 0;  // 0 = 자동 청소 끔 (메뉴, 0.4.1). requestNow()는 그래도 됨
  static const uint8_t kMaxDays = 30;
  static const uint32_t kRetryAfterFailS = 3600;
  static const uint32_t kSaveEveryS = 3600;

  void begin(const FanCleanRecord& rec, uint8_t days, uint32_t now_ms);
  // 30을 넘으면 30으로. 0 = 끔
  void setDays(uint8_t days);
  uint8_t days() const { return days_; }

  // 허브 시각 (DEC-NET-02). epoch_s = now_ms 시점의 UTC 초, 0이면 무시
  void setClock(uint32_t epoch_s, uint32_t now_ms);
  uint32_t epochNow() const { return epoch_; }  // 마지막 tick 기준, 모르면 0

  // 매 poll. 경과 초를 더함 (millis 넘침 안전, 49일에 한 번 이상 부르면 됨)
  void tick(uint32_t now_ms);
  bool due() const;  // 세정할 때가 됨 (실패 뒤 대기 중이면 false)
  void requestNow() { force_ = true; }  // 시험·bring-up용: 다음 기회에 세정

  void onCleaned();  // 세정 끝 (측정 다시 시작까지 성공)
  void onFailed();   // 세정 실패 → kRetryAfterFailS 뒤 다시

  FanCleanRecord record() const;
  bool cleanedThisBoot() const { return cleaned_this_boot_; }
  // 저장할 값이 바뀌었으면 true 한 번 (읽고 지움)
  bool takeDirty() {
    const bool d = dirty_;
    dirty_ = false;
    return d;
  }

 private:
  uint8_t days_ = kDefaultDays;
  uint32_t last_epoch_ = 0;
  uint32_t since_s_ = 0;
  bool ever_ = false;
  uint32_t epoch_ = 0;
  uint32_t tick_ms_ = 0;
  uint32_t retry_wait_s_ = 0;  // 실패 뒤 남은 대기
  uint32_t unsaved_s_ = 0;
  bool cleaned_this_boot_ = false;
  bool force_ = false;
  bool dirty_ = false;
};

}  // namespace sensors
