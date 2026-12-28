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

bool wifiEvidence(WifiEv ev, uint32_t x) {
  switch (ev) {
    case WifiEv::Connected:
    case WifiEv::GotIp: return true;
    case WifiEv::ScanDone: return x == 0;  // 찾은 AP 0개도 성공
    case WifiEv::Disconnected: return x == 201 || x == 202 || x == 203 || x == 204 || x == 15;
    default: return false;
  }
}

bool onBoot(Record* r, const char* version, bool pending, bool* reverted_now) {
  const Record old = *r;
  if (reverted_now != nullptr) *reverted_now = false;
  if (pending) {
    set(r->trial, version);
  } else {
    // 시험하던 펌웨어가 있는데 지금은 다른 확정된 펌웨어 = 되돌아옴
    if (r->trial[0] != '\0' && !same(r->trial, version)) {
      set(r->reverted, r->trial);
      r->notice = true;
      if (reverted_now != nullptr) *reverted_now = true;
    }
    r->trial[0] = '\0';
    confirmed(r, version);  // USB로 올린 펌웨어도 여기서 기록
  }
  return memcmp(&old, r, sizeof old) != 0;
}

void onConfirm(Record* r, const char* version) {
  confirmed(r, version);
  r->trial[0] = '\0';
  r->reverted[0] = '\0';
  r->notice = false;
}

bool Gate::ready(uint32_t now_ms, bool memory_ok, bool wifi_wanted) {
  const bool ok = memory_ok && (wifi_ok_ || !wifi_wanted);
  if (!ok) {
    run_ = false;
    return false;
  }
  if (!run_) {
    run_ = true;
    since_ = now_ms;
  }
  return now_ms - since_ >= kHoldMs;
}

}  // namespace otag
