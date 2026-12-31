// 요청 본문 읽기 (api.cpp에서 나눔, 리팩토링 3단계): POST /api/settings·subscribe·control·calibrate/co2.
// 오류 문구는 그대로 (응답 본문 "error"로 나감)
#include "api.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "aq_util.h"  // epochValid
#include "net_logic.h"

namespace api {

namespace {

void setErr(char* err, size_t cap, const char* fmt, const char* a = "") {
  if (err && cap) snprintf(err, cap, fmt, a);
}

// 요청 본문 JSON 읽기: 중첩은 4단계까지 (설정의 thresholds.<항목>.warn[] 배열이 가장 깊은 4단계, D6)
constexpr uint8_t kMaxNesting = 4;
bool parseBody(JsonDocument& doc, const char* body) {
  return body != nullptr &&
         deserializeJson(doc, body, DeserializationOption::NestingLimit(kMaxNesting)) == DeserializationError::Ok &&
         doc.is<JsonObject>();
}

bool readFloat(JsonVariantConst v, float lo, float hi, float* out) {
  if (!v.is<float>()) return false;
  const float f = v.as<float>();
  if (!(f >= lo && f <= hi)) return false;
  *out = f;
  return true;
}

bool readSteppedInt(JsonVariantConst v, const ui::NumberRange& r, int* out) {
  if (!v.is<int>()) return false;
  const int k = v.as<int>();
  if (k < r.min || k > r.max || (k - r.min) % r.step != 0) return false;
  *out = k;
  return true;
}

int itemFromKey(const char* k) {
  for (int i = 0; i < ui::kItemCount; ++i)
    if (strcmp(k, itemKey(i)) == 0) return i;
  return -1;
}

// 메인 화면 구성 (REQ-UI-41, DEC-UI-32): "all" / "select"
bool readMainLayout(JsonVariantConst v, uint8_t* out) {
  if (!v.is<const char*>()) return false;
  const char* s = v.as<const char*>();
  if (strcmp(s, "all") == 0) *out = ui::kLayoutAll;
  else if (strcmp(s, "select") == 0) *out = ui::kLayoutSelect;
  else return false;
  return true;
}

// 온습도 출처 (REQ-SEN-03): "auto"·"sht45"·"sen68"·"scd41"
bool readTempMode(JsonVariantConst v, uint8_t* out) {
  if (!v.is<const char*>()) return false;
  const char* s = v.as<const char*>();
  for (int m = 0; m < ui::kTempModeCount; ++m) {
    if (strcmp(s, ui::tempModeKey(m)) == 0) {
      *out = static_cast<uint8_t>(m);
      return true;
    }
  }
  return false;
}

// 선택 줄 4개: 항목 키 배열 (temp·rh 제외, 중복 허용)
bool readMainRows(JsonVariantConst v, uint8_t* out) {
  if (!v.is<JsonArrayConst>()) return false;
  JsonArrayConst a = v.as<JsonArrayConst>();
  if (a.size() != ui::kMainRows) return false;
  uint8_t tmp[ui::kMainRows];
  int k = 0;
  for (JsonVariantConst e : a) {
    const int item = e.is<const char*>() ? itemFromKey(e.as<const char*>()) : -1;
    if (!ui::rowItemValid(item)) return false;
    tmp[k++] = static_cast<uint8_t>(item);
  }
  memcpy(out, tmp, sizeof tmp);
  return true;
}

bool readThreshold(int item, JsonVariantConst v, ui::Threshold* t, char* err, size_t cap) {
  if (!v.is<JsonObjectConst>()) {
    setErr(err, cap, "thresholds.%s: object", itemKey(item));
    return false;
  }
  ui::Threshold r = *t;
  JsonVariantConst cond = v["cond"];
  if (!cond.isNull()) {
    if (!cond.is<const char*>() || !ui::condFromKey(cond.as<const char*>(), &r.cond)) {
      setErr(err, cap, "thresholds.%s.cond: over/under/in/out", itemKey(item));
      return false;
    }
  }
  const int n = ui::condValueCount(r.cond);
  const char* names[2] = {"warn", "danger"};
  float* dst[2] = {r.warn, r.danger};
  for (int k = 0; k < 2; ++k) {
    JsonVariantConst a = v[names[k]];
    if (a.isNull()) {
      if (r.cond != t->cond) {  // 조건을 바꾸면 값도 같이 보내야 함
        setErr(err, cap, "thresholds.%s: 조건을 바꾸면 warn·danger 필요", itemKey(item));
        return false;
      }
      continue;
    }
    if (!a.is<JsonArrayConst>() || a.size() != static_cast<size_t>(n)) {
      setErr(err, cap, "thresholds.%s: 값 개수가 조건과 다름", itemKey(item));
      return false;
    }
    for (int i = 0; i < n; ++i) {
      if (!a[i].is<float>()) {
        setErr(err, cap, "thresholds.%s: 숫자 아님", itemKey(item));
        return false;
      }
      dst[k][i] = a[i].as<float>();
    }
  }
  const ui::ThresholdError e = ui::validateThreshold(item, r);
  if (e != ui::ThresholdError::None) {
    if (err && cap) snprintf(err, cap, "thresholds.%s: %s", itemKey(item), ui::thresholdErrorText(e));
    return false;
  }
  *t = r;
  return true;
}

// "HH:MM" → 분. 범위·칸은 표의 range (취침 시각 ui::kSleepTimeRange: 00:00~23:50, 10분 단위)
bool readHhmm(JsonVariantConst v, const ui::NumberRange& r, int* out) {
  if (!v.is<const char*>()) return false;
  const char* s = v.as<const char*>();
  if (strlen(s) != 5 || s[2] != ':') return false;
  static const int kDigits[4] = {0, 1, 3, 4};
  for (int i = 0; i < 4; ++i)
    if (s[kDigits[i]] < '0' || s[kDigits[i]] > '9') return false;
  const int h = (s[0] - '0') * 10 + (s[1] - '0'), m = (s[3] - '0') * 10 + (s[4] - '0');
  if (h > 23 || m > 59) return false;
  const int k = h * 60 + m;
  if (k < r.min || k > r.max || (k - r.min) % r.step != 0) return false;
  *out = k;
  return true;
}

}  // namespace

bool applySettings(const char* body, cfg::Config* io, char* err, size_t cap) {
  JsonDocument doc;
  if (!parseBody(doc, body)) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  // 호출한 쪽의 사본에 바로 씀 (D6: 함수 안 사본 하나 줄임). 실패하면 *io가 일부 바뀌어 있으므로 버려야 함
  cfg::Config& c = *io;
  for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
    const char* k = kv.key().c_str();
    JsonVariantConst v = kv.value();
    const cfg::FieldSpec* f = cfg::findField(k);
    bool ok = true;
    if (strcmp(k, "remote_mode") == 0 || strcmp(k, "remote_allowed") == 0) {  // 원격 제어 허용은 기기 메뉴에서만 (원격으로 스스로 허용하지 못하게)
      setErr(err, cap, "remote_mode: 기기 메뉴에서만 바꿈");
      return false;
    }
    if (f != nullptr && f->json == cfg::Json::Bool) {
      ok = v.is<bool>();
      if (ok) cfg::fieldRef<bool>(c, *f) = v.as<bool>();
    } else if (f != nullptr && f->json == cfg::Json::Int) {
      ok = readSteppedInt(v, *f->range, &cfg::fieldRef<int>(c, *f));
    } else if (f != nullptr && f->json == cfg::Json::Choice) {
      ok = v.is<int>() && f->choices->has(v.as<int>());
      if (ok) cfg::fieldRef<int>(c, *f) = v.as<int>();
    } else if (f != nullptr && f->json == cfg::Json::Hhmm) {
      ok = readHhmm(v, *f->range, &cfg::fieldRef<int>(c, *f));
    } else if (f != nullptr && f->json == cfg::Json::Float) {
      ok = readFloat(v, f->frange->min, f->frange->max, &cfg::fieldRef<float>(c, *f));
    } else if (strcmp(k, "main_layout") == 0) {
      ok = readMainLayout(v, &c.ui.main_layout);
    } else if (strcmp(k, "main_rows") == 0) {
      ok = readMainRows(v, c.ui.main_rows);
    } else if (strcmp(k, "temp_source_mode") == 0) {
      ok = readTempMode(v, &c.ui.temp_source_mode);
    } else if (strcmp(k, "thresholds") == 0) {
      if (!v.is<JsonObjectConst>()) {
        setErr(err, cap, "thresholds: object");
        return false;
      }
      for (JsonPairConst t : v.as<JsonObjectConst>()) {
        const int item = itemFromKey(t.key().c_str());
        if (item < 0) {
          setErr(err, cap, "thresholds: 모르는 항목 %s", t.key().c_str());
          return false;
        }
        if (!readThreshold(item, t.value(), &c.ui.thr[item], err, cap)) return false;
      }
    } else {  // "subscribe"·"wifi_ssid"는 GET에만 (POST는 /api/subscribe·설정 모드로)
      setErr(err, cap, "모르는 키 %s", k);
      return false;
    }
    if (!ok) {
      setErr(err, cap, "%s: 범위 밖이거나 형식이 틀림", k);
      return false;
    }
  }
  if (c.v33_low_mv >= c.v33_high_mv) {  // 둘을 함께 보거나 하나만 바꿔도 (저장된 다른 쪽과)
    setErr(err, cap, "v33_low_mv < v33_high_mv 이어야 함");
    return false;
  }
  return true;
}

