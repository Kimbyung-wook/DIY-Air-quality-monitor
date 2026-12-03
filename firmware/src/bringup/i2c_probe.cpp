#include "i2c_probe.h"

#include <Wire.h>
#include <stdarg.h>
#include <string.h>

#include "i2c_check.h"
#include "pins.h"

namespace probe {

namespace {

Print* g_log = nullptr;

void logf(const char* fmt, ...) {
  if (!g_log) return;
  char buf[192];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  g_log->print(buf);
}

// --- 버스 점검 ---------------------------------------------------------------

#if defined(ARDUINO_ARCH_ESP8266)
// ESP8266은 내부 풀다운이 없음 → 잠깐 LOW로 끌어내렸다가 놓고 다시 올라오는지 본다.
// 외부 풀업(10kΩ, 배선 용량 100pF 안팎)이면 수 µs 안에 HIGH, 풀업이 없으면 LOW 근처에 머문다
bool lineHasPullup(int pin) {
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delayMicroseconds(5);
  pinMode(pin, INPUT);
  delayMicroseconds(20);
  return digitalRead(pin) == HIGH;
}
#else
// 내부 풀다운(약 45kΩ)을 건 채 읽는다. 외부 풀업(10kΩ 이하)이 있으면 HIGH
bool lineHasPullup(int pin) {
  pinMode(pin, INPUT_PULLDOWN);
  delayMicroseconds(50);
  const bool high = digitalRead(pin) == HIGH;
  pinMode(pin, INPUT);
  return high;
}
#endif

// 장치가 SDA를 LOW로 붙잡고 있을 때: SCL을 9번 흔들어 전송을 끝내게 한 뒤 STOP
void recoverBus() {
  pinMode(PIN_I2C_SDA, INPUT);
  pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
  for (int i = 0; i < 9 && digitalRead(PIN_I2C_SDA) == LOW; ++i) {
    digitalWrite(PIN_I2C_SCL, LOW);
    delayMicroseconds(5);
    digitalWrite(PIN_I2C_SCL, HIGH);
    delayMicroseconds(5);
  }
  pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(PIN_I2C_SDA, LOW);
  delayMicroseconds(5);
  digitalWrite(PIN_I2C_SDA, HIGH);  // SCL HIGH 상태에서 SDA 상승 = STOP
  delayMicroseconds(5);
  pinMode(PIN_I2C_SDA, INPUT);
  pinMode(PIN_I2C_SCL, INPUT);
}

bool checkBus(ScanReport* r) {
#if !defined(ARDUINO_ARCH_ESP8266)
  Wire.end();
#endif
  r->sda_high = lineHasPullup(PIN_I2C_SDA);
  r->scl_high = lineHasPullup(PIN_I2C_SCL);
  logf("[bus] SDA(GPIO %d) %s, SCL(GPIO %d) %s\n", PIN_I2C_SDA, r->sda_high ? "HIGH" : "LOW", PIN_I2C_SCL,
       r->scl_high ? "HIGH" : "LOW");
  if (!r->scl_high) {
    logf("[bus] SCL이 LOW: 외부 풀업이 없거나(센서 보드 미연결·전원 꺼짐) SCL이 GND에 붙음.\n"
         "      센서 보드 3.3V·GND부터 확인. 풀업 없는 보드만 있으면 4.7kΩ를 3.3V로\n");
    return false;
  }
  if (!r->sda_high) {
    logf("[bus] SDA만 LOW: 장치가 버스를 붙잡았을 수 있음 → SCL 9펄스로 복구 시도\n");
    recoverBus();
    if (!lineHasPullup(PIN_I2C_SDA)) {
      logf("[bus] 복구 실패: SDA 풀업 없음 또는 SDA가 GND에 붙음. 배선 확인\n");
      return false;
    }
    r->recovered = true;
    r->sda_high = true;
    logf("[bus] 복구됨\n");
  }
  return true;
}

// --- I2C 도우미 ----------------------------------------------------------------

bool ping(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

bool sensirionSend(uint8_t addr, uint16_t cmd) {
  Wire.beginTransmission(addr);
  Wire.write(static_cast<uint8_t>(cmd >> 8));
  Wire.write(static_cast<uint8_t>(cmd & 0xFF));
  return Wire.endTransmission() == 0;
}

// Sensirion 16비트 명령 → 대기 → n바이트 읽기
bool sensirionRead(uint8_t addr, uint16_t cmd, uint32_t wait_ms, uint8_t* buf, size_t n) {
  if (!sensirionSend(addr, cmd)) return false;
  delay(wait_ms);
  if (Wire.requestFrom(addr, static_cast<uint8_t>(n)) != n) return false;
  for (size_t i = 0; i < n; ++i) buf[i] = static_cast<uint8_t>(Wire.read());
  return true;
}

// 레지스터 주소 1바이트 쓰고 반복 시작으로 2바이트 읽기 (VEML7700, MAX17048)
bool readReg16(uint8_t addr, uint8_t reg, uint8_t* b0, uint8_t* b1) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, static_cast<uint8_t>(2)) != 2) return false;
  *b0 = static_cast<uint8_t>(Wire.read());
  *b1 = static_cast<uint8_t>(Wire.read());
  return true;
}

