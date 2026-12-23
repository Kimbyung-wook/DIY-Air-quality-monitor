// 화면 없이 센서 연결 점검 (env:esp32_sensortest, NodeMCU-32S, 시리얼만). 메인 펌웨어와 따로 빌드됨.
// 손납땜 중 배선 확인용 (2026-12-21). 안내: docs/bringup-sensor-test.md
//
// 올리기 (USB, COM8): BOOT 누른 채 EN을 눌렀다 떼고 BOOT도 뗌 → 업로드 (esptool --before no_reset, platformio.ini)
//   pio run -e esp32_sensortest -t upload
//   pio device monitor -e esp32_sensortest        (115200)
// 메인 펌웨어로 돌아가기: pio run -e esp32 -t upload (같은 방법). 설정(NVS)·기록(LittleFS)은 건드리지 않음
//
// 부팅 때 한 번: I2C 버스 점검(풀업, 붙잡힘이면 9펄스 복구)·스캔·ID (i2c_probe, 읽기 전용)
// 그 뒤 2초마다 한 블록: 버스 복구(매번: 선 상태 → SCL 9펄스 + STOP → Wire 다시 시작, 2026-12-21 사용자 요청)·
//   주소 직접 응답(0x44·0x62·0x6B), I2C 주소 3개, SHT45, SCD41, SEN68, ZE07, 전압 2개, 맨 끝 한 줄 요약.
// 항목마다 OK / 없음 / 이상 한 단어 + 값 (예열 중이면 OK 뒤에 "(예열 중)").
//
// 보내는 명령: 측정 시작·중지, 값 읽기, ID 읽기, 휘발성 설정(SCD41 고도 0·ASC, 전원을 끄면 원래대로)뿐.
// FRC·공장 초기화·persist_settings·팬 세정·설정 저장은 보내지 않음 (팬 세정 주기 30일, 새 기록이라 이번엔 안 돌아감)
#include <Arduino.h>
#include <math.h>

#include "i2c_probe.h"
#include "pins.h"
#include "sensors/arduino_sensors.h"

