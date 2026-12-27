// 화면 한 장을 그리는 데 필요한 값 묶음. 없는 측정값은 NAN.
// /api/status JSON과 같은 이름을 쓴다 (docs/spec/design.md DES-NET-03 예시).
#pragma once

#include <math.h>
#include <stdint.h>

#include "log_view.h"

namespace ui {

enum class SensorState : uint8_t { Missing, Warmup, Ok, Error };

enum SensorId : uint8_t { kSen68, kScd41, kSht45, kZe07, kSensorCount };
// 오류 원인 (sensors::FailKind와 같은 순서, 사용자 2026-12-25 "어떤 오류인지 확인할 수 있게")
enum class FaultKind : uint8_t { None, Nack, Crc, Timeout, Status, NoSignal, BadData };

// 예열·학습이 따로 있는 값 묶음 (REQ-SEN-17, DEC-SEN-10). sensors::WarmId와 같은 순서
enum WarmId : uint8_t { kWarmPm, kWarmVoc, kWarmNox, kWarmHcho, kWarmCo2, kWarmCo, kWarmCount };

inline const char* sensorName(int id) {
  static const char* const kNames[kSensorCount] = {"SEN68", "SCD41", "SHT45", "ZE07-CO"};
  return (id >= 0 && id < kSensorCount) ? kNames[id] : "?";
}

// 대표 온습도(temp_c·rh)를 준 센서 (REQ-SEN-03): SHT45가 없음·오류면 SEN68, 그것도 못 쓰면 SCD41
enum class TempSource : uint8_t { None, Sht45, Sen68, Scd41 };

// /api/status "temp_source" 값 (None = null)
inline const char* tempSourceKey(TempSource t) {
  switch (t) {
    case TempSource::Sht45: return "sht45";
    case TempSource::Sen68: return "sen68";
    case TempSource::Scd41: return "scd41";
    default: return nullptr;
  }
}

// 메인 화면 온도·습도 타일 이름 옆 표시 (SHT45·없음이면 빈 문자열 = 표시 안 함)
inline const char* tempSourceLabel(TempSource t) {
  switch (t) {
    case TempSource::Sen68: return "SEN68";
    case TempSource::Scd41: return "SCD41";
    default: return "";
  }
}

inline const char* sensorStateLabel(SensorState s) {
  switch (s) {
    case SensorState::Ok: return "정상";
    case SensorState::Warmup: return "예열 중";
    case SensorState::Error: return "오류";
    default: return "없음";
  }
}

struct Snapshot {
  float pm1 = NAN, pm25 = NAN, pm4 = NAN, pm10 = NAN;
  float voc_index = NAN, nox_index = NAN;
  float hcho_ppb = NAN;
  float co2_ppm = NAN;
  float co_ppm = NAN;
  float temp_c = NAN, rh = NAN;  // 대표 온습도 (보통 SHT45, temp_source 참고)
  TempSource temp_source = TempSource::None;

  // 센서별 온습도 (센서 값 화면, REQ-UI-23). SEN68 온도는 설정 오프셋이 센서 안에서 적용된 값
  float sht45_temp_c = NAN, sht45_rh = NAN;
  float sen68_temp_c = NAN, sen68_rh = NAN;
  float scd41_temp_c = NAN, scd41_rh = NAN;
  uint32_t sen68_status = 0;  // SEN68 장치 상태 레지스터 (0 = 이상 없음)

  // 전압 (PIN_ADC_5V·PIN_ADC_3V3_SENSOR 분압, 무시 중이면 NAN). 최저·최고는 부팅 후 또는 무시를 푼 뒤
  float v5 = NAN, v5_min = NAN, v5_max = NAN;
  float v3v3_sensor = NAN, v3v3_min = NAN, v3v3_max = NAN;

  float v5_pin_mv = NAN, v3v3_pin_mv = NAN;  // ADC 핀 전압 (센서 값 화면 raw 열)

  bool wifi_connected = false;
  int wifi_rssi = 0;
  bool hub_online = false;
  char ip[16] = "--";
  char ssid[33] = "";
  char mac[18] = "--";          // STA MAC "48:AF:F3:6F:F9:D0" (Wi-Fi 화면, REQ-UI-43)
  bool ap_active = false;       // Wi-Fi 설정 모드 (AP)
  char ap_pass[9] = "";       // 설정 모드 AP 비밀번호 (DEC-SEC-01)
  bool ap_secret_visible = false;  // 비밀번호·QR 표시 중 (1분)
  int ap_secret_seconds = 0;
  char ap_name[12] = "";        // "AQMON-1A2B"
  int ap_seconds_left = -1;     // 설정 모드가 닫히기까지 (-1 = 닫히지 않음)
  uint32_t uptime_s = 0;
  bool time_synced = false;     // 확정 시각 (허브·화면, DEC-NET-02). 추정이면 false
  bool time_estimated = false;  // 저장된 마지막 시각으로 시작한 추정 (꺼져 있던 시간만큼 늦음, 사용자 2026-12-26). epoch는 채움
  uint32_t epoch = 0;           // UTC 초 (모르면 0)
  bool time_from_hub = false;   // 지금 시각을 허브가 맞춤 (false = 시각 설정 화면에서 직접 맞췄거나 모름). 안내 문구용

