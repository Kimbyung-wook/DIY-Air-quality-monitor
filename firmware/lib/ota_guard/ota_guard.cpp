#include "ota_guard.h"

#include <stdio.h>
#include <string.h>

namespace otag {
namespace {
void set(char* dst, const char* v) { snprintf(dst, kVerLen, "%s", v != nullptr ? v : ""); }
// 저장된 이름은 kVerLen에서 잘렸을 수 있음
bool same(const char* a, const char* v) { return strncmp(a, v, kVerLen - 1) == 0; }

void confirmed(Record* r, const char* v) {
  if (same(r->current, v)) return;
  set(r->previous, r->current);
  set(r->current, v);
}
}  // namespace

bool onBoot(Record* r, const char* version, bool pending) {
  const Record old = *r;
  if (pending) {
    set(r->trial, version);
  } else {
    // 시험하던 펌웨어가 있는데 지금은 다른 확정된 펌웨어 = 되돌아옴
    if (r->trial[0] != '\0' && !same(r->trial, version)) set(r->reverted, r->trial);
    r->trial[0] = '\0';
    confirmed(r, version);  // USB로 올린 펌웨어도 여기서 기록
  }
  return memcmp(&old, r, sizeof old) != 0;
}

void onConfirm(Record* r, const char* version) {
  confirmed(r, version);
  r->trial[0] = '\0';
  r->reverted[0] = '\0';
}

bool Gate::ready(uint32_t now_ms, bool wifi_wanted, bool wifi_connected) {
  if (!wifi_connected) {
    up_ = false;
  } else if (!up_) {
    up_ = true;
    since_ = now_ms;
  }
  if (now_ms < kMinUpMs) return false;
  return !wifi_wanted || (up_ && now_ms - since_ >= kWifiHoldMs);
}

}  // namespace otag
