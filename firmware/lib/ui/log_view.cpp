#include "log_view.h"

#include <stdio.h>
#include <string.h>

#include "clock_edit.h"
#include "i2c_log.h"
#include "readings.h"
#include "sensor_actions.h"
#include "sensor_functions.h"

namespace ui {

namespace {

const char* sensorName(uint8_t id) {
  static const char* const k[sensors::kCount] = {"SEN68", "SCD41", "SHT45", "ZE07"};
  return id < sensors::kCount ? k[id] : "센서?";
}

void append(char* buf, size_t n, const char* s, const char* sep) {
  const size_t len = strlen(buf);
  if (len >= n) return;
  snprintf(buf + len, n - len, "%s%s", len > 0 ? sep : "", s);
}

// 응답 비트 (1 = 0x44 SHT45, 2 = 0x62 SCD41, 4 = 0x6B SEN68) → "SHT45·SCD41"
void busNames(char* buf, size_t n, uint8_t bits) {
  buf[0] = '\0';
  if (bits & 1) append(buf, n, "SHT45", "·");
  if (bits & 2) append(buf, n, "SCD41", "·");
  if (bits & 4) append(buf, n, "SEN68", "·");
}

// esp_reset_reason 값
const char* resetName(uint8_t r) {
  switch (r) {
    case 1: return "전원 켜짐";
    case 2: return "외부 리셋";
    case 3: return "재시작";
    case 4: return "프로그램 오류";
    case 5:
    case 6:
    case 7: return "워치독";
    case 8: return "절전 깨어남";
    case 9: return "저전압";
    default: return "이유 모름";
  }
}

void scanText(char* buf, size_t n, const LogRow& r) {
  if (!(r.data & sensors::kScanLinesUnknown)) {
    const bool sda = r.data & sensors::kScanSdaHigh, scl = r.data & sensors::kScanSclHigh;
    if (!sda || !scl) {
      snprintf(buf, n, "점검: %s LOW", sda ? "SCL" : (scl ? "SDA" : "SDA·SCL"));
      return;
    }
  }
  if (r.data & sensors::kScanSkipped) {
    snprintf(buf, n, "점검: 선 LOW라 건너뜀");
    return;
  }
  uint8_t missing = static_cast<uint8_t>(~r.arg & 7);
  if (r.data & sensors::kScanSen68Busy) missing &= 3;  // 팬 청소 중이라 안 물어봄
  char names[32];
  busNames(names, sizeof names, missing);
  if (missing == 0) snprintf(buf, n, "점검: 모두 응답");
  else snprintf(buf, n, "응답 없음: %s", names);
}

void recoverText(char* buf, size_t n, const LogRow& r) {
  char who[32];
  busNames(who, sizeof who, r.arg);
  const char* sda = r.data & sensors::kRecLinesUnknown                                            ? ""
                    : !(r.data & sensors::kRecSdaAfter)                                           ? "SDA 안 풀림"
                    : (r.data & sensors::kRecSdaBefore)                                           ? "SDA 정상"
                                                                                                  : "SDA 풀림";
  snprintf(buf, n, "%s", r.data & sensors::kRecBoot ? "부팅 때 버스 복구" : "버스 복구");
  if (who[0] != '\0') append(buf, n, who, ": ");
  if (sda[0] != '\0') append(buf, n, sda, who[0] != '\0' ? ", " : ": ");
}

void statusText(char* buf, size_t n, uint32_t d) {
  static const struct { uint16_t bit; const char* name; } k[] = {
      {0x8000, "팬 속도"}, {1u << 4, "팬"}, {1u << 6, "온습도"}, {1u << 7, "가스"}, {1u << 9, "CO2"}, {1u << 10, "HCHO"}, {1u << 11, "PM"}};
  if (d == 0) {
    snprintf(buf, n, "SEN68 상태 정상");
    return;
  }
  char names[64] = "";
  uint32_t known = 0;
  for (const auto& e : k) {
    if (!(d & e.bit)) continue;
    append(names, sizeof names, e.name, "·");
    known |= e.bit;
  }
  if (known == 0) snprintf(buf, n, "SEN68 상태 0x%04lX", static_cast<unsigned long>(d));
  else snprintf(buf, n, "SEN68 이상: %s", names);
}

const char* phase(uint32_t d) { return d == 0 ? "시작" : (d == 1 ? "끝남" : "실패"); }

void actionText(char* buf, size_t n, const LogRow& r) {
  for (int i = 0; i < kFnRowCount; ++i) {
    const FnRow row = static_cast<FnRow>(i);
    const sensors::Action a = fnRowAction(row);
    if (a == sensors::Action::None || static_cast<uint8_t>(a) != r.arg) continue;
    const char* sensor = a == sensors::Action::Sht45Heat ? "SHT45"
                         : (a == sensors::Action::Sen68FanClean || a == sensors::Action::Sen68Reset) ? "SEN68" : "SCD41";
    snprintf(buf, n, "%s %s %s", sensor, fnRowLabel(row), phase(r.data));
    return;
  }
  snprintf(buf, n, "센서 기능 %u %s", r.arg, phase(r.data));
}

// "원격: SEN68 멈춤 시작" (0.4.2). 켬/끔·밝기 값은 기록에 없음
void remoteText(char* buf, size_t n, const LogRow& r) {
  static const char* const what[] = {"SEN68 멈춤", "SCD41 멈춤", "SHT45 멈춤", "화면", "밝기", "Wi-Fi 멈춤"};  // remote::Hold 순서
  const char* ev = r.data == sensors::kRemoteStart     ? "시작"
                   : r.data == sensors::kRemoteTimeout ? "끝 (시간)"
                   : r.data == sensors::kRemoteRelease ? "끝 (해제)"
                                                       : "끝";
  snprintf(buf, n, "원격: %s %s", r.arg < sizeof what / sizeof what[0] ? what[r.arg] : "?", ev);
}

}  // namespace

const char* logStateLabel(LogState s) {
  return s == LogState::Running ? "기록 중" : (s == LogState::Paused ? "중지됨" : "꺼짐");
}

const char* logFilterLabel(LogFilter f) {
  static const char* const k[kLogFilterCount] = {"전체", "센서 통신", "I2C 선", "기기"};
  return static_cast<int>(f) < kLogFilterCount ? k[static_cast<int>(f)] : "?";
}

void formatLogTime(char* buf, size_t n, const LogRow& r, int tz_offset_min) {
  if (r.epoch == 0) {
    const unsigned long s = r.uptime_ms / 1000;
    snprintf(buf, n, "부팅 %u +%02lu:%02lu:%02lu", r.boot, s / 3600, s % 3600 / 60, s % 60);
    return;
  }
  const LocalDateTime t = localDateTime(r.epoch, tz_offset_min);
  snprintf(buf, n, "%02d-%02d %02d:%02d:%02d", t.month, t.day, t.hour, t.minute, static_cast<int>(r.epoch % 60));
}

void formatLogText(char* buf, size_t n, const LogRow& r, int tz_offset_min) {
  if (n == 0) return;
  buf[0] = '\0';
  const unsigned long d = r.data;
  switch (r.kind) {
    case LogKind::Scan: scanText(buf, n, r); break;
    case LogKind::Err:
      snprintf(buf, n, "%s 통신 오류: %s", sensorName(r.arg),
               d == sensors::kErrNack ? "응답 없음" : (d == sensors::kErrCrc ? "CRC" : "시간 초과"));
      break;
    case LogKind::Recover: recoverText(buf, n, r); break;
    case LogKind::Co2: snprintf(buf, n, "CO2 %lu ppm", d); break;
    case LogKind::Fan: snprintf(buf, n, "SEN68 팬 청소 %s", phase(r.data)); break;
    case LogKind::Status: statusText(buf, n, r.data); break;
    case LogKind::Mode:
      if (d < 1000) snprintf(buf, n, "점검 간격 0.%lu초 (%s)", d / 100, r.arg & 1 ? "문제" : "팬 청소");
      else snprintf(buf, n, "점검 간격 %lu초", d / 1000);
      break;
    case LogKind::Restart: snprintf(buf, n, "%s 다시 초기화", sensorName(r.arg)); break;
    case LogKind::State: {
      static const char* const k[] = {"없음", "예열", "정상", "오류"};  // sensors::State 순서
      snprintf(buf, n, "%s 상태: %s", sensorName(r.arg), d < 4 ? k[d] : "?");
      break;
    }
    case LogKind::Line: snprintf(buf, n, "%s LOW %s", r.arg == 0 ? "SDA" : "SCL", d ? "시작" : "풀림"); break;
    case LogKind::Boot: snprintf(buf, n, "부팅 %lu번째: %s", d, resetName(r.arg)); break;
    case LogKind::Action: actionText(buf, n, r); break;
    case LogKind::Remote: remoteText(buf, n, r); break;
    case LogKind::Wifi:
      if (r.arg) snprintf(buf, n, "Wi-Fi 연결 (%ld dBm)", static_cast<long>(static_cast<int32_t>(r.data)));
      else snprintf(buf, n, "Wi-Fi 끊김 (이유 %lu)", d);
      break;
    case LogKind::Hub: snprintf(buf, n, r.arg ? "허브 연결" : "허브 끊김"); break;
    case LogKind::Heap: snprintf(buf, n, "여유 메모리 최저 %lu KB", d / 1024); break;
    case LogKind::Clock: {
      if (r.arg == 2) {  // 전원 켤 때 저장된 마지막 시각으로 (사용자 2026-12-26)
        snprintf(buf, n, "추정 시각으로 시작");
        break;
      }
      char before[16];
      formatLocalDateTime(before, sizeof before, r.data, tz_offset_min);
      const char* from = r.arg == 0 ? "허브" : r.arg == 3 ? "서버" : r.arg == 4 ? "NTP" : "화면";  // 서버 = SmartThings
      snprintf(buf, n, "시각 맞춤 (%s), 전 %s", from, before);
      break;
    }
    case LogKind::Start: snprintf(buf, n, "기록 시작"); break;
    case LogKind::Stop: snprintf(buf, n, "기록 종료"); break;
    case LogKind::Pause: snprintf(buf, n, "기록 중지"); break;
    case LogKind::Resume: snprintf(buf, n, "기록 재시작"); break;
    case LogKind::I2cSpeed: snprintf(buf, n, "I2C 속도 %u → %lu kHz", r.arg, d); break;
    case LogKind::Lost: snprintf(buf, n, "못 읽은 사건 %lu개", d); break;
    case LogKind::Direct:
      if (r.arg == 1 && d > 0) snprintf(buf, n, "직결 연결 (%lu초 끊김)", d);
      else snprintf(buf, n, "%s", r.arg == 0   ? "직결 끊김"
                                  : r.arg == 1 ? "직결 연결"
                                  : r.arg == 2 ? "직결: 앱에서 기기 삭제됨"
                                               : "직결 시작 실패");
      break;
    case LogKind::Ota: snprintf(buf, n, "새 펌웨어 확정 못 함 → 이전 펌웨어"); break;
    default: snprintf(buf, n, "사건 %u (%u, %lu)", static_cast<unsigned>(r.kind), r.arg, d); break;
  }
}

}  // namespace ui
