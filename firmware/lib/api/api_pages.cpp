// 쪽으로 나눠 읽는 응답 (api.cpp에서 나눔, 리팩토링 3단계): GET /api/i2c_log·voltage·voltage?raw=·log.
// ArduinoJson 없이 버퍼에 바로 씀 (힙을 안 씀). 다 안 들어가면 앞쪽만 쓰고 next로 이어 읽게 함
#include "api.h"

#include <stdio.h>
#include <string.h>

#include "net_logic.h"

namespace api {

// GET /api/i2c_log (ArduinoJson 없이 버퍼에 바로: 힙을 안 씀). 사건 한 줄 = [ms, 종류, a, b]
//   scan    [ms,"scan",응답 비트(1=0x44 2=0x62 4=0x6B), 표시(1 SDA high·2 SCL high·4 선 모름·8 ping 안 함·16 빠른 점검)]
//   err     [ms,"err","sen68"|"scd41"|"sht45","nack"|"crc"|"timeout"]
//   recover [ms,"recover",요청 센서 비트(1 SHT45·2 SCD41·4 SEN68), 1=문제로 셈]
//   co2     [ms,"co2",0,ppm]   SCD41 새 값 수신 (정확한 측정 순간 대신)
//   fan     [ms,"fan","start"|"done"|"failed",0]
//   status  [ms,"status",0,SEN68 상태 레지스터]
//   mode    [ms,"mode",빠른 이유 비트(1 문제·2 SEN68 팬 세정 구간),간격 ms]
//   restart [ms,"restart","sen68"|"scd41"|"sht45",0]   응답하던 센서가 초기화부터 다시
//   state   [ms,"state","sen68"|"scd41"|"sht45"|"ze07","missing"|"warmup"|"ok"|"error"]
//   line    [ms,"line","sda"|"scl","low"|"high"]   쉬는 버스에서 LOW 시작·풀림
//   boot    [ms,"boot",리셋 이유 키,부팅 횟수 하위 16비트]   첫 항목
//   action  [ms,"action","fan_clean"|"sen68_reset"|"sht45_heat"|"scd41_test"|"scd41_reset","start"|"done"|"failed"]
//           센서 기능 (메뉴 2초 누름). '지금 청소'는 fan 줄도 같이 남음
//   remote  [ms,"remote","sen68_stop"|"scd41_stop"|"sht45_stop"|"screen"|"brightness"|"wifi_quiet","start"|"end"|"timeout"|"release"]
//           원격 제어 임시 상태 (0.4.2, POST /api/control). 한 번 동작(팬 청소 등)은 action 줄
//   scan의 b 비트: 32 SEN68 팬 세정 중(0x6B 안 함)·64 센서 기능 중인 주소 안 함
//   recover의 b 비트: 1 문제로 셈·2 풀림(SDA HIGH)·4 전 SDA·8 전 SCL·16 뒤 SDA·32 뒤 SCL (HIGH면 1)·64 선 모름·128 부팅 때
size_t buildI2cLog(const I2cLogPage& p, char* out, size_t cap) {
  static const char* const kSensor[] = {"sen68", "scd41", "sht45", "ze07"};
  static const char* const kState[] = {"missing", "warmup", "ok", "error"};
  static const char* const kErr[] = {"nack", "crc", "timeout"};
  static const char* const kFan[] = {"start", "done", "failed"};
  // sensors::Action 순서 (None 포함, info_bridge.h static_assert)
  static const char* const kAction[] = {"none", "fan_clean", "sen68_reset", "sht45_heat", "scd41_test", "scd41_reset"};
  static const size_t kTail = 96;  // 끝맺음("],"next":…,"more":…}) 자리
  if (cap < 256) return 0;
  size_t n = static_cast<size_t>(snprintf(
      out, cap,
      "{\"boot_count\":%lu,\"reset_reason\":\"%s\",\"now_ms\":%lu,\"cap\":%lu,\"first\":%lu,\"end\":%lu,"
      "\"from\":%lu,\"lost\":%lu,\"restart\":%s,\"events\":[",
      static_cast<unsigned long>(p.boot_count), p.reset_reason ? p.reset_reason : "unknown",
      static_cast<unsigned long>(p.now_ms), static_cast<unsigned long>(p.cap), static_cast<unsigned long>(p.first),
      static_cast<unsigned long>(p.end), static_cast<unsigned long>(p.from), static_cast<unsigned long>(p.lost),
      p.restart ? "true" : "false"));
  int written = 0;
  for (int i = 0; i < p.n; ++i) {
    const I2cLogEvent& e = p.ev[i];
    char line[64];
    const unsigned long ms = e.ms, d = e.data;
    const char* sep = written ? "," : "";
    int k = 0;
    switch (e.kind) {
      case I2cLogKind::Scan: k = snprintf(line, sizeof line, "%s[%lu,\"scan\",%u,%lu]", sep, ms, e.arg, d); break;
      case I2cLogKind::Err:
        k = snprintf(line, sizeof line, "%s[%lu,\"err\",\"%s\",\"%s\"]", sep, ms, kSensor[e.arg < 3 ? e.arg : 0],
                     kErr[d < 3 ? d : 0]);
        break;
      case I2cLogKind::Recover: k = snprintf(line, sizeof line, "%s[%lu,\"recover\",%u,%lu]", sep, ms, e.arg, d); break;
      case I2cLogKind::Co2: k = snprintf(line, sizeof line, "%s[%lu,\"co2\",0,%lu]", sep, ms, d); break;
      case I2cLogKind::Fan:
        k = snprintf(line, sizeof line, "%s[%lu,\"fan\",\"%s\",0]", sep, ms, kFan[d < 3 ? d : 0]);
        break;
      case I2cLogKind::Status: k = snprintf(line, sizeof line, "%s[%lu,\"status\",0,%lu]", sep, ms, d); break;
      case I2cLogKind::Mode: k = snprintf(line, sizeof line, "%s[%lu,\"mode\",%u,%lu]", sep, ms, e.arg, d); break;
      case I2cLogKind::Restart:
        k = snprintf(line, sizeof line, "%s[%lu,\"restart\",\"%s\",0]", sep, ms, kSensor[e.arg < 4 ? e.arg : 0]);
        break;
      case I2cLogKind::State:
        k = snprintf(line, sizeof line, "%s[%lu,\"state\",\"%s\",\"%s\"]", sep, ms, kSensor[e.arg < 4 ? e.arg : 0],
                     kState[d < 4 ? d : 0]);
        break;
      case I2cLogKind::Line:
        k = snprintf(line, sizeof line, "%s[%lu,\"line\",\"%s\",\"%s\"]", sep, ms, e.arg ? "scl" : "sda",
                     d ? "low" : "high");
        break;
      case I2cLogKind::Action:
        k = snprintf(line, sizeof line, "%s[%lu,\"action\",\"%s\",\"%s\"]", sep, ms, kAction[e.arg < 6 ? e.arg : 0],
                     kFan[d < 3 ? d : 0]);
        break;
      case I2cLogKind::Remote: {
        static const char* const kRemote[] = {"end", "start", "timeout", "release"};
        k = snprintf(line, sizeof line, "%s[%lu,\"remote\",\"%s\",\"%s\"]", sep, ms,
                     remote::holdName(static_cast<remote::Hold>(e.arg)), kRemote[d < 4 ? d : 0]);
        break;
      }
      default:  // Boot
        k = snprintf(line, sizeof line, "%s[%lu,\"boot\",\"%s\",%lu]", sep, ms, net::resetReasonKey(e.arg), d);
        break;
    }
    if (k <= 0 || n + static_cast<size_t>(k) + kTail >= cap) break;
    memcpy(out + n, line, static_cast<size_t>(k));
    n += static_cast<size_t>(k);
    ++written;
  }
  const uint32_t next = p.from + static_cast<uint32_t>(written);
  const int t = snprintf(out + n, cap - n, "],\"next\":%lu,\"more\":%s}", static_cast<unsigned long>(next),
                         next < p.end ? "true" : "false");
  if (t <= 0 || n + static_cast<size_t>(t) >= cap) return 0;
  return n + static_cast<size_t>(t);
}

// GET /api/voltage (ArduinoJson 없이 버퍼에 바로). 다 안 들어가면 앞쪽만 쓰고 next로 이어 읽게 함
size_t buildVoltage(const VoltagePage& p, char* out, size_t cap) {
  static const size_t kTail = 48;
  if (cap < 384) return 0;
  size_t n = static_cast<size_t>(snprintf(
      out, cap,
      "{\"boot_count\":%lu,\"now_ms\":%lu,\"cap\":%lu,\"first\":%lu,\"end\":%lu,\"from\":%lu,\"lost\":%lu,\"restart\":%s,"
      "\"fields\":[\"ms\",\"v5_avg\",\"v5_min\",\"v5_max\",\"v33_avg\",\"v33_min\",\"v33_max\"],\"points\":[",
      static_cast<unsigned long>(p.boot_count), static_cast<unsigned long>(p.now_ms), static_cast<unsigned long>(p.cap),
      static_cast<unsigned long>(p.first), static_cast<unsigned long>(p.end), static_cast<unsigned long>(p.from),
      static_cast<unsigned long>(p.lost), p.restart ? "true" : "false"));
  int written = 0;
  for (int i = 0; i < p.n; ++i) {
    char line[64];
    int k = snprintf(line, sizeof line, "%s[%lu", written ? "," : "", static_cast<unsigned long>(p.pt[i].ms));
    for (int ch = 0; ch < VoltagePage::kChannels; ++ch) {
      const uint16_t* v = p.pt[i].mv[ch];
      const size_t left = sizeof line - static_cast<size_t>(k);
      k += v[0] ? snprintf(line + k, left, ",%u,%u,%u", v[0], v[1], v[2]) : snprintf(line + k, left, ",null,null,null");
    }
    line[k++] = ']';  // 가장 긴 줄 48자
    if (n + static_cast<size_t>(k) + kTail >= cap) break;
    memcpy(out + n, line, static_cast<size_t>(k));
    n += static_cast<size_t>(k);
    ++written;
  }
  const uint32_t next = p.from + static_cast<uint32_t>(written);
  const int t = snprintf(out + n, cap - n, "],\"next\":%lu,\"more\":%s}", static_cast<unsigned long>(next),
                         next < p.end ? "true" : "false");
  if (t <= 0 || n + static_cast<size_t>(t) >= cap) return 0;
  return n + static_cast<size_t>(t);
}

// GET /api/voltage?raw=N. 한 쪽에 많이 담으려고 항목별 배열 셋 (표본 하나 14자쯤). 들어갈 개수를 먼저 셈
size_t buildVoltageRaw(const VoltageRawPage& p, char* out, size_t cap) {
  static const size_t kTail = 72;  // 배열 사이 이름 + "],"next":…,"more":false}" + 끝 0
  if (cap < 384) return 0;
  size_t n = static_cast<size_t>(snprintf(
      out, cap,
      "{\"boot_count\":%lu,\"now_ms\":%lu,\"cap\":%lu,\"first\":%lu,\"end\":%lu,\"from\":%lu,\"lost\":%lu,\"restart\":%s,"
      "\"max_gap_ms\":%lu,\"late\":%lu,\"sample_ms\":%lu,\"ms0\":%lu,\"gap\":[",
      static_cast<unsigned long>(p.boot_count), static_cast<unsigned long>(p.now_ms), static_cast<unsigned long>(p.cap),
      static_cast<unsigned long>(p.first), static_cast<unsigned long>(p.end), static_cast<unsigned long>(p.from),
      static_cast<unsigned long>(p.lost), p.restart ? "true" : "false", static_cast<unsigned long>(p.max_gap_ms),
      static_cast<unsigned long>(p.late), static_cast<unsigned long>(p.sample_ms), static_cast<unsigned long>(p.ms0)));
  auto put = [](char* b, size_t left, const VoltageRawPage::Point& q, int col) {
    if (col > 0 && q.mv[col - 1] == 0) return static_cast<size_t>(snprintf(b, left, "null"));
    return static_cast<size_t>(snprintf(b, left, "%u", static_cast<unsigned>(col == 0 ? q.gap : q.mv[col - 1])));
  };
  int fit = 0;
  for (size_t used = n + kTail; fit < p.n; ++fit) {
    char tmp[8];
    for (int col = 0; col < 3; ++col) used += put(tmp, sizeof tmp, p.pt[fit], col) + 1;
    if (used >= cap) break;
  }
  static const char* const kNext[3] = {"],\"v5\":[", "],\"v33\":[", ""};
  for (int col = 0; col < 3; ++col) {
    for (int i = 0; i < fit; ++i) {
      if (i > 0) out[n++] = ',';
      n += put(out + n, cap - n, p.pt[i], col);
    }
    n += static_cast<size_t>(snprintf(out + n, cap - n, "%s", kNext[col]));
  }
  const uint32_t next = p.from + static_cast<uint32_t>(fit);
  const int t = snprintf(out + n, cap - n, "],\"next\":%lu,\"more\":%s}", static_cast<unsigned long>(next),
                         next < p.end ? "true" : "false");
  if (t <= 0 || n + static_cast<size_t>(t) >= cap) return 0;
  return n + static_cast<size_t>(t);
}

// GET /api/log (ArduinoJson 없이 버퍼에 바로). 다 안 들어가면 앞쪽만 쓰고 next로 이어 읽게 함
size_t buildEvLog(const EvLogPage& p, char* out, size_t cap) {
  static const size_t kTail = 64;
  if (cap < 256) return 0;
  size_t n = static_cast<size_t>(snprintf(
      out, cap, "{\"state\":\"%s\",\"session\":%u,\"first\":%lu,\"end\":%lu,\"last_alive\":{\"epoch\":%lu,\"uptime_s\":%lu,\"boot\":%lu},\"records\":[",
      p.state ? p.state : "off", p.session, static_cast<unsigned long>(p.first), static_cast<unsigned long>(p.end),
      static_cast<unsigned long>(p.alive_epoch), static_cast<unsigned long>(p.alive_uptime_s),
      static_cast<unsigned long>(p.alive_boot)));
  int written = 0;
  for (int i = 0; i < p.n; ++i) {
    const EvLogRecord& r = p.rec[i];
    char line[128];
    const int k = snprintf(line, sizeof line, "%s[%lu,%u,%u,%lu,%lu,\"%s\",%u,%lu,%u,%lu]", written ? "," : "",
                           static_cast<unsigned long>(r.seq), r.session, r.boot, static_cast<unsigned long>(r.uptime_ms),
                           static_cast<unsigned long>(r.epoch), r.kind ? r.kind : "?", r.arg,
                           static_cast<unsigned long>(r.data), r.count, static_cast<unsigned long>(r.last_ms));
    if (k <= 0 || n + static_cast<size_t>(k) + kTail >= cap) break;
    memcpy(out + n, line, static_cast<size_t>(k));
    n += static_cast<size_t>(k);
    ++written;
  }
  const uint32_t next = written ? p.rec[written - 1].seq + 1 : p.end;
  const int t = snprintf(out + n, cap - n, "],\"next\":%lu,\"more\":%s}", static_cast<unsigned long>(next),
                         next < p.end ? "true" : "false");
  if (t <= 0 || n + static_cast<size_t>(t) >= cap) return 0;
  return n + static_cast<size_t>(t);
}

}  // namespace api
