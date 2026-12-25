// 장비 드라이버 → 펌웨어 통합 사이의 약속 (docs/dev-split.md §2).
// 장비 드라이버 세션이 채우고, 펌웨어 통합 세션이 ui::Snapshot·/api/status로 옮긴다.
// 필드를 지우거나 이름을 바꿀 때는 두 세션이 합의하고 docs/dev-split.md도 고친다. 추가는 자유.
#pragma once

#include <math.h>
#include <stdint.h>

namespace sensors {

enum class State : uint8_t { Missing, Warmup, Ok, Error };  // ui::SensorState와 같은 순서

enum Id : uint8_t { kSen68, kScd41, kSht45, kZe07, kCount };  // ui::SensorId와 같은 순서

// Error로 넘어가게 한 마지막 실패 (사용자 2026-12-25 "어떤 오류인지 확인할 수 있게"). ui::FaultKind와 같은 순서
//   Status = SEN68 상태 레지스터 오류 비트 (값은 유지), NoSignal = ZE07 프레임이 끊김
//   BadData = ZE07 바이트는 오는데 맞는 프레임이 없음
enum class FailKind : uint8_t { None, Nack, Crc, Timeout, Status, NoSignal, BadData };

// 예열·안정화가 따로 필요한 값 묶음 (REQ-SEN-17, DEC-SEN-10). ui::WarmId와 같은 순서
//   PM(1·2.5·4·10)·VOC·NOx·HCHO = SEN68, CO2 = SCD41, CO = ZE07. 온습도는 예열 없음
enum WarmId : uint8_t { kWarmPm, kWarmVoc, kWarmNox, kWarmHcho, kWarmCo2, kWarmCo, kWarmCount };

// millis 시각 표시 (0 = 없음이라 0이 되면 1로)
inline uint32_t warmStamp(uint32_t t) { return t ? t : 1; }

// 센서 값 화면의 raw 열 (REQ-UI-23): 센서가 보낸 정수 그대로
struct Raw {
  uint16_t sen68[9] = {};   // read_measured_values 9워드 (sensirion_data 순서)
  uint16_t scd41[3] = {};   // CO2, 온도 raw, 습도 raw
  uint16_t sht45[2] = {};   // 온도 raw, 습도 raw
  uint16_t ze07 = 0;        // 농도 High*256+Low
  uint32_t updated_ms[kCount] = {};  // 마지막 갱신 시각 (millis), 0 = 아직 없음
};

struct Readings {
  // 변환 값. 없으면 NAN (ui::Snapshot과 같은 이름·단위)
  float pm1 = NAN, pm25 = NAN, pm4 = NAN, pm10 = NAN;  // ug/m³ (SEN68)
  float voc_index = NAN, nox_index = NAN;              // 지수 (SEN68)
  float hcho_ppb = NAN;                                // ppb (SEN68)
  float co2_ppm = NAN;                                 // ppm (SCD41)
  float co_ppm = NAN;                                  // ppm (ZE07-CO)
  float temp_c = NAN, rh = NAN;                        // SHT45 값 (화면·API 대표 온습도는 bridge::pickTemperature, REQ-SEN-03)
  // SHT45 가열 뒤 보류 중 (메뉴 › 센서 기능, kSht45HoldMs = 5분): temp_c·rh NAN, 대표 온습도는 SHT45를 못 쓰는 것으로
  // (예열과 다름: 예열 중인 SHT45는 다른 센서로 넘기지 않음). 상태는 그대로 (오류 아님)
  bool sht45_held = false;
  float sen68_temp_c = NAN, sen68_rh = NAN;            // 오프셋 적용된 값. 비교용 + SHT45 없을 때 대표
  float scd41_temp_c = NAN, scd41_rh = NAN;

  State state[kCount] = {};     // 기본 Missing
  FailKind fault[kCount] = {};  // state가 Error일 때 그 원인 (SensorHub가 매 poll 채움). 그 밖엔 None
  uint32_t sen68_status = 0;    // SEN68 장치 상태 레지스터 (0 = 이상 없음)
  char scd41_variant[8] = "?";  // "SCD40"/"SCD41"/"SCD43"/"?" (get_sensor_variant)
  char sen68_product[16] = "";  // 제품명 ("SEN68")
  char sen68_serial[33] = "";
  uint64_t scd41_serial = 0, sht45_serial = 0;

  Raw raw;

  // SEN68 VOC 기록용 (사용자 2026-12-25, 24시간 시험에서 장기 평균을 쓸 수 있는지 보려고. 화면·/api/status엔 안 씀)
  //   read_measured_raw_values 0x0455 (v1.0 §4.8.11): Raw VOC·NOx ticks (uint16, 0xFFFF = 없음)
  //   get_voc_algorithm_state 0x6181 (v1.0 §4.8.28): 8바이트 그대로 (뜻은 문서에 없음 → 해석 안 함)
  uint16_t sen68_raw_voc = 0xFFFF, sen68_raw_nox = 0xFFFF;
  uint32_t sen68_raw_ms = 0;         // 마지막으로 읽은 시각 (millis), 0 = 아직 없음
  uint8_t sen68_voc_state[8] = {};
  uint32_t sen68_voc_state_ms = 0;   // 0 = 아직 없음

  // 예열 끝 시각 (millis, 0 = 예열 없음). 이때까지 값은 화면·API·기록에 안 냄 (bridge::applyWarmup)
  uint32_t warm_until_ms[kWarmCount] = {};
  // 학습(안정화) 끝 시각: 값은 내지만 경고 판정은 안 함 (VOC 1시간·NOx 6시간, SEN6x v1.0 Table 4)
  uint32_t learn_until_ms[kWarmCount] = {};
};

}  // namespace sensors
