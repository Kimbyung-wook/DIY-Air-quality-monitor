// SEN68 (I2C 0x6B) 드라이버: PM1/2.5/4/10, 온습도, VOC·NOx 지수, HCHO
//
// 명령·대기 시간 출처: Sensirion 공식 python-i2c-sen68 1.5.1 (commands.py, SEN6x 데이터시트에서 생성)
//   get_product_name 0xD014 / get_serial_number 0xD033  20ms, 32바이트 ASCII (16워드)
//   set_temperature_offset_parameters 0x60B2  20ms, [offset int16 /200 °C, slope int16 /10000,
//                                             time_constant uint16 s, slot uint16 0..4], 측정 중에도 가능
//   start_continuous_measurement 0x0021  50ms, 측정 중이면 "효과 없음". 첫 값 약 1.1초 뒤
//   get_data_ready 0x0202  20ms, 1워드 (하위 바이트 = 준비됨)
//   read_measured_values (SEN68) 0x0467  20ms, 9워드 (sensirion_data::parseSen68)
//   read_device_status 0xD206  20ms, uint32 (2워드). 오류 비트는 읽어도 안 지워짐(sticky)
//     bit 4 팬 오류, 6 RH/T 오류, 7 가스(VOC/NOx) 오류, 10 HCHO 오류, 11 PM 오류 → 오류
//     bit 21 팬 속도 경고 → 경고만 (상태는 Ok 유지)
//   read_measured_raw_values 0x0455  20ms, 4워드 [RH, T, Raw VOC, Raw NOx] (v1.0 §4.8.11)
//   get_voc_algorithm_state 0x6181  20ms, 8바이트 (4워드, v1.0 §4.8.28). Set(같은 코드 + 인자)은 쓰지 않음
//     둘 다 기록용 (사용자 2026-12-25): 측정값을 먼저 읽은 뒤에만 (데이터 준비 플래그는 측정값 읽기로 지워짐).
//     실패해도 통신 통계에 세기만 하고 상태·재시도·재초기화·버스 복구에는 영향 없음
//   NOx 지수: 시작 후 10~11초 0x7FFF / HCHO: 전원 후 첫 측정 시작부터 60초 0xFFFF → Warmup
//
// 측정은 끄지 않는다 (DEC-SEN-04: VOC/NOx 알고리즘은 연속 측정 전제). stop_measurement(0x0104)는
// 아래 자동 팬 세정 동안에만 보낸다 (DEC-SEN-04의 정해진 예외).
//
// 자동 팬 세정 (REQ-SEN-13, DEC-SEN-07). 주기 판단은 SensorHub의 FanCleanSchedule, 여기는 순서만:
//   stop_measurement 0x0104 → 1400ms (데이터시트 v1.0 2026-10 §4.8.2: 실행 1400ms, 새 측정까지 1400ms 이상)
//   → start_fan_cleaning 0x5607 (idle에서만, 20ms. 팬 최대 속도 10초 뒤 자동 정지, 10초 이상 기다린 뒤 측정 시작 §4.8.23)
//   → kFanCleanWaitMs → start_continuous_measurement 0x0021 → 평소 Warmup 규칙 (NOx 0x7FFF 구간은 전원·리셋 뒤 최대 11초로만 명시, Table 35)
//   그동안 상태 Warmup, 값은 마지막 값 유지 (새로 읽지 않음). 실패는 평소처럼 3번 재시도 → 초기화부터
//   (초기화 순서가 측정을 다시 시작함). VOC 알고리즘 상태는 stop/start 사이에 유지됨 (v1.0 §4.8.28).
//   v1.0 확인(2026-12-03): NOx 알고리즘 상태 유지와 권장 세정 주기는 데이터시트에 문구 없음 → 실물 관찰.
//
// 센서 기능 (메뉴 › 센서 › 센서 기능, 0.4.1, 2초 누름으로만): 팬 청소 지금 (위 순서 그대로), 재부팅
//   재부팅: stop_measurement 0x0104 → 1400ms → device_reset 0xD304 (idle에서만, 실행 1200ms §4.8.22, 전원 재투입과 같음)
//   → 1200ms → 초기화 순서 처음부터 (제품명·시리얼·온도 오프셋 다시 보냄 → 측정 시작). 새로 켠 것과 같으니 예열 전체.
//   실패(NACK 3번)는 평소처럼 초기화부터 다시 → 측정은 언제나 다시 시작됨. 결과는 측정을 다시 시작한 뒤 Done
//
// 원격 제어 멈춤 (0.4.2 사용자 2026-12-27, 전원 변동 시험, POST /api/control sen68_stop/start, 최대 300초):
//   stop_measurement 0x0104 → 1400ms 뒤 측정 꺼짐 (팬·레이저·가스 히터 꺼짐 → 전류가 실제로 줆) → 다시 시작할 때까지 대기
//   → start_continuous_measurement 0x0021 → 팬 세정 뒤와 같은 예열 (PM 30초, VOC 상태 유지 §4.8.28).
//   멈춘 동안 상태 Warmup(의도된 멈춤: 오류·재시도·재초기화·data timeout 없음), PM은 예열로 가림, 가스 값은 마지막 값.
//   DEC-SEN-04의 예외 (팬 세정·재부팅과 같이 사람이 직접 시작한 것)
//
// 팬 상태 (sensors::FanState): 상태 레지스터 bit 21 속도 경고(상태는 Ok 유지), bit 4 팬 오류(0 RPM, Error).
//   측정 시작 뒤 첫 상태 읽기(kStatusEveryMs = 10초 뒤)까지는 모름 (팬이 도는 중이라 보지 않음)
#pragma once

