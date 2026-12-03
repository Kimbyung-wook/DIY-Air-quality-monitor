// 화면 표시 로직 (하드웨어 무관, native 단위 테스트: test/test_ui)
//
// - 등급: PM2.5·PM10 환경부 기준, CO2 (1000ppm 이하 좋음)
// - 밝기: lux → 백라이트 밝기 (로그 스케일) + 완만한 전환
// - 화면 켜짐: PIR·엔코더 입력, 30초 유지, 취침 모드, 상시 켜기
// - 값 표시 형식: 없는 값(NaN)은 "--"
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ui {

// --- 등급 ------------------------------------------------------------------

enum class Grade : uint8_t { Unknown, Good, Moderate, Bad, VeryBad };

// 환경부 기준은 정수 구간이라 반올림 후 판정: 좋음 0~15, 보통 16~35, 나쁨 36~75, 매우나쁨 76~
Grade gradePm25(float ugm3);
// 좋음 0~30, 보통 31~80, 나쁨 81~150, 매우나쁨 151~
Grade gradePm10(float ugm3);
// 좋음 ~1000, 보통 ~2000 (환기 필요), 나쁨 ~5000, 매우나쁨 5000 초과 (프로젝트 기준)
Grade gradeCo2(float ppm);

const char* gradeLabel(Grade g);     // "좋음" "보통" "나쁨" "매우나쁨" "--"
uint16_t gradeColor565(Grade g);     // TFT RGB565 색

// --- 밝기 ------------------------------------------------------------------

constexpr float kMinBrightness = 0.05f;
constexpr float kDefaultBrightness = 0.6f;  // 조도 센서가 없거나 오류일 때

// lux를 0.05~1.0 밝기로. log10(lux) 기준 꺾은선: 1lux 5%, 10lux 10%, 100lux 40%,
// 500lux 70%, 1000lux 이상 100%. offset은 설정 메뉴 '밝기 보정' (-0.3~+0.3 정도).
float luxToBrightness(float lux, float offset = 0.0f);

// 1차 저역 통과로 밝기를 천천히 따라간다 (시정수 tau_ms). 첫 호출은 목표값으로 바로 시작.
class BrightnessSmoother {
 public:
  explicit BrightnessSmoother(uint32_t tau_ms = 1500) : tau_ms_(tau_ms) {}
  float update(float target, uint32_t now_ms);
  float value() const { return value_; }

 private:
  uint32_t tau_ms_;
  float value_ = 0.0f;
  uint32_t last_ms_ = 0;
  bool started_ = false;
};

// 밝기(0~1) → LEDC 듀티 (bits 해상도). 0 이하는 0 (완전히 끔).
uint32_t brightnessToDuty(float brightness, uint8_t bits = 10);

// --- 화면 켜짐 -----------------------------------------------------------

struct ScreenPolicy {
  uint32_t timeout_ms = 30000;  // 마지막 입력 후 유지 시간
  bool sleep_mode = false;      // 취침 모드: 아주 어두우면 PIR로는 켜지지 않음
  float sleep_lux = 3.0f;       // 취침 모드 기준 (실측 후 조정)
  bool always_on = false;       // 상시 켜기 (유선 USB 전원)
};

class ScreenPower {
 public:
  explicit ScreenPower(ScreenPolicy p = ScreenPolicy()) : p_(p) {}
  void setPolicy(const ScreenPolicy& p) { p_ = p; }
  const ScreenPolicy& policy() const { return p_; }

  // PIR 감지. lux는 화면이 꺼진 상태에서 잰 값 (NaN이면 취침 판정 안 함).
  void onMotion(uint32_t now_ms, float lux);

  // 엔코더 회전·누름. 화면이 꺼져 있었으면 켜기만 하고 true (= 입력을 화면 전환에 쓰지 말 것).
  // 취침 모드여도 사람이 직접 조작한 것이라 켠다.
  bool onUserInput(uint32_t now_ms);

  // 주기적으로 호출. 유지 시간이 지나면 끈다.
  void update(uint32_t now_ms);

  bool isOn() const { return on_; }

 private:
  void wake(uint32_t now_ms);

  ScreenPolicy p_;
  bool on_ = false;
  uint32_t last_activity_ms_ = 0;
};

// --- 값 표시 형식 ------------------------------------------------------

// v를 소수점 decimals자리로. NaN·무한대는 "--". 버퍼가 작으면 잘라서 끝에 '\0'.
void formatFixed(char* buf, size_t n, float v, int decimals);

// 가동 시간: "45s", "12m", "3h12m", "2d3h"
void formatUptime(char* buf, size_t n, uint32_t seconds);

// 허브가 window_ms 안에 /api/status를 폴링했으면 연결 OK
bool hubOnline(uint32_t now_ms, bool ever_polled, uint32_t last_poll_ms, uint32_t window_ms = 120000);

}  // namespace ui
