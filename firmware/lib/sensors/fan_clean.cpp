#include "fan_clean.h"

namespace sensors {

void FanCleanSchedule::begin(const FanCleanRecord& rec, uint8_t days, uint32_t now_ms) {
  last_epoch_ = rec.last_epoch;
  since_s_ = rec.since_s;
  ever_ = rec.ever || rec.last_epoch != 0;
  setDays(days);
  epoch_ = 0;
  tick_ms_ = now_ms;
  retry_wait_s_ = 0;
  unsaved_s_ = 0;
  cleaned_this_boot_ = false;
  force_ = false;
  dirty_ = false;
}

void FanCleanSchedule::setDays(uint8_t days) {
  days_ = days > kMaxDays ? kMaxDays : days;
}

void FanCleanSchedule::tick(uint32_t now_ms) {
  const uint32_t whole = (now_ms - tick_ms_) / 1000;
  if (whole == 0) return;
  tick_ms_ += whole * 1000;
  since_s_ += whole;
  if (epoch_) epoch_ += whole;
  retry_wait_s_ = retry_wait_s_ > whole ? retry_wait_s_ - whole : 0;
  unsaved_s_ += whole;
  if (unsaved_s_ >= kSaveEveryS) {
    unsaved_s_ = 0;
    dirty_ = true;
  }
}

void FanCleanSchedule::setClock(uint32_t epoch_s, uint32_t now_ms) {
  if (!epoch_s) return;
  tick(now_ms);
  // tick_ms_는 now_ms보다 최대 999ms 앞섬 → 그만큼 빼서 tick_ms_ 시점 시각으로
  epoch_ = epoch_s - (now_ms - tick_ms_) / 1000;
  if (cleaned_this_boot_ && last_epoch_ == 0) {
    last_epoch_ = epoch_ - since_s_;  // 시각 전에 세정한 것을 거꾸로 계산
    dirty_ = true;
  }
}

bool FanCleanSchedule::due() const {
  if (retry_wait_s_) return false;
  if (force_) return true;
  return days_ != 0 && since_s_ >= static_cast<uint32_t>(days_) * 86400ul;  // 0 = 끔 (계속 청소하지 않게)
}

void FanCleanSchedule::onCleaned() {
  since_s_ = 0;
  last_epoch_ = epoch_;  // 모르면 0, 시각을 받으면 setClock에서 채움
  cleaned_this_boot_ = true;
  ever_ = true;
  force_ = false;
  retry_wait_s_ = 0;
  unsaved_s_ = 0;
  dirty_ = true;
}

void FanCleanSchedule::onFailed() {
  force_ = false;
  retry_wait_s_ = kRetryAfterFailS;
}

FanCleanRecord FanCleanSchedule::record() const {
  FanCleanRecord r;
  r.last_epoch = last_epoch_;
  r.since_s = since_s_;
  r.ever = ever_;
  return r;
}

}  // namespace sensors