#include "driver_base.h"
#include "sensirion_data.h"

namespace sensors {

class Sen68Driver : public DriverBase {
 public:
  static const uint8_t kAddr = 0x6B;
  // 보낸 명령의 응답·대기 중이 아님 (팬 세정·초기화 중이면 false, 주기 I2C 점검이 끼어들지 않게)
  bool quiet() const { return step_ == kIdle || step_ == kPaused || (step_ == kName && op_ == Op::None); }
  static const uint32_t kStatusErrorMask = (1ul << 4) | (1ul << 6) | (1ul << 7) | (1ul << 10) | (1ul << 11);
  static const uint32_t kStatusFanSpeedWarning = 1ul << 21;
  static const uint32_t kPollMs = 1000;        // 측정 읽기 주기 (센서 갱신 1초)
  static const uint32_t kNotReadyMs = 250;     // 준비 안 됐을 때 다시 묻기
  static const uint32_t kDataTimeoutMs = 5000; // 이 시간 동안 새 값 없으면 실패 1회
  static const uint32_t kStatusEveryMs = 10000;
  static const uint32_t kWarmupMaxMs = 120000; // NOx·HCHO가 이때까지 안 나와도 Ok로 (값은 NAN)
  // 값별 예열·학습 (REQ-SEN-17, DEC-SEN-10, SEN6x v1.0 2026-10). 새로 측정을 시작했을 때만
  static const uint32_t kPmWarmMs = 30000;        // Table 2 p.5 start-up time 30 s (측정 시작 → 안정)
  static const uint32_t kVocWarmMs = 60000;       // Table 4 p.7 SRAW_VOC <60 s (변화를 믿을 수 있을 때까지)
  static const uint32_t kVocLearnMs = 3600000;    // Table 4 p.7 VOC Index 사양까지 <1 h
  static const uint32_t kNoxWarmMs = 300000;      // Table 4 p.7 SRAW_NOx <300 s
  static const uint32_t kNoxLearnMs = 21600000;   // Table 4 p.7 NOx Index 사양까지 <6 h
  static const uint32_t kHchoWarmMs = 600000;     // Table 7 p.9 start-up time 10 min (사양 안으로)
  static const uint32_t kVocStateEveryMs = 60000;  // VOC 알고리즘 상태 읽기 주기 (기록용)
  static const uint8_t kProbeTries = 6;           // 시작 전 data ready 묻기 (250ms 간격 ≈ 1.3초, 측정 주기 1초보다 길게)

  Sen68Driver(I2cBus& bus, Readings& out) : bus_(bus), out_(out) {}

  void begin(uint32_t now);
  void poll(uint32_t now);

  // 온도 오프셋 (°C). 측정 중에도 적용됨. 다음 poll에서 전송
  void setTempOffset(float c);
  float tempOffset() const { return offset_c_; }
  bool fanSpeedWarning() const { return (out_.sen68_status & kStatusFanSpeedWarning) != 0; }

