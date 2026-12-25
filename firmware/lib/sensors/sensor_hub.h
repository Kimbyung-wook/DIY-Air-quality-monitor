// 센서 네 개를 묶어 sensors::Readings를 채운다 (docs/dev-split.md §2 '실제 API').
//
//   sensors::SensorHub hub(i2c_bus, &ze07_stream);   // 보드: src/sensors/arduino_sensors.h
//   hub.begin(millis());
//   loop: hub.poll(millis());   // 막지 않음. 10ms마다 불러도 됨 (I2C 거래는 poll당 장치마다 최대 1번)
//         const sensors::Readings& r = hub.readings();
//
// 측정 주기: SEN68 1초, SCD41 30초(저전력, 5초마다 준비 확인), SHT45 2초, ZE07 1초(센서가 보냄)
// 평균은 하지 않는다 (센서 값 그대로). 평균·이력은 통합 쪽.
#pragma once

#include "fan_clean.h"
#include "scd41_driver.h"
#include "sensor_actions.h"
#include "sen68_driver.h"
#include "sht45_driver.h"
#include "ze07_driver.h"

namespace sensors {

struct HubConfig {
  bool scd41_low_power = true;                          // false = 5초 주기 (메뉴 scd41_fast)
  bool scd41_asc = true;                                // SCD41 ASC 켬 (메뉴 scd41_asc). 부팅·재초기화마다 보냄
  uint32_t ze07_preheat_ms = Ze07Driver::kDefaultPreheatMs;
  uint16_t altitude_m = 0;                              // SCD41 설치 고도
  float sen68_temp_offset_c = 0.0f;                     // SEN68 온도 오프셋 (보통 음수: 케이스 발열)
  uint32_t recovery_min_interval_ms = 10000;            // 버스 9펄스 복구 최소 간격
  // SEN68 자동 팬 세정 (REQ-SEN-13·15). 둘 다 통합 쪽 NVS에서 읽어 넣음
  uint8_t fan_clean_days = FanCleanSchedule::kDefaultDays;  // 0~30, 0 = 자동 청소 끔
  FanCleanRecord fan_clean;                                 // 마지막 세정 epoch·세정 뒤 누적 가동시간
};

// 기기 정보 화면·/api/info `fan_clean`용
struct FanCleanInfo {
  uint32_t last_epoch;  // 0 = 모름
  uint32_t since_s;     // 세정 뒤 누적 가동시간
  bool ever;            // false = "기록 없음"
  uint8_t days;         // 설정 주기
  bool running;         // 지금 세정 중 (약 12초)
  uint32_t done;        // 이번 부팅 세정 횟수
  uint32_t failed;      // 이번 부팅 실패 횟수
};

// 스캔 화면의 예상 장치 (DES-HW-04): 드라이버 주소 상수 그대로, 화면 순서 SHT45 · SCD41 · SEN68
constexpr int kExpectedI2cCount = 3;
constexpr uint8_t kExpectedI2cAddrs[kExpectedI2cCount] = {Sht45Driver::kAddr, Scd41Driver::kAddr, Sen68Driver::kAddr};
inline bool isExpectedI2cAddr(uint8_t a) {
  for (int i = 0; i < kExpectedI2cCount; ++i)
    if (kExpectedI2cAddrs[i] == a) return true;
  return false;
}

// REQ-UI-25 I2C ID 스캔 결과
struct I2cDeviceInfo {
  uint8_t addr;
  const char* name;  // "SHT45" 등
  bool found;        // 주소 응답 (드라이버가 동작 중이면 ping 없이 true)
  State state;       // 드라이버 상태
  char id[48];       // 식별 결과 (예: "SCD41 시리얼 1A2B3C4D5E6F"), 없으면 ""
};

struct I2cScanResult {
  static const int kMaxFound = 16;
  uint8_t found[kMaxFound];  // 응답한 주소 (0x08~0x77, 오름차순)
  int n_found;               // 응답한 주소 수 (kMaxFound를 넘을 수 있음)
  I2cDeviceInfo expected[kExpectedI2cCount];  // kExpectedI2cAddrs 순서: 0x44 SHT45, 0x62 SCD41, 0x6B SEN68
  uint32_t recoveries;       // 부팅 후 버스 복구 횟수
};

// 예상 밖 주소 설명 ("SHT4x 주소 B형?" 등, 모르면 "예상 밖 장치")
const char* describeI2cAddr(uint8_t addr);

// 주기 I2C 점검 (기록용, 사용자 2026-12-25): kI2cPatrolMs마다 알려진 주소(kExpectedI2cAddrs)에 주소만 보내 ACK 확인,
// SDA·SCL은 읽기만. 모든 드라이버가 응답을 기다리지 않을 때만 (끼어들지 않음). 결과는 센서 상태·재시도·버스 복구·
// 통신 통계(DriverStats)에 섞지 않고 따로 셈. /api/info "i2c_scan"
constexpr uint32_t kI2cPatrolMs = 60000;
struct I2cPatrol {
  uint32_t runs = 0;
  uint32_t last_ms = 0;                   // 마지막 점검 millis (runs 0이면 의미 없음)
  uint32_t ack[kExpectedI2cCount] = {};   // kExpectedI2cAddrs 순서 누적
  uint32_t nack[kExpectedI2cCount] = {};
  uint32_t sda_low = 0, scl_low = 0;      // 쉬는 버스에서 선이 LOW였던 횟수
  bool last_ack[kExpectedI2cCount] = {};  // 마지막 결과
  bool lines_known = false;               // 선 읽기를 지원하는 버스
  bool last_sda_high = false, last_scl_high = false;
  uint32_t deferred = 0;                  // 드라이버가 바빠 미룬 poll 횟수 (점검이 계속 밀리는지 보려고)
};

typedef void (*StateListener)(Id id, State from, State to, void* ctx);

class SensorHub {
 public:
  // ze07이 nullptr이면 ZE07은 계속 Missing
  SensorHub(I2cBus& i2c, ByteStream* ze07, const HubConfig& cfg = HubConfig());

