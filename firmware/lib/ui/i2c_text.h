// I2C 상태/설정 화면 문구 (하드웨어 무관, native 시험: test_ui. 글자 폭 겹침은 test_render)
//   사용자 2026-12-26: "장비 이름 뒤로 옮겨주고 … O SHT45 (ID 0x44)", "시리얼 표기도 … 통일",
//   "장치 연결(예상) : 2(3) 개", "장치 연결과 버스 복구는 같은 행으로 합쳐줘."
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace ui {

// 장치 연결 수, 오른쪽 복구 글자와 겹치지 않는 가장 긴 꼴 (글꼴 14 실측: 복구 0~99회와 999+는 1, 100~999회는 2):
//   0 "장치 연결(예상) : 2(3) 개" (원문) / 1 "장치 연결(예상): 2(3)개" / 2 "장치 연결(예상):2(3)개"
constexpr int kI2cCountForms = 3;
inline void formatI2cCount(char* buf, size_t n, int found, int expected, int form) {
  static const char* const f[kI2cCountForms] = {"장치 연결(예상) : %d(%d) 개", "장치 연결(예상): %d(%d)개", "장치 연결(예상):%d(%d)개"};
  snprintf(buf, n, f[form < 0 ? 0 : (form >= kI2cCountForms ? kI2cCountForms - 1 : form)], found, expected);
}

// 버스 복구 횟수 (같은 줄 오른쪽): "복구 0회" … "복구 999회", 1000 이상 "복구 999+"
inline void formatI2cRecover(char* buf, size_t n, uint32_t recoveries) {
  if (recoveries >= 1000) snprintf(buf, n, "복구 999+");
  else snprintf(buf, n, "복구 %lu회", static_cast<unsigned long>(recoveries));
}

// 센서 줄 이름: "SHT45 (ID 0x44)"
inline void formatI2cName(char* buf, size_t n, const char* name, uint8_t addr) {
  snprintf(buf, n, "%s (ID 0x%02X)", name, addr);
}

// 예상 밖 주소 (이름 없음): "알 수 없음 (ID 0x3C)", 여럿이면 "알 수 없음 (ID 0x3C·0x50·0x77)"
inline void formatI2cUnknown(char* buf, size_t n, const uint8_t* addrs, int count) {
  if (n == 0) return;
  snprintf(buf, n, "알 수 없음 (ID ");
  for (int i = 0; i < count; ++i) {
    char a[8];
    snprintf(a, sizeof a, "%s0x%02X", i ? "·" : "", addrs[i]);
    strncat(buf, a, n - strlen(buf) - 1);
  }
  strncat(buf, ")", n - strlen(buf) - 1);
}

// 센서 줄 둘째 줄: 세 센서 같게 "시리얼 XXXX" (못 읽었으면 "시리얼 못 읽음").
// 센서가 알려 준 변종·제품명(model)이 기대한 이름과 다르면 "SCD40 감지, 시리얼 …" + 반환 true (붉은색)
inline bool formatI2cSerial(char* buf, size_t n, const char* expected_name, const char* model, const char* serial) {
  const char* s = (serial != nullptr && serial[0] != '\0') ? serial : nullptr;
  const bool odd = model != nullptr && model[0] != '\0' && expected_name != nullptr && strcmp(model, expected_name) != 0;
  if (odd) snprintf(buf, n, "%s 감지, 시리얼 %s", model, s ? s : "못 읽음");
  else snprintf(buf, n, "시리얼 %s", s ? s : "못 읽음");
  return odd;
}

}  // namespace ui
