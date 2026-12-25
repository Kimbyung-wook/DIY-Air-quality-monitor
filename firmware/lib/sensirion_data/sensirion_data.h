// SEN68·SCD41 측정값 응답 해석 (하드웨어 무관, native 테스트: test/test_sensirion_data)
//
// SEN68 read_measured_values (0x0467): 9워드 = 27바이트 (워드마다 CRC)
//   PM1, PM2.5, PM4, PM10 (uint16, /10 µg/m³), 습도 (int16, /100 %RH), 온도 (int16, /200 °C),
//   VOC 지수 (int16, /10), NOx 지수 (int16, /10), HCHO (uint16, /10 ppb)
//   값이 없으면 uint16 0xFFFF, int16 0x7FFF → NAN
//   (SEN6x 데이터시트 v1.0 Table 35로 순서·배율·무효값 확인 2026-12-03. 실물 미확인)
// SEN6x get_data_ready (0x0202): 1워드, 하위 바이트가 1이면 준비됨
// SCD4x read_measurement (0xEC05): CO2 ppm, 온도 raw, 습도 raw (3워드)
// SCD4x get_data_ready_status (0xE4B8): 하위 11비트가 0이 아니면 준비됨
//
// 바이트 버퍼(parse*)는 CRC까지 검사, 워드(*FromWords, *Ready)는 CRC를 이미 검사한 워드를 받는다
// (드라이버는 sensors::readWords가 CRC를 검사하므로 워드 함수를 쓴다).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace sensirion_data {

struct Sen68Values {
  float pm1, pm25, pm4, pm10;  // µg/m³
  float rh;                    // %RH
  float temp_c;                // °C
  float voc_index, nox_index;  // 1~500 (NOx는 시작 후 수 분간 값 없음)
  float hcho_ppb;              // ppb
};

struct Scd4xValues {
  uint16_t co2_ppm;  // 0이면 아직 유효한 값 아님
  float temp_c;
  float rh;
};

constexpr size_t kSen68Words = 9;
constexpr size_t kScd4xWords = 3;
constexpr size_t kSen68Bytes = kSen68Words * 3;
constexpr size_t kScd4xBytes = kScd4xWords * 3;

// data-ready 워드에서 '준비됨'을 나타내는 비트
constexpr uint16_t kSen6xDataReadyMask = 0x00FF;  // 하위 바이트
constexpr uint16_t kScd4xDataReadyMask = 0x07FF;  // 하위 11비트

inline bool sen6xReady(uint16_t w) { return (w & kSen6xDataReadyMask) != 0; }
inline bool scd4xReady(uint16_t w) { return (w & kScd4xDataReadyMask) != 0; }

// CRC 검사가 끝난 워드 해석 (w: kSen68Words / kScd4xWords개)
Sen68Values sen68FromWords(const uint16_t* w);
Scd4xValues scd4xFromWords(const uint16_t* w);

// CRC가 하나라도 틀리면 false (out은 건드리지 않음)
bool parseSen68(const uint8_t* buf, Sen68Values* out);
bool parseScd4x(const uint8_t* buf, Scd4xValues* out);
bool sen6xDataReady(const uint8_t* buf3, bool* ready);
bool scd4xDataReady(const uint8_t* buf3, bool* ready);

// SEN68 get_voc_algorithm_state 0x6181 8바이트 → VOC 원시값 이동평균·표준편차 (사용자 2026-12-25)
// ※ 형식은 추정: 데이터시트(v1.0 §4.8.28)에 뜻이 없음. Sensirion 공개 gas-index-algorithm의 get_states와 실측으로
//   앞 4바이트 = 평균, 뒤 4바이트 = 표준편차, 둘 다 빅엔디언 부호 있는 16.16 고정소수점, 평균에 20000
//   (VOC_SRAW_MINIMUM)을 더함. 예: 27676fe0003104a3 → 평균 30087.4, 편차 49.02 (같은 때 원시값 30043~30112)
// 원시 ticks와 같은 단위 (작을수록 VOC가 많음). 평균이 0~65535 밖이면 false (형식이 다르거나 상태가 이상)
constexpr float kVocSrawMinimum = 20000.0f;
bool vocStateMean(const uint8_t state[8], float* mean, float* stddev);

}  // namespace sensirion_data