  void begin(uint32_t now_ms);
  void poll(uint32_t now_ms);
  const Readings& readings() const { return r_; }

  // 설정 (값은 통합 쪽 NVS에 저장, 부팅 때 HubConfig나 이 함수로 넣음)
  void setAltitude(uint16_t m);
  void setSen68TempOffset(float c);
  // SCD41 FRC: 되돌리기 어려운 동작 → 메뉴 확인·API 호출로만 부를 것. 결과는 frcResult()
  FrcRequest forceRecalibration(uint16_t ref_ppm, uint32_t now_ms);
  const FrcResult& frcResult() const { return scd41_.frcResult(); }

  // SEN68 자동 팬 세정 (REQ-SEN-13·15). 주기가 되면 poll 안에서 SEN68이 Ok일 때 저절로 시작
  void setFanCleanDays(uint8_t days) { fan_.setDays(days); }
  // 허브 시각 (DEC-NET-02): 시각을 받을 때마다 epoch_s(UTC 초)와 그때의 millis. 0이면 무시
  void setClock(uint32_t epoch_s, uint32_t now_ms) { fan_.setClock(epoch_s, now_ms); }
  FanCleanInfo fanClean() const;
  // 저장할 세정 기록이 바뀌었으면 true + *out (세정 직후, 일시를 거꾸로 채웠을 때, 가동 1시간마다)
  bool takeFanCleanSave(FanCleanRecord* out);
  // 시험·bring-up: 주기와 상관없이 다음 기회(SEN68 Ok)에 세정
  void requestFanCleaning() { fan_.requestNow(); }

  // 센서 기능 (메뉴 › 센서 › 센서 기능, sensor_actions.h). 2초 누름으로만 부를 것 (REQ-SYS-05), 자동 실행 없음.
  // 한 번에 하나 (자동 팬 청소·FRC와도 겹치지 않음). 실패해도 측정은 다시 시작됨
  bool actionAvailable(Action a) const;
  bool startAction(Action a, uint32_t now_ms);
  const ActionStatus& actionStatus() const { return action_; }
  FanState fanState() const;
  uint32_t sht45HoldLeftMs(uint32_t now_ms) const { return sht45_.holdLeftMs(now_ms); }
  // SCD41 측정 간격 (true = 5초, false = 30초 저전력)·ASC. 바뀌면 측정을 멈추고 다시 시작
  void setScd41Fast(bool fast);
  void setScd41Asc(bool on);
  bool scd41Fast() const { return !scd41_.lowPower(); }
  // 화면용 (main이 채워 화면에 넘김)
  FunctionsView functionsView(uint32_t now_ms) const;

  // 주소 스캔 (막음: 최대 112번 ping, 100kHz에서 수십 ms). 동작 중인 센서 주소는 ping하지 않음
  I2cScanResult scanI2c();

  // 상태가 바뀔 때마다 poll 안에서 불림 (예: Ok → Error면 이벤트 푸시)
  void setStateListener(StateListener fn, void* ctx) {
    listener_ = fn;
    listener_ctx_ = ctx;
  }

  Sen68Driver& sen68() { return sen68_; }
  Scd41Driver& scd41() { return scd41_; }
  Sht45Driver& sht45() { return sht45_; }
  Ze07Driver& ze07() { return ze07_; }
  uint32_t recoveries() const { return recoveries_; }
  const I2cPatrol& i2cPatrol() const { return patrol_; }

 private:
  State current(Id id) const;

  I2cBus& i2c_;
  HubConfig cfg_;
  Readings r_;
  Sen68Driver sen68_;
  Scd41Driver scd41_;
  Sht45Driver sht45_;
  Ze07Driver ze07_;
  StateListener listener_ = nullptr;
  void* listener_ctx_ = nullptr;
  uint32_t last_recovery_ms_ = 0;
  bool recovered_once_ = false;
  uint32_t recoveries_ = 0;
  FanCleanSchedule fan_;
  uint32_t fan_done_ = 0;
  uint32_t fan_failed_ = 0;
  ActionStatus action_;
  uint32_t now_ms_ = 0;  // 마지막 poll 시각 (actionAvailable의 SHT45 가열 간격 판단)
  void finishAction(bool ok, uint16_t detail, uint32_t now);
  void pollAction(uint32_t now);
  I2cPatrol patrol_;
  uint32_t patrol_due_ = 0;
  void patrolI2c(uint32_t now);
};

}  // namespace sensors