bool parseSubscribe(const char* body, char host[16], uint16_t* port, uint32_t* epoch, char* err, size_t cap) {
  JsonDocument doc;
  if (!parseBody(doc, body)) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  const char* h = doc["host"];
  if (h == nullptr || !cfg::isIpv4(h)) {
    setErr(err, cap, "host: IPv4 주소");
    return false;
  }
  if (!doc["port"].is<int>() || doc["port"].as<int>() < 1 || doc["port"].as<int>() > 65535) {
    setErr(err, cap, "port: 1~65535");
    return false;
  }
  JsonVariantConst t = doc["time"];
  uint32_t e = 0;
  if (!t.isNull()) {
    if (!t.is<uint32_t>() || !util::epochValid(t.as<uint32_t>())) {
      setErr(err, cap, "time: UTC epoch 초 (2024년 이후)");
      return false;
    }
    e = t.as<uint32_t>();
  }
  snprintf(host, 16, "%s", h);
  *port = static_cast<uint16_t>(doc["port"].as<int>());
  *epoch = e;
  return true;
}

bool parseControl(const char* body, remote::Request* out, char* err, size_t cap) {
  JsonDocument doc;
  if (!parseBody(doc, body)) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  remote::Request r;
  for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
    const char* k = kv.key().c_str();
    JsonVariantConst v = kv.value();
    if (strcmp(k, "cmd") == 0) {
      if (!v.is<const char*>() || !remote::cmdFromName(v.as<const char*>(), &r.cmd)) {
        setErr(err, cap, "cmd: 모르는 명령");
        return false;
      }
    } else if (strcmp(k, "hold_s") == 0) {
      if (!v.is<int>() || v.as<int>() < 0) {
        setErr(err, cap, "hold_s: 0 이상의 정수");
        return false;
      }
      r.hold_s = static_cast<uint32_t>(v.as<int>());
    } else if (strcmp(k, "value") == 0) {
      if (!v.is<int>()) {
        setErr(err, cap, "value: 정수");
        return false;
      }
      r.value = v.as<int>();
    } else {
      setErr(err, cap, "모르는 키 %s", k);
      return false;
    }
  }
  if (r.cmd == remote::Cmd::None) {
    setErr(err, cap, "cmd 필요");
    return false;
  }
  *out = r;
  return true;
}

bool parseCalibrateCo2(const char* body, int* ppm, char* err, size_t cap) {
  JsonDocument doc;
  if (!parseBody(doc, body)) {
    setErr(err, cap, "JSON 객체가 아님");
    return false;
  }
  if (!doc["ppm"].is<int>()) {
    setErr(err, cap, "ppm: 정수");
    return false;
  }
  const int v = doc["ppm"].as<int>();
  if (v < ui::kFrcRange.min || v > ui::kFrcRange.max) {
    if (err && cap) snprintf(err, cap, "ppm: %d~%d", ui::kFrcRange.min, ui::kFrcRange.max);
    return false;
  }
  *ppm = v;
  return true;
}

}  // namespace api