void setLine(DeviceReport* d, int i, bool warn, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(d->id[i], kIdLen, fmt, ap);
  va_end(ap);
  if (warn) d->warn = true;
  logf("  %s: %s\n", d->name, d->id[i]);
}

// --- 장치별 식별 -----------------------------------------------------------------

void identifySht45(DeviceReport* d) {
  Wire.beginTransmission(d->addr);
  Wire.write(0x89);  // read serial number
  uint8_t b[6];
  uint16_t w[2];
  if (Wire.endTransmission() != 0) return setLine(d, 0, true, "명령 NACK");
  delay(10);
  if (Wire.requestFrom(d->addr, static_cast<uint8_t>(6)) != 6) return setLine(d, 0, true, "응답 길이 부족");
  for (uint8_t& x : b) x = static_cast<uint8_t>(Wire.read());
  if (!i2c_check::sensirionWords(b, 2, w)) return setLine(d, 0, true, "CRC 오류 (배선·잡음)");
  setLine(d, 0, false, "시리얼 %04X%04X", w[0], w[1]);
}

void identifyScd41(DeviceReport* d) {
  // 주기 측정 중이면 다른 명령을 안 받음 → 멈춤 (500ms). 보정값은 바뀌지 않음
  sensirionSend(d->addr, 0x3F86);
  delay(500);
  uint8_t b[9];
  uint16_t w[3];
  if (!sensirionRead(d->addr, 0x3682, 1, b, 9) || !i2c_check::sensirionWords(b, 3, w))
    return setLine(d, 0, true, "시리얼 읽기 실패 → 가품·불량 의심");
  const uint64_t s = i2c_check::scd4xSerial(w);
  setLine(d, 0, false, "시리얼 %04X%08lX", static_cast<unsigned>(s >> 32), static_cast<unsigned long>(s & 0xFFFFFFFFul));

  uint8_t v[3];
  uint16_t vw;
  if (!sensirionRead(d->addr, 0x202F, 1, v, 3) || !i2c_check::sensirionWords(v, 1, &vw))
    return setLine(d, 1, true, "변종 응답 없음 (구형 펌웨어?)");
  const char* name = i2c_check::scd4xVariantName(vw);
  const bool is41 = name && name[4] == '1';
  setLine(d, 1, !is41, "변종 %s (0x%04X)%s", name ? name : "?", vw, is41 ? "" : " SCD41 아님!");
}

void identifySen68(DeviceReport* d) {
  uint8_t b[48];
  char s[33];
  if (sensirionRead(d->addr, 0xD014, 20, b, sizeof b) && i2c_check::sensirionString(b, 16, s, sizeof s)) {
    const bool ok = strcmp(s, "SEN68") == 0;
    setLine(d, 0, !ok, "제품명 \"%s\"%s", s, ok ? "" : " (SEN68 아님?)");
  } else {
    setLine(d, 0, true, "제품명 읽기 실패 (전원·VDD 2개)");
  }
  if (sensirionRead(d->addr, 0xD033, 20, b, sizeof b) && i2c_check::sensirionString(b, 16, s, sizeof s)) {
    setLine(d, 1, false, "시리얼 %s", s);
  } else {
    setLine(d, 1, true, "시리얼 읽기 실패");
  }
}

