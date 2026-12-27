// 보정 화면 (메뉴 › 센서 › 보정, 사용자 2026-12-27)의 항목 표: 이름·단위·한 칸·범위.
// 보정 값 = 센서 값 + 오프셋. 하드웨어 무관, native 시험: test/test_menu
#pragma once

#include <math.h>
#include <stdint.h>

namespace ui {

// 목록 순서 (분류: 전압 / SHT45 / SEN68 / SCD41 / ZE07-CO, 경계는 layout::kOffsetGroupFirst). VOC·NOx 지수는 오프셋 없음
enum class OffsetItem : uint8_t { V5, V33, Sht45Temp, Sht45Rh, Pm, Sen68Temp, Sen68Rh, Hcho, Co2, Scd41Temp, Scd41Rh, Co, kCount };
constexpr int kOffsetItems = static_cast<int>(OffsetItem::kCount);

struct OffsetInfo {
  const char* label;  // 목록 줄
  const char* title;  // 편집 화면 제목
  const char* unit;        // 센서 값·보정 값
  int decimals;
  const char* off_unit;    // 오프셋 (전압만 값과 다름: V / mV)
  int off_decimals;
  float step, limit;       // 오프셋 한 칸, 범위 ±limit
  const char* note[2];     // 편집 화면 안내 (없으면 nullptr)
};

inline const OffsetInfo& offsetInfo(int i) {
  static const OffsetInfo k[kOffsetItems] = {
      {"전체 5V", "전체 5V 보정", "V", 3, "mV", 0, 1, 500, {nullptr, nullptr}},
      {"센서 3.3V", "센서 3.3V 보정", "V", 3, "mV", 0, 1, 500, {nullptr, nullptr}},
      {"온도", "SHT45 온도 보정", "°C", 1, "°C", 1, 0.1f, 10, {nullptr, nullptr}},
      {"습도", "SHT45 습도 보정", "%RH", 1, "%RH", 1, 0.5f, 20, {nullptr, nullptr}},
      {"PM (전체)", "PM 보정", "ug/m³", 1, "ug/m³", 0, 1, 50, {"위 값은 PM2.5입니다", "PM1·PM4·PM10도 같이 바뀝니다"}},
      {"온도", "SEN68 온도 보정", "°C", 1, "°C", 1, 0.1f, 10, {nullptr, nullptr}},
      {"습도", "SEN68 습도 보정", "%RH", 1, "%RH", 1, 0.5f, 20, {nullptr, nullptr}},
      {"HCHO", "HCHO 보정", "ppb", 1, "ppb", 0, 1, 100, {nullptr, nullptr}},
      {"CO2", "CO2 오프셋", "ppm", 0, "ppm", 0, 10, 500, {"센서 자체 보정(FRC)은 따로:", "메뉴 > CO2 보정"}},
      {"온도", "SCD41 온도 보정", "°C", 1, "°C", 1, 0.1f, 10, {nullptr, nullptr}},
      {"습도", "SCD41 습도 보정", "%RH", 1, "%RH", 1, 0.5f, 20, {nullptr, nullptr}},
      {"CO", "CO 보정", "ppm", 1, "ppm", 1, 0.1f, 10, {"경고는 보정 전 값도 함께 봄", nullptr}},
  };
  return k[i >= 0 && i < kOffsetItems ? i : 0];
}

inline const char* offsetGroupLabel(int g) {
  static const char* const k[] = {"전압", "SHT45", "SEN68", "SCD41", "ZE07-CO"};
  return g >= 0 && g < 5 ? k[g] : "?";
}

// 오프셋 값 묶음 (단위는 off_unit). 저장은 cfg::Config 필드: 옮기기는 main.cpp
struct Offsets {
  float v[kOffsetItems] = {};
};

inline int offsetCount(const Offsets& o) {
  int n = 0;
  for (float v : o.v) n += v != 0.0f ? 1 : 0;
  return n;
}

// 화면에 보일 보정 값. 센서 값이 없으면 NAN. 전압은 mV를 V로, 온도 밖은 0 미만 없음, 습도는 100까지
inline float offsetApplied(int i, float raw, float off) {
  if (isnan(raw)) return NAN;
  const OffsetItem it = static_cast<OffsetItem>(i);
  const bool volt = it == OffsetItem::V5 || it == OffsetItem::V33;
  const bool temp = it == OffsetItem::Sht45Temp || it == OffsetItem::Sen68Temp || it == OffsetItem::Scd41Temp;
  const bool rh = it == OffsetItem::Sht45Rh || it == OffsetItem::Sen68Rh || it == OffsetItem::Scd41Rh;
  const float v = raw + (volt ? off / 1000.0f : off);
  if (temp) return v;
  if (v < 0.0f) return 0.0f;
  return rh && v > 100.0f ? 100.0f : v;
}

// 한 칸(mult 칸) 옮긴 값. 소수 첫째 자리로 맞추고 범위에서 멈춤
inline float stepOffset(int i, float v, int dir, int mult) {
  const OffsetInfo& o = offsetInfo(i);
  const float nv = roundf((v + static_cast<float>(dir * mult) * o.step) * 10.0f) / 10.0f + 0.0f;  // +0: "-0" 없앰
  return nv < -o.limit ? -o.limit : (nv > o.limit ? o.limit : nv);
}

}  // namespace ui