  // 자동 팬 세정 시작 (SensorHub가 주기에 맞춰 부름). 측정 중(Ok)이고 다른 동작이 없을 때만 true.
  // manual = 메뉴 '팬 청소 지금': 측정 순서 안이면 예열·상태 오류 중에도 받음
  bool startFanCleaning(uint32_t now, bool manual = false);
  bool fanCleaning() const { return op_ == Op::Clean; }
  // 재부팅 (메뉴). 측정 순서 안이고 다른 동작이 없을 때만 true
  bool startReset(uint32_t now);
  bool resetting() const { return op_ == Op::Reset; }
  // 원격 제어 멈춤. 측정 순서 안이고 다른 동작이 없을 때만 true. resume은 멈춘 중이면 측정을 다시 시작 (아니면 아무 일 없음)
  bool startPause(uint32_t now);
  void resume(uint32_t now);
  bool paused() const { return op_ == Op::Pause; }
  // 측정을 실제로 멈춤 (stop 명령을 보냄, 다시 시작 명령 전)
  bool stopped() const { return step_ == kPaused; }
  // 동작(팬 청소·재부팅)을 받을 수 있음: 측정 순서 안 (초기화·실패 대기 중이 아님), 다른 동작 없음
  bool canStartOp() const { return op_ == Op::None && inMeasureLoop(); }
  enum class CleanResult : uint8_t { None, Done, Failed };
  // 세정이 끝났으면 결과 한 번 (읽고 지움)
  CleanResult takeCleanResult() {
    const CleanResult r = clean_result_;
    clean_result_ = CleanResult::None;
    return r;
  }
  // 재부팅 결과 한 번 (읽고 지움): Done = 측정을 다시 시작함
  CleanResult takeResetResult() {
    const CleanResult r = reset_result_;
    reset_result_ = CleanResult::None;
    return r;
  }
  // 측정 시작 뒤 상태 레지스터를 한 번이라도 읽음 (false = 팬 상태 모름)
  bool statusKnown() const { return status_known_; }
  static const uint32_t kStopWaitMs = 1400;  // v1.0 §4.8.2
  static const uint32_t kFanCleanWaitMs = 10500;  // 10초 + 여유
  static const uint32_t kResetWaitMs = 1200;      // device_reset 실행 시간 (v1.0 §4.8.22)

 private:
  enum Step : uint8_t {
    kName, kNameRead, kSerial, kSerialRead, kOffset, kProbe, kProbeRead, kStart, kStarted,
    kIdle, kReadyRead, kValues, kValuesRead, kStatusRead, kOffsetDone,
    kRaw, kRawRead, kVocState, kVocStateRead,  // 측정값 다음 기록용 읽기 (실패해도 측정에 영향 없음)
    // 여기부터 동작 (측정 순서 밖)
    kCleanStop, kCleanFan, kCleanStart,
    kResetStop, kResetCmd, kResetWait,
    kPauseStop, kPaused, kPauseStart
  };
  enum class Op : uint8_t { None, Clean, Reset, Pause };
  bool inMeasureLoop() const { return step_ >= kIdle && step_ < kCleanStop; }
  void beginOp(uint32_t now);  // 미뤄 둔 동작을 첫 단계로
  void extraDone(uint32_t now);  // 기록용 읽기 끝: 측정값 읽은 시각 + kPollMs에 다음 측정
  void clearValues() override;
  void restart() override;
  void readValues(uint32_t now);
  void apply(const sensirion_data::Sen68Values& v);
  void measureFail(uint32_t now, Xfer x);
  void cleanFail(uint32_t now, Xfer x);
  bool sendOffset();
  // poll의 단계별 몫 (명령 순서·대기는 단계 표 그대로)
  void pollIdent(uint32_t now);
  void pollStart(uint32_t now);
  void pollMeasure(uint32_t now);
  void pollExtra(uint32_t now);
  void pollOp(uint32_t now);
  void pollPause(uint32_t now);

  I2cBus& bus_;
  Readings& out_;
  Step step_ = kName;
  float offset_c_ = 0.0f;
  bool offset_pending_ = false;
  uint32_t start_ms_ = 0;      // 측정 시작 명령 시각
  // 시작 전에 이미 측정 중이었는지 (ESP만 재시작, 센서 전원은 그대로) → 아니면 새로 켠 것: 예열 (DEC-SEN-10)
  bool fresh_ = true;
  bool after_clean_ = false;  // 팬 세정 뒤 다시 시작: PM만 예열 (VOC 상태는 유지 §4.8.28)
  uint8_t probe_n_ = 0;
  void setWarm(uint32_t now);
  uint32_t last_data_ms_ = 0;  // 마지막 새 값 (또는 시작) 시각
  uint32_t next_status_ms_ = 0;
  uint32_t values_ms_ = 0;      // 마지막 측정값 읽은 시각
  uint32_t next_voc_state_ms_ = 0;
  Op op_ = Op::None;
  bool resume_ = false;  // 멈춘 중 다시 시작 요청
  bool op_pending_ = false;  // 받았지만 측정 한 주기(약 80ms)가 끝나 kIdle이 되면 시작
  CleanResult clean_result_ = CleanResult::None;
  CleanResult reset_result_ = CleanResult::None;
  bool status_known_ = false;
};

}  // namespace sensors
