#include "app/clock_save_ctl.h"

#include <Arduino.h>

#include "app/clock_drift_ctl.h"
#include "app/parts.h"
#include "net/net.h"
#include "net_logic.h"
#include "storage/storage.h"

namespace app {

namespace {

net::ClockSaver g_clock_saver;

void onClockSet(uint32_t before, uint32_t after, net::ClockSource src) {
  part::evlog().onClockSet(before, after, src, millis());
  if (src != net::ClockSource::Estimated) g_clock_saver.force();  // 맞춘 직후 저장 (복원한 추정값은 이미 저장된 값)
}

}  // namespace

void clockSaveBegin(uint32_t build_epoch) {
  netio::setClockListener(onClockSet);  // 점검 기록 '시각 맞춤'
  {
    // 전원을 껐다 켜서 시계가 없으면 저장된 마지막 시각으로 추정 시작 (점검 기록 '추정 시각으로 시작')
    const uint32_t saved = storage::loadLastEpoch();
    if (saved != 0) g_clock_saver.wrote(saved, millis());  // 같은 값을 다시 쓰지 않게
    netio::restoreClock(saved, build_epoch);
  }
  netio::setBeforeRestart(saveClockNow);
}

void pollClockSave(uint32_t now) {
  const uint32_t e = netio::epochNow();
  if (!g_clock_saver.due(e, now)) return;
  if (!storage::saveLastEpoch(e)) Serial.println("[time] 마지막 시각 저장 실패");
  g_clock_saver.wrote(e, now);  // 실패해도 10분 뒤 다시 (매 loop 쓰기 시도 막기)
}

void saveClockNow() {  // 메뉴 재부팅·OTA 끝·포털 저장 재시작 직전
  g_clock_saver.force();
  pollClockSave(millis());
  clockDriftSaveNow();  // 시계 밀림 학습 값도 (바뀌었으면)
}

}  // namespace app
