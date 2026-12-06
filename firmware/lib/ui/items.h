// 메인 화면 측정 항목 (UI_DESIGN.md §3.1). 순서 = 메인 2열 5행 격자 (왼쪽→오른쪽, 위→아래)
//   온도 습도 / PM1 CO2 / PM2.5 CO / PM10 VOC / NOx HCHO
// 그래프 화면의 좌우 스와이프도 이 순서를 따른다.
#pragma once

#include <math.h>
#include <stdint.h>

#include "snapshot.h"

namespace ui {

enum ItemId : uint8_t { kTemp, kRh, kPm1, kCo2, kPm25, kCo, kPm10, kVoc, kNox, kHcho, kItemCount };

struct ItemInfo {
  const char* label;
  const char* unit;  // 화면 글꼴에 있는 글자만 (UI_DESIGN §2: µ 대신 u, DEC-UI-34)
  int decimals;
  float min_span;    // 그래프 세로축 최소 폭 (값이 거의 같아도 선이 위아래로 튀지 않게)
};

inline const ItemInfo& itemInfo(int id) {
  static const ItemInfo kInfo[kItemCount] = {
      {"온도", "°C", 1, 1.0f},     {"습도", "%RH", 1, 5.0f},  {"PM1", "ug/m³", 1, 10.0f},
      {"CO2", "ppm", 0, 100.0f},   {"PM2.5", "ug/m³", 1, 10.0f}, {"CO", "ppm", 1, 2.0f},
      {"PM10", "ug/m³", 1, 10.0f}, {"VOC", "지수", 0, 20.0f},   {"NOx", "지수", 0, 10.0f},
      {"HCHO", "ppb", 0, 20.0f},
  };
  static const ItemInfo kUnknown = {"?", "", 0, 1.0f};
  return (id >= 0 && id < kItemCount) ? kInfo[id] : kUnknown;
}

// 메인 항목의 예열 묶음 (온도·습도는 없음 = -1)
inline int itemWarmId(int id) {
  switch (id) {
    case kPm1: case kPm25: case kPm10: return kWarmPm;
    case kCo2: return kWarmCo2;
    case kCo: return kWarmCo;
    case kVoc: return kWarmVoc;
    case kNox: return kWarmNox;
    case kHcho: return kWarmHcho;
    default: return -1;
  }
}
// 예열 남은 초 (0 = 예열 아님), 학습 중
inline int itemWarmLeft(const Snapshot& s, int id) {
  const int w = itemWarmId(id);
  return w < 0 ? 0 : s.warm_left_s[w];
}
inline bool itemLearning(const Snapshot& s, int id) {
  const int w = itemWarmId(id);
  return w >= 0 && s.learning[w];
}

inline float itemValue(const Snapshot& s, int id) {
  switch (id) {
    case kTemp: return s.temp_c;
    case kRh: return s.rh;
    case kPm1: return s.pm1;
    case kCo2: return s.co2_ppm;
    case kPm25: return s.pm25;
    case kCo: return s.co_ppm;
    case kPm10: return s.pm10;
    case kVoc: return s.voc_index;
    case kNox: return s.nox_index;
    case kHcho: return s.hcho_ppb;
    default: return NAN;
  }
}

}  // namespace ui