  // 점검 기록 (메뉴 기타 › 점검 기록, 사용자 2026-12-26). evlog::View와 같은 뜻, main이 옮겨 담음 (ui는 lib/evlog를 모름)
  LogState log_state = LogState::Off;  // 꺼짐 / 기록 중 / 중지됨 (전원을 껐다 켜도 이어짐)
  uint16_t log_session = 0;        // 지금(꺼짐이면 마지막) 회차
  bool log_fs_ok = false;          // 저장 공간을 쓸 수 있음 (false면 "저장 불가", 시작·기록 보기·삭제 없음)
  uint32_t log_records = 0;        // 저장된 건수
  uint32_t log_bytes = 0, log_cap_bytes = 0;  // 쓴 크기·한도 (용량 %)
  uint32_t log_started_epoch = 0;  // 기록 시작 시각 (UTC, 모르면 0)
  uint32_t log_run_s = 0;          // 기록 시간
  uint32_t log_last_epoch = 0;     // 마지막으로 저장된 시각 (UTC, 없으면 0): 시각을 모를 때 시각 설정 화면의 처음 값

  SensorState sensors[kSensorCount] = {};  // 기본 Missing. 값 하나라도 예열 중이면 Warmup (bridge::applyWarmup)
  // 값을 무시하는 항목 (ui::IgnoreBit, bridge::applyIgnore가 채움). 그 값들은 NAN·raw 없음·예열 없음.
  // sensors[]·fault[]는 드라이버 상태 그대로이므로, 화면·API는 sensorIgnored를 먼저 볼 것
  uint8_t ignored = 0;
  bool sensorIgnored(int id) const { return id >= 0 && id < kSensorCount && ((ignored >> id) & 1u) != 0; }
  FaultKind fault[kSensorCount] = {};      // 드라이버 상태가 Error일 때 원인 (그 밖엔 None)
  // 예열 남은 초 (0 = 끝). 그동안 그 값들은 NAN (화면 "예열 2:30", API null, 기록·경고 없음)
  uint16_t warm_left_s[kWarmCount] = {};
  // 학습 중 (VOC 1시간·NOx 6시간): 값은 내지만 흐리게, 경고 판정 안 함
  bool learning[kWarmCount] = {};
  // 복사본을 가짐: 원본 Readings가 사라져도 안전 (0.4.1 2026-12-27, 가리키기만 해서 /api/info가 깨졌음)
  char scd41_variant[8] = "?";             // "SCD41" 등 (get_sensor_variant)
  char sen68_product[16] = "";

  // 센서가 보낸 정수 그대로 (센서 값 화면 raw 열, REQ-UI-23). sensors::Raw와 같은 배치
  uint16_t raw_sen68[9] = {};  // PM1 PM2.5 PM4 PM10 RH T VOC NOx HCHO (read_measured_values 순서)
  uint16_t raw_scd41[3] = {};  // CO2, 온도, 습도
  uint16_t raw_sht45[2] = {};  // 온도, 습도
  uint16_t raw_ze07 = 0;       // High*256+Low
  bool raw_valid[kSensorCount] = {};
  // SEN68 VOC 원시값 이동평균 (센서 값 화면, 사용자 2026-12-25). 원시 ticks 단위, 작을수록 VOC 많음.
  // 상태를 못 읽었거나 3분 넘게 갱신이 없거나 풀 수 없으면 NAN (bridge::applyVocMean, 형식은 추정)
  float voc_raw_mean = NAN;
  int32_t voc_raw_now = -1;  // 지금 원시 VOC ticks (비교용), -1 = 없음 (같은 3분 기준)
  const char* panel = "?";                 // TFT 컨트롤러 이름 (기기 정보 화면)
  const char* fw_version = "?";
  // 여유 RAM (바이트, 0.3.2부터 8비트 힙 = MALLOC_CAP_INTERNAL|8BIT: malloc·Wi-Fi·lwIP·OTA가 쓰는 내부 RAM.
  // 예전 ESP.getFreeHeap()은 IRAM 32비트 전용 힙까지 세서 실제보다 컸음). free_psram은 PSRAM 보드만
  uint32_t free_heap = 0, free_psram = 0;
  uint32_t heap_total = 0;  // 8비트 힙 전체 (heap_caps_get_total_size, 같은 기준). 기기 정보 "(전체 …)"
  // 여유 RAM 24시간 최소·최대 (B9, 바이트, free_heap과 같은 기준, 0 = 아직 없음). 켠 지 24시간 전이면 켠 뒤 값. main이 채움
  uint32_t free_heap_min_24h = 0, free_heap_max_24h = 0;

  bool demo = false;  // 화면 배치 확인용 가짜 값이면 상태바에 "데모" 표시
};

}  // namespace ui