namespace {

constexpr uint32_t kBlockMs = 2000;

sensors::SensorHub* g_hub = nullptr;
uint32_t g_start_ms = 0;
uint32_t g_last_block_ms = 0;
sensors::WireBus g_bus(Wire, PIN_I2C_SDA, PIN_I2C_SCL);  // 블록마다 버스 복구용 (같은 Wire, 같은 핀)
uint32_t g_recover_n = 0, g_recover_fail = 0;

// 매 블록 버스 복구: 복구 전 SDA·SCL 선 상태를 보이고, SCL 9펄스(SDA가 LOW인 동안) + STOP 뒤 Wire 다시 시작
void busRecoverEveryBlock() {
  const int sda = digitalRead(PIN_I2C_SDA), scl = digitalRead(PIN_I2C_SCL);
  const bool ok = g_bus.recover();
  ++g_recover_n;
  if (!ok) ++g_recover_fail;
  Serial.printf("버스   복구 전 SDA %s SCL %s → 복구 %s (누적 %lu번, 실패 %lu번)%s\n", sda ? "HIGH" : "LOW",
                scl ? "HIGH" : "LOW", ok ? "OK" : "실패(SDA LOW 그대로)", static_cast<unsigned long>(g_recover_n),
                static_cast<unsigned long>(g_recover_fail),
                (!sda || !scl) ? "  ← 선이 LOW: 풀업·납땜 브리지·센서가 버스를 잡음" : "");
}

// 선 자체 점검: Wire를 잠깐 놓고 내부 풀업·풀다운을 번갈아 걸어 읽음 (2026-12-23 사용자: 아무것도 안 꽂아도 버스오류)
//   풀업 HIGH·풀다운 LOW = 선이 떠 있음 (아무것도 안 꽂힘, 외부 풀업 없음 → I2C 응답 없음이 정상)
//   풀다운에도 HIGH    = 외부 풀업 있음 (센서 보드가 꽂힘)
//   풀업에도 LOW       = 무언가 선을 GND로 당김 (납땜 브리지·GND와 닿음·장치가 잡음)
const char* lineWord(bool up, bool down) {
  if (!up) return "GND로 붙음";
  if (down) return "외부 풀업 있음";
  return "떠 있음(연결 없음)";
}
void lineTest() {
  Wire.end();
  int up[2], down[2];
  const int pins[2] = {PIN_I2C_SDA, PIN_I2C_SCL};
  for (int i = 0; i < 2; ++i) {
    pinMode(pins[i], INPUT_PULLUP);
    delay(2);
    up[i] = digitalRead(pins[i]);
    pinMode(pins[i], INPUT_PULLDOWN);
    delay(2);
    down[i] = digitalRead(pins[i]);
    pinMode(pins[i], INPUT);
  }
  Serial.printf("선     SDA(GPIO%d) %s, SCL(GPIO%d) %s  [풀업/풀다운에서 읽은 값 SDA %d/%d SCL %d/%d]\n", PIN_I2C_SDA,
                lineWord(up[0], down[0]), PIN_I2C_SCL, lineWord(up[1], down[1]), up[0], down[0], up[1], down[1]);
  // 이어서 busRecoverEveryBlock()이 Wire를 다시 시작함
}

// 주소에 직접 물어봄 (드라이버와 별개. ACK만 확인, 명령 없음)
void rawPing() {
  static const uint8_t kAddr[] = {0x44, 0x62, 0x6B};
  static const char* kName[] = {"SHT45", "SCD41", "SEN68"};
  Serial.print("응답  ");
  for (int i = 0; i < 3; ++i) {
    Wire.beginTransmission(kAddr[i]);
    const uint8_t e = Wire.endTransmission();
    Serial.printf(" 0x%02X %s %s(%u),", kAddr[i], kName[i], e == 0 ? "ACK" : (e == 2 ? "NACK" : "버스오류"), e);
  }
  Serial.println("  (NACK = 그 주소에 아무도 답하지 않음. 선이 떠 있으면 버스오류로 나올 수 있음)");
}

// OK / 없음 / 이상 (예열은 OK + 표시)
const char* word(sensors::State s) {
  switch (s) {
    case sensors::State::Ok:
    case sensors::State::Warmup: return "OK";
    case sensors::State::Error: return "이상";
    default: return "없음";
  }
}
const char* warmNote(sensors::State s) { return s == sensors::State::Warmup ? " (예열 중)" : ""; }

// 값 하나 ("--" = 아직 없음)
void val(const char* name, float v, int dec, const char* unit) {
  Serial.printf(" %s ", name);
  if (isnan(v))
    Serial.print("--");
  else
    Serial.print(v, dec);
  Serial.print(unit);
}

struct Volt {
  const char* name;
  int pin;
  float lo, hi;  // 정상 범위 (레일 전압)
  float v;       // 환산 V (분압기 없으면 NAN)
  const char* w;
};

void readVolt(Volt* x) {
  uint32_t sum = 0;
  for (int i = 0; i < 16; ++i) sum += analogReadMilliVolts(x->pin);  // eFuse 보정 포함
  const uint32_t mv = sum / 16;
  const float v = mv * 2.0f / 1000.0f;  // 1/2 분압 (100k/100k)
  if (mv < 100) {
    x->v = NAN;
    x->w = "없음";
    Serial.printf("%-6s 없음  GPIO%d %lumV (분압기를 안 달았으면 0 근처가 정상)\n", x->name, x->pin,
                  static_cast<unsigned long>(mv));
    return;
  }
  x->v = v;
  x->w = (v >= x->lo && v <= x->hi) ? "OK" : "이상";
  Serial.printf("%-6s %-4s GPIO%d %lumV → %.2fV (정상 %.1f~%.1fV)\n", x->name, x->w, x->pin,
                static_cast<unsigned long>(mv), v, x->lo, x->hi);
}

void printBlock(uint32_t now) {
  const sensors::Readings& r = g_hub->readings();
  const float t = (now - g_start_ms) / 1000.0f;
  Serial.printf("\n==== %.0f초 ====\n", t);

  // 0. 매번 버스 복구 + 직접 응답 확인 (SEN68 등이 버스를 잡거나 늦게 깨어날 때)
  lineTest();
  busRecoverEveryBlock();
  rawPing();

  // 1. I2C: 동작 중인 센서는 ping하지 않고 드라이버 상태로 (scanI2c)
  const sensors::I2cScanResult sc = g_hub->scanI2c();
  int n_ok = 0;
  Serial.print("I2C   ");
  for (int i = 0; i < sensors::kExpectedI2cCount; ++i) {
    const sensors::I2cDeviceInfo& d = sc.expected[i];
    if (d.found) ++n_ok;
    Serial.printf(" 0x%02X %s %s,", d.addr, d.name, d.found ? "있음" : "없음");
  }
  Serial.printf(" 응답 주소 %d개, 버스 복구 %lu번\n", sc.n_found, static_cast<unsigned long>(sc.recoveries));
  for (int i = 0; i < sc.n_found && i < sensors::I2cScanResult::kMaxFound; ++i)
    if (!sensors::isExpectedI2cAddr(sc.found[i]))
      Serial.printf("      예상 밖 0x%02X: %s\n", sc.found[i], sensors::describeI2cAddr(sc.found[i]));

  // 2. SHT45
  const sensors::State s_sht = r.state[sensors::kSht45];
  Serial.printf("SHT45  %s%s", word(s_sht), warmNote(s_sht));
  val("온도", r.temp_c, 2, "°C");
  val("습도", r.rh, 1, "%");
  Serial.println();

  // SCD41 (5초 주기로 시험, 첫 값은 측정 시작 약 5초 뒤)
  const sensors::State s_scd = r.state[sensors::kScd41];
  Serial.printf("SCD41  %s%s", word(s_scd), warmNote(s_scd));
  val("CO2", r.co2_ppm, 0, "ppm");
  val("온도", r.scd41_temp_c, 1, "°C");
  val("습도", r.scd41_rh, 0, "%");
  Serial.printf("  [%s 시리얼 %012llX]", r.scd41_variant, static_cast<unsigned long long>(r.scd41_serial));
  if (s_scd != sensors::State::Missing && isnan(r.co2_ppm)) Serial.print(" 첫 값은 측정 시작 약 5초 뒤");
  Serial.println();

  // SEN68 (VOC·NOx·HCHO는 예열 동안 -- 일 수 있음)
  const sensors::State s_sen = r.state[sensors::kSen68];
  Serial.printf("SEN68  %s%s", word(s_sen), warmNote(s_sen));
  val("PM1", r.pm1, 1, "");
  val("PM2.5", r.pm25, 1, "");
  val("PM4", r.pm4, 1, "");
  val("PM10", r.pm10, 1, "ug/m3");
  Serial.println();
  Serial.print("      ");
  val("VOC", r.voc_index, 0, "");
  val("NOx", r.nox_index, 0, "");
  val("HCHO", r.hcho_ppb, 0, "ppb");
  val("온도", r.sen68_temp_c, 1, "°C");
  val("습도", r.sen68_rh, 0, "%");
  Serial.printf("  [%s 시리얼 %s, 상태 0x%08lX]\n", r.sen68_product[0] ? r.sen68_product : "?",
                r.sen68_serial[0] ? r.sen68_serial : "?", static_cast<unsigned long>(r.sen68_status));

  // 3. ZE07 (GPIO 16, 9600, 수신만): 바이트가 오는지·체크섬 맞는 프레임 수
  sensors::Ze07Driver& z = g_hub->ze07();
  const sensors::State s_ze = r.state[sensors::kZe07];
  const char* w_ze = word(s_ze);
  if (z.bytes() > 0 && z.frames() == 0) w_ze = "이상";  // 바이트는 오는데 프레임이 안 맞음 (속도·잡음·핀)
  Serial.printf("ZE07   %s%s", w_ze, warmNote(s_ze));
  val("CO", r.co_ppm, 1, "ppm");
  Serial.printf("  [GPIO%d 받은 바이트 %lu, 체크섬 OK %lu, 오류 %lu]", PIN_ZE07_RX, static_cast<unsigned long>(z.bytes()),
                static_cast<unsigned long>(z.frames()), static_cast<unsigned long>(z.badFrames()));
  if (z.bytes() == 0) Serial.print(" 없음 (배선·5V·예열)");
  Serial.println();

  // 4. 전압 (1/2 분압)
  Volt v5{"5V", PIN_ADC_5V, 4.6f, 5.4f, NAN, ""};
  Volt v33{"3.3V", PIN_ADC_3V3_SENSOR, 3.1f, 3.5f, NAN, ""};
  readVolt(&v5);
  readVolt(&v33);

  // 요약 한 줄
  Serial.printf("요약: I2C %d/3, SHT45 %s, SCD41 %s, SEN68 %s, ZE07 %s, 5V ", n_ok, word(s_sht), word(s_scd),
                word(s_sen), w_ze);
  if (isnan(v5.v))
    Serial.print("없음");
  else
    Serial.printf("%.2fV", v5.v);
  Serial.print(", 3.3V ");
  if (isnan(v33.v))
    Serial.println("없음");
  else
    Serial.printf("%.2fV\n", v33.v);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);
  delay(1000);  // 센서 기동 시간
  Serial.println("\n[sensortest] 센서 연결 점검 (화면·Wi-Fi 없음). 2초마다 한 블록");
  Serial.println("[sensortest] 부팅 점검: I2C 풀업·스캔·ID (읽기 전용)");

  static probe::ScanReport scan;
  probe::run(&scan, &Serial);  // 풀업 확인, 붙잡힘이면 9펄스 복구, 스캔, ID

  analogReadResolution(12);
  analogSetPinAttenuation(PIN_ADC_5V, ADC_11db);
  analogSetPinAttenuation(PIN_ADC_3V3_SENSOR, ADC_11db);

  sensors::HubConfig cfg;
  cfg.scd41_low_power = false;  // 5초 주기 (첫 값 빨리)
  cfg.fan_clean_days = 30;      // 팬 세정 안 돌게 (새 기록은 0초부터 셈)
  g_hub = &sensors::setupSensors(cfg);  // Wire 100kHz, Serial1 9600 RX16 수신만, 측정 시작
  g_start_ms = millis();
  g_last_block_ms = g_start_ms;
  Serial.println("[sensortest] 측정 시작. SCD41 첫 값 약 5초, SEN68 VOC·NOx·HCHO는 예열 뒤, ZE07은 예열 3분");
}

void loop() {
  const uint32_t now = millis();
  g_hub->poll(now);
  if (now - g_last_block_ms >= kBlockMs) {
    g_last_block_ms = now;
    printBlock(now);
  }
  delay(10);
}