void identifyVeml7700(DeviceReport* d) {
  uint8_t lo, hi;
  if (!readReg16(d->addr, 0x07, &lo, &hi)) return setLine(d, 0, true, "ID 읽기 실패");
  const bool ok = i2c_check::veml7700IdOk(lo, hi);
  setLine(d, 0, !ok, "ID 0x%02X%02X%s", hi, lo, ok ? "" : " (예상 밖)");
}

void identifyMax17048(DeviceReport* d) {
  uint8_t hi, lo;
  if (!readReg16(d->addr, 0x08, &hi, &lo)) return setLine(d, 0, true, "버전 읽기 실패");
  const uint16_t ver = static_cast<uint16_t>((hi << 8) | lo);
  const bool ok = i2c_check::max17048VersionOk(ver);
  setLine(d, 0, !ok, "버전 0x%04X%s", ver, ok ? "" : " (예상 밖)");
  if (readReg16(d->addr, 0x02, &hi, &lo)) {
    const float v = i2c_check::max17048Volts(static_cast<uint16_t>((hi << 8) | lo));
    setLine(d, 1, false, "셀 %.3f V%s", v, v < 2.5f ? " (셀 없음?)" : "");
  }
}

void identify(DeviceReport* d) {
  switch (d->addr) {
    case 0x44: identifySht45(d); break;
    case 0x62: identifyScd41(d); break;
    case 0x6B: identifySen68(d); break;
    case 0x10: identifyVeml7700(d); break;
    case 0x36: identifyMax17048(d); break;
    default: break;
  }
}

}  // namespace

const char* describe(uint8_t addr) {
  const char* name = i2c_check::expectedName(addr);
  if (name) return name;
  const char* guess = i2c_check::guessUnexpected(addr);
  return guess ? guess : "예상 밖 장치";
}

void run(ScanReport* r, Print* log, uint32_t i2c_hz) {
  g_log = log;
  *r = ScanReport{};
  const uint32_t t0 = millis();

  size_t n = 0;
  const i2c_check::ExpectedDevice* exp = i2c_check::expectedDevices(&n);
  r->n_dev = static_cast<int>(n);
  for (size_t i = 0; i < n; ++i) {
    r->dev[i].addr = exp[i].addr;
    r->dev[i].name = exp[i].name;
    r->dev[i].note = exp[i].note;
  }

  logf("\n===== I2C 스캔 (SDA %d, SCL %d, %lu Hz) =====\n", PIN_I2C_SDA, PIN_I2C_SCL,
       static_cast<unsigned long>(i2c_hz));
  r->bus_ok = checkBus(r);
  if (r->bus_ok) {
#if defined(ARDUINO_ARCH_ESP8266)
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(i2c_hz);
    Wire.setClockStretchLimit(50000);  // µs
#else
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, i2c_hz);
    Wire.setTimeOut(50);
#endif

    for (uint8_t a = 0x08; a <= 0x77; ++a) {
      if (!ping(a)) continue;
      if (r->n_found < kMaxFound) r->found[r->n_found] = a;
      ++r->n_found;
      logf("[scan] 0x%02X  %s\n", a, describe(a));
    }
    if (r->n_found == 0) logf("[scan] 응답하는 장치 없음: 전원·GND 공통·SDA/SCL 뒤바뀜 확인\n");

    logf("[check] 기대 장치\n");
    for (int i = 0; i < r->n_dev; ++i) {
      DeviceReport& d = r->dev[i];
      for (int k = 0; k < r->n_found && k < kMaxFound; ++k)
        if (r->found[k] == d.addr) d.found = true;
      if (d.found) {
        ++r->n_expected_ok;
        logf("  O 0x%02X %s\n", d.addr, d.name);
      } else {
        logf("  X 0x%02X %s 없음: %s\n", d.addr, d.name, d.note);
      }
    }
    logf("[id] 장치 확인 (읽기 전용)\n");
    for (int i = 0; i < r->n_dev; ++i)
      if (r->dev[i].found) identify(&r->dev[i]);
  }
  r->took_ms = millis() - t0;
  logf("[요약] 기대 %d/%d 발견, 전체 %d개 응답 (%lu ms)\n", r->n_expected_ok, r->n_dev, r->n_found,
       static_cast<unsigned long>(r->took_ms));
  g_log = nullptr;
}

}  // namespace probe
