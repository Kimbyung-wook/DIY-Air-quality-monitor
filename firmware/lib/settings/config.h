// 기기 설정 (NVS에 한 덩어리로 저장). 하드웨어 무관, native 테스트: test/test_settings
//
// 저장 형식 (버전 있음, 필드 추가·삭제에 안전):
//   "AQCF" | 형식 버전 u8 | 본문 길이 u16 | 본문 = [태그 u8, 길이 u8, 값...]* | CRC32 (앞 전체)
//   모르는 태그는 건너뛰고, 없는 태그는 기본값. 값이 범위 밖이면 그 필드만 기본값으로 (sanitize)
//   필드별 태그·형식·범위·API 키는 아래 설정 필드 표 kFields 한 곳 (C6)
// 쓰기 지연 (플래시 수명): 바뀐 뒤 3초 조용하면 저장, 저장 사이 최소 30초. 토큰·Wi-Fi·허브 주소는 바로 (flush)
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "settings_model.h"  // ui::Settings (터치·화면 배치 의존 없음)

namespace cfg {

constexpr uint8_t kFormatVersion = 1;
constexpr size_t kMaxBlob = 640;

// 화면 칩 설정 값 번호 (tft_panel·tft_invert 공통 0 = 자동)
constexpr int kTftAuto = 0;
// 원격 제어 허용 remote_mode (0.4.2 사용자 2026-12-27 "지금은 허용으로 해서 너가 먼저 시험해봐. 그리고 나중에 금지인 펌웨어로 바꾸자"):
// 안 정함(메뉴에서 누른 적 없음) = 빌드 기본값 AQ_REMOTE_DEFAULT_ALLOW (없으면 0 = 금지, env:esp32_ota_remote만 1).
// 안 정함은 그대로 저장되므로 시험 펌웨어의 '허용'이 NVS에 굳지 않음 → 일반 펌웨어를 올리면 저절로 금지
constexpr int kRemoteUnset = 0, kRemoteDeny = 1, kRemoteAllow = 2;
#ifndef AQ_REMOTE_DEFAULT_ALLOW
#define AQ_REMOTE_DEFAULT_ALLOW 0
#endif
constexpr int kTftIli9341 = 1, kTftSt7789 = 2;        // tft_panel
constexpr int kTftInvertOff = 1, kTftInvertOn = 2;    // tft_invert

struct Config {
  ui::Settings ui;                    // 화면·고도·경고 기준 (메뉴에서 편집)
  float sen68_temp_offset_c = 0.0f;   // kTempOffsetRange -10 ~ 10 (케이스 발열 보정, 실측 필요)
  char hub_host[16] = "";             // /api/subscribe IPv4, "" = 등록 없음
  uint16_t hub_port = 0;
  char token[33] = "";                // API 토큰 (16진수 32자), "" = 아직 없음
  char wifi_ssid[33] = "";            // "" = Wi-Fi 설정 없음 → 설정 모드
  char wifi_pass[65] = "";
  // 옛 전압 보정 배율 kVoltScaleRange 0.8 ~ 1.2 (0.4.1까지). 0.4.2부터 쓰지 않음: 부팅 때 migrateVoltScale이 한 번
  // v5_offset_mv·v33_offset_mv로 옮기고 1로 (저장 태그 12·13은 남김: 옛 펌웨어로 내려가도 읽히게). API에 없음
  float v5_scale = 1.0f;
  float v33_scale = 1.0f;
  int tz_offset_min = 540;            // 시간대 (분, -720 ~ 840, 15 단위). 취침 판정·화면 시각 (API로만 변경)
  // 보정 오프셋 (0.4.2 사용자 2026-12-27: 일반 메뉴 '보정'에서 편집, 보정 값 = 센서 값 + 오프셋). 모두 기본 0
  int v5_offset_mv = 0;               // 5V 전압 kVoltOffsetRange -500 ~ 500 mV (멀티미터 실측 − 표시값)
  int v33_offset_mv = 0;              // 3.3V 전압
  float sht45_temp_offset_c = 0.0f;   // kTempOffsetRange -10 ~ 10 (SEN68은 위 sen68_temp_offset_c: 센서에 명령)
  float scd41_temp_offset_c = 0.0f;
  float sht45_rh_offset = 0.0f;       // kRhOffsetRange -20 ~ 20 %RH
  float sen68_rh_offset = 0.0f;
  float scd41_rh_offset = 0.0f;
  int co2_offset_ppm = 0;             // kCo2OffsetRange -500 ~ 500 ppm
  float pm_offset_ugm3 = 0.0f;        // kPmOffsetRange -50 ~ 50 µg/m³ (PM1·2.5·4·10 공통)
  int hcho_offset_ppb = 0;            // kHchoOffsetRange -100 ~ 100 ppb
  float co_offset_ppm = 0.0f;         // kCoOffsetRange -10 ~ 10 ppm. VOC·NOx 지수는 오프셋 없음
  // 측정 설정 (0.4.2 사용자 2026-12-27 "설정 가능한 것들은 런타임 때에 설정 가능하도록"): 바꾸면 바로 적용 (TFT만 재부팅)
  int volt_sample_ms = 100;           // 전압 표본 간격 kVoltSampleChoices 100·200·500·1000
  int v5_low_mv = 4600;               // 5V 낮음 경고 kV5LowRange 4000 ~ 5000 (10 단위)
  int v33_low_mv = 3200;              // 3.3V 범위 경고 아래 kV33LowRange 3000 ~ 3300
  int v33_high_mv = 3400;             //               위 kV33HighRange 3300 ~ 3600. 늘 v33_low_mv < v33_high_mv (sanitize·API)
  int sht45_period_s = 2;             // SHT45 측정 간격 kSht45PeriodChoices 1·2·5·10·30
  int i2c_patrol_s = 60;              // 주기 I2C 점검 kPatrolChoices 10·30·60·300
  int i2c_patrol_fast_ms = 500;       // 문제 때 빠른 점검 kPatrolFastChoices 500·1000·5000
  bool scd41_recover = true;          // SCD41 빠른 복구 켬
  int tft_panel = kTftAuto;           // 화면 칩 kTftAuto·kTftIli9341·kTftSt7789 (재부팅 때, 빌드 강제값 우선)
  int tft_invert = kTftAuto;          // 색 반전 kTftAuto·kTftInvertOff·kTftInvertOn
  // 화면 칩 바꾼 뒤 확인 (API에 없음, app/tft_ctl): 0 없음 / 1 바꿈 요청 (다음 부팅이 첫 시도) / 2 시도 중 (확인 대기)
  int tft_try = 0;
  int tft_prev_panel = kTftAuto;      // 되돌릴 값
  int tft_prev_invert = kTftAuto;
  // 원격 제어 허용 (개발자 메뉴 '원격 제어', 0.4.2): kRemoteUnset·kRemoteDeny·kRemoteAllow. 지금 허용인지는 remoteAllowed().
  // 기기 메뉴에서만 바꿈 (GET /api/settings에는 보이지만 POST로는 못 바꿈), 공장 초기화하면 안 정함
  int remote_mode = kRemoteUnset;
};

// POST /api/control을 받는지: 메뉴에서 정한 값, 안 정함이면 빌드 기본값
inline bool remoteAllowed(const Config& c, bool build_default = AQ_REMOTE_DEFAULT_ALLOW != 0) {
  return c.remote_mode == kRemoteUnset ? build_default : c.remote_mode == kRemoteAllow;
}

// 허브 길을 쓰는지 (push·구독·허브 요청): 메뉴의 '허브 연결'(hub_enabled)이 켜져 있고, SmartThings 직결만 고른 게 아닐 때.
// 직결은 SDK 붙인 빌드에서만 → SDK 없는 펌웨어는 직결을 골라 저장했어도 허브로 동작 (저장값 hub_enabled는 안 바꿈)
#if defined(AQ_ST_SDK) && AQ_ST_SDK
constexpr bool kStSdkBuilt = true;
#else
constexpr bool kStSdkBuilt = false;
#endif
inline bool hubActive(const Config& c, bool sdk_built = kStSdkBuilt) {
  return c.ui.hub_enabled && !(sdk_built && c.ui.st_mode == ui::kStModeDirect);  // 직결 + 직결 끔도 허브로 안 넘어감
}

// 소수 설정 범위 (sanitize·API 검사가 같이 씀). 정수 범위는 settings_model.h의 ui::k*Range
struct FloatRange {
  float min, max;
};
constexpr FloatRange kTempOffsetRange{-10.0f, 10.0f};  // sen68_temp_offset_c
constexpr FloatRange kVoltScaleRange{0.8f, 1.2f};      // v5_scale·v33_scale
constexpr FloatRange kRhOffsetRange{-20.0f, 20.0f};    // *_rh_offset (%RH)
constexpr FloatRange kPmOffsetRange{-50.0f, 50.0f};    // pm_offset_ugm3
constexpr FloatRange kCoOffsetRange{-10.0f, 10.0f};    // co_offset_ppm
constexpr ui::NumberRange kVoltOffsetRange{-500, 500, 1};  // v5_offset_mv·v33_offset_mv
constexpr ui::NumberRange kCo2OffsetRange{-500, 500, 1};   // co2_offset_ppm
constexpr ui::NumberRange kHchoOffsetRange{-100, 100, 1};  // hcho_offset_ppb
constexpr ui::NumberRange kV5LowRange{4000, 5000, 10};     // v5_low_mv
constexpr ui::NumberRange kV33LowRange{3000, 3300, 10};    // v33_low_mv
constexpr ui::NumberRange kV33HighRange{3300, 3600, 10};   // v33_high_mv
constexpr ui::NumberRange kTftChoiceRange{0, 2, 1};        // tft_panel·tft_invert
constexpr ui::NumberRange kRemoteModeRange{0, 2, 1};       // remote_mode

// 고를 수 있는 값 목록 (목록 밖이면 기본값)
struct IntChoices {
  const int* v;
  uint8_t n;
  bool has(int x) const {
    for (uint8_t i = 0; i < n; ++i)
      if (v[i] == x) return true;
    return false;
  }
};
constexpr int kVoltSampleList[] = {100, 200, 500, 1000};
constexpr int kSht45PeriodList[] = {1, 2, 5, 10, 30};
constexpr int kPatrolList[] = {10, 30, 60, 300};
constexpr int kPatrolFastList[] = {500, 1000, 5000};
constexpr IntChoices kVoltSampleChoices{kVoltSampleList, 4};
constexpr IntChoices kSht45PeriodChoices{kSht45PeriodList, 5};
constexpr IntChoices kPatrolChoices{kPatrolList, 4};
constexpr IntChoices kPatrolFastChoices{kPatrolFastList, 3};

// 설정 필드 표 (C6): 저장(TLV)·범위 고치기(sanitize)·API GET/POST가 이 표 하나를 따른다.
// 표 순서 = GET /api/settings JSON 키 순서. 저장은 태그 오름차순 (표 순서와 무관, NVS 형식 불변)
//   Wire  저장 형식 (필드 C 형식에서 자동): bool → u8, int → i16, uint16_t → u16, uint8_t → u8, float → f32,
//         char[N] → 문자열, uint8_t[N] → N바이트
//   Json  API 형식: Bool·Int(범위·칸)·Hhmm("HH:MM", 범위·칸)·Float(범위, 소수 dec자리)는 표대로,
//         Special은 api.cpp가 손으로 (thresholds·subscribe·main_layout·main_rows·temp_source_mode·wifi_ssid), None은 API에 없음
// 경고 기준(태그 0x20+)은 표 밖에서 손으로
enum class Wire : uint8_t { None, Bool8, U8, I16, U16, F32, Str, Bytes };
enum class Json : uint8_t { None, Bool, Int, Hhmm, Float, Special, Choice };  // Choice = int, choices 목록 안의 값만

struct FieldSpec {
  uint8_t tag;                    // TLV 태그 (0 = 저장 안 함: 표 밖에서 손으로)
  Wire wire;
  uint16_t offset;                // Config 안 위치
  uint16_t size;                  // 바이트 (Str은 버퍼 크기, 끝 '\0' 포함)
  const char* key;                // JSON 키 (nullptr = API에 없음)
  Json json;
  const ui::NumberRange* range;   // Int·Hhmm
  const FloatRange* frange;       // Float
  uint8_t decimals;               // Float GET 소수 자릿수
  const IntChoices* choices;      // Choice
};

extern const FieldSpec kFields[];
extern const size_t kFieldCount;

// JSON 키로 찾기 (없으면 nullptr)
const FieldSpec* findField(const char* key);

// 필드 값 참조 (형식은 f.wire에 맞춰 부를 것: Bool8 → bool, I16 → int, U16 → uint16_t, U8 → uint8_t,
// F32 → float, Str → char, Bytes → uint8_t)
template <class T>
inline T& fieldRef(Config& c, const FieldSpec& f) {
  return *reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(&c) + f.offset);
}
template <class T>
inline const T& fieldRef(const Config& c, const FieldSpec& f) {
  return *reinterpret_cast<const T*>(reinterpret_cast<const uint8_t*>(&c) + f.offset);
}

// 범위 밖 필드를 기본값으로 고친다. 고친 것이 있으면 true
bool sanitize(Config* c);

// 옛 전압 배율 → 오프셋 (0.4.2, 부팅 때 설정을 읽은 직후 한 번). 배율이 1이 아닌 채널만:
//   5V = 5000 × (배율 − 1), 3.3V = 3300 × (배율 − 1) mV 반올림 (±500으로 자름), 옮긴 뒤 배율 1.
//   배율이 1이 되므로 다시 불러도 바뀌지 않음 (두 번 적용 없음). 옮긴 것이 있으면 true (저장할 것)
constexpr int kV5NominalMv = 5000;
constexpr int kV33NominalMv = 3300;
bool migrateVoltScale(Config* c);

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
