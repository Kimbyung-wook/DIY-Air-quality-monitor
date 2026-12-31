// exp/st-sdk24: SmartThings Device SDK 2.4.2 직접 연결 (실험)
// 블루투스 뺀 판 (AQ_ST_NOBT, 사용자 2026-12-28 "블루투스 뺀 2.4로 실험 브랜치에 만들어줘"):
//   등록은 PC 도구 (SDK tools/manual_onboarding) → 결과 값을 시리얼 'st set'으로 넣음 (AES-GCM으로 NVS "aqst"에 저장)
//   → 'st start'에서 st_device_init으로 바로 MQTT(TLS, 인증서 검증 켜짐) 접속. 값이 없으면 시작 안 함
// 개인키는 화면·로그·API·시리얼로 내보내지 않음 ('st show'는 "있음"만)
#include "st_direct.h"

#if defined(AQ_ST_SDK) && AQ_ST_SDK
#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>

#include "net_logic.h"
#include "snapshot.h"
#include "st_cloud.h"
#include "storage/storage.h"
#if defined(AQ_ST_PORT) && AQ_ST_PORT
#include "st_port.h"  // 서버 시각 한 번 규칙 (exp/st-server-time)
#endif
extern "C" {
#include "st_dev.h"
}

#if !defined(AQ_ST_NOBT) || !AQ_ST_NOBT
// Arduino initArduino()는 btInUse()가 false면 BT 컨트롤러 DRAM(0xdb5c = 56,156 B)을 힙에 돌려줌 → SDK의 BLE 시작이 실패.
// BLE 판은 true여야 함 = 그 56KB를 부팅부터 힙에서 뺌. 블루투스 뺀 판은 정의하지 않음 (Arduino 기본 false → 힙으로 돌아옴)
extern "C" bool btInUse() { return true; }
#endif

namespace st_direct {

namespace {

enum class State : uint8_t { Idle, Starting, Connecting, Connected, Disconnected, Deleted, Failed };
const char* stateName(State s) {
  switch (s) {
    case State::Idle: return "시작 안 함";
    case State::Starting: return "시작 중";
    case State::Connecting: return "접속 중";
    case State::Connected: return "연결됨";
    case State::Disconnected: return "끊김 (SDK가 다시 접속)";
    case State::Deleted: return "앱에서 기기 삭제됨";
    default: return "실패";
  }
}

IOT_CTX* g_ctx = nullptr;
volatile State g_state = State::Idle;
bool g_paused = false;        // 'st stop' (SDK엔 연결만 끊는 함수가 없음 → 보내기만 멈춤)
bool g_auto_send = false;     // 연결 방식 판단 (app/st_mode_ctl): 허브로 돌아가면 false
int8_t g_cred_ready = -1;     // credReady() 기억 (-1 = 아직 안 읽음)
stc::Cred g_cred;             // 실행 중엔 SDK가 가리킴 (st_device_init이 일부만 복사) → 시작한 뒤엔 지우지 않음
stc::Publisher g_pub;
IOT_CAP_HANDLE* g_caps[stc::kItemCount] = {};
stc::TextPublisher g_status_pub;  // 센서 상태 글
IOT_CAP_HANDLE* g_status_cap = nullptr;
uint32_t g_sent = 0, g_failed = 0, g_rate_limited = 0;
int g_last_err = 0;

void statusCb(st_device_status status, void*) {
  if (status == ST_DEVICE_STATUS_CLOUD_CONNECTED) {
    g_state = State::Connected;
#if defined(AQ_ST_PORT) && AQ_ST_PORT
    aq_st_port_arm_server_time();  // 접속 성공: 다음 끊김 뒤 재접속은 새 시도 → 서버 시각을 다시 한 번 받을 수 있음
    aq_st_port_clear_fake_time();  // 일부러 오래된 시각(exp/st-ntp)이 거절 없이 접속됨 → 끝, 추정 그대로
#endif
  } else if (status == ST_DEVICE_STATUS_CLOUD_DISCONNECTED) {
    if (g_state != State::Deleted) g_state = State::Disconnected;
  }
}

void notiCb(iot_noti_data_t* noti, void*) {
  if (!noti) return;
  if (noti->type == IOT_NOTI_TYPE_DEV_DELETED) g_state = State::Deleted;
  if (noti->type == IOT_NOTI_TYPE_RATE_LIMIT) ++g_rate_limited;
}

bool loadCred(stc::Cred* c) {
  char buf[storage::kStCredMax];
  const size_t n = storage::loadStCred(buf, sizeof buf);
  const bool ok = n > 0 && stc::parse(buf, n, c);
  memset(buf, 0, sizeof buf);
  if (!ok) *c = stc::Cred();
  return ok;
}

bool saveCred(const stc::Cred& c) {
  char buf[storage::kStCredMax];
  const size_t n = stc::serialize(c, buf, sizeof buf);
  const bool ok = n > 0 && storage::saveStCred(buf, n);
  memset(buf, 0, sizeof buf);
  return ok;
}

void cmdSet(const char* rest) {
  char name[16];
  const char* sp = strchr(rest, ' ');
  if (!sp || sp == rest || static_cast<size_t>(sp - rest) >= sizeof name) {
    Serial.println("[st] 사용법: st set <이름> <값>  (이름: device_id server_url sn pubkey prikey mnid dip_id dip_major dip_minor)");
    return;
  }
  memcpy(name, rest, sp - rest);
  name[sp - rest] = '\0';
  const int f = stc::fieldByName(name);
  stc::Cred c;
  loadCred(&c);
  const stc::SetResult r = f < 0 ? stc::SetResult::UnknownField : stc::setField(c, f, sp + 1);
  if (r == stc::SetResult::UnknownField) {
    Serial.printf("[st] 모르는 이름: %s\n", name);
  } else if (r == stc::SetResult::BadValue) {
    Serial.printf("[st] %s 값 형식이 틀림 (저장 안 함)\n", name);
  } else if (!saveCred(c)) {
    Serial.println("[st] 저장 실패");
  } else if (stc::isSecret(f)) {
    Serial.printf("[st] %s 저장 (값은 표시 안 함)\n", name);
  } else {
    Serial.printf("[st] %s 저장\n", name);
  }
  stc::wipe(&c);
  g_cred_ready = -1;
  if (g_ctx) Serial.println("[st] 실행 중인 연결엔 재부팅 뒤 적용");
}

void cmdShow() {
  stc::Cred c;
  const bool any = loadCred(&c);
  Serial.printf("[st] 등록 값 (%s)\n", any ? "저장됨" : "없음");
  for (int f = 0; f < stc::kFieldCount; ++f) {
    if (!stc::hasField(c, f)) {
      Serial.printf("  %-10s 없음\n", stc::fieldName(f));
    } else if (stc::isSecret(f)) {
      Serial.printf("  %-10s 있음 (표시 안 함)\n", stc::fieldName(f));
    } else if (f == stc::kDipMajor || f == stc::kDipMinor) {
      Serial.printf("  %-10s %d\n", stc::fieldName(f), f == stc::kDipMajor ? c.dip_major : c.dip_minor);
    } else {
      char buf[storage::kStCredMax];
      const size_t n = stc::serialize(c, buf, sizeof buf);
      // 그 칸 줄만 찾아 보여 줌
      const char* key = stc::fieldName(f);
      const size_t kl = strlen(key);
      for (size_t i = 0; i < n;) {
        size_t e = i;
        while (e < n && buf[e] != '\n') ++e;
        if (e - i > kl && strncmp(buf + i, key, kl) == 0 && buf[i + kl] == '=')
          Serial.printf("  %-10s %.*s\n", key, static_cast<int>(e - i - kl - 1), buf + i + kl + 1);
        i = e + 1;
      }
      memset(buf, 0, sizeof buf);
    }
  }
  stc::wipe(&c);
}

void cmdClear(const char* rest) {
  if (strcmp(rest, "confirm") != 0) {
    Serial.println("[st] 등록 값을 지우려면: st clear confirm  (SmartThings 앱의 기기는 그대로, 다시 쓰려면 PC 도구로 새로 등록)");
    return;
  }
  const bool ok = storage::eraseStCred();
  g_cred_ready = -1;
  Serial.printf("[st] 등록 값 지움 %s\n", ok ? "OK" : "일부 실패");
  if (g_ctx) Serial.println("[st] 실행 중인 연결은 재부팅해야 끝남");
}

st_mode::StartResult startDevice() {
  if (g_ctx) return st_mode::StartResult::Ok;
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[st] Wi-Fi 연결 뒤에 시작");
    return st_mode::StartResult::Fail;
  }
  if (!loadCred(&g_cred)) {
    Serial.println("[st] 등록 값 없음 → 시작 안 함 (st set ...)");
    g_cred_ready = 0;
    return st_mode::StartResult::NoCred;
  }
  const int miss = stc::firstMissing(g_cred);
  if (miss >= 0) {
    Serial.printf("[st] 등록 값 빠짐: %s → 시작 안 함\n", stc::fieldName(miss));
    stc::wipe(&g_cred);
    g_cred_ready = 0;
    return st_mode::StartResult::NoCred;
  }
  g_state = State::Starting;
#if defined(AQ_ST_PORT) && AQ_ST_PORT
  aq_st_port_arm_server_time();  // 새 접속 시도: 서버 시각 한 번 허용
#endif
  st_device_config_t cfg;
  memset(&cfg, 0, sizeof cfg);
  cfg.device_id = g_cred.device_id;
  cfg.server_url = g_cred.server_url;
  cfg.id_method = ST_IDENTITY_METHOD_MANUAL_ED25519;
  cfg.identity.ed25519.sn = g_cred.sn;
  cfg.identity.ed25519.pubkey = g_cred.pubkey;
  cfg.identity.ed25519.prikey = g_cred.prikey;
  cfg.mnId = g_cred.mnid;
  cfg.dip_id = g_cred.dip_id;
  cfg.dip_major_version = g_cred.dip_major;
  cfg.dip_minor_version = g_cred.dip_minor;
  g_ctx = st_device_init(&cfg);
  if (!g_ctx) {
    g_state = State::Failed;
    stc::wipe(&g_cred);
    Serial.println("[st] st_device_init 실패 (등록 값 확인)");
    return st_mode::StartResult::Fail;
  }
  st_conn_set_noti_cb(g_ctx, notiCb, nullptr);
  for (int i = 0; i < stc::kItemCount; ++i)
    g_caps[i] = st_cap_handle_init(g_ctx, "main", stc::itemCapability(i), nullptr, nullptr);
  g_status_cap = st_cap_handle_init(g_ctx, "main", stc::kStatusCap, nullptr, nullptr);
  g_pub.reset();
  g_status_pub.reset();
  g_paused = false;
  const int err = st_conn_start(g_ctx, statusCb, nullptr, nullptr);
  g_last_err = err;
  g_state = err == 0 ? State::Connecting : State::Failed;
  Serial.printf("[st] st_conn_start %s (%d)\n", err == 0 ? "OK" : "실패", err);
  return st_mode::StartResult::Ok;  // st_conn_start 실패는 g_ctx가 남아 run()이 Failed (다시 쓰려면 재부팅)
}

void cmdStart() {
  if (g_ctx) {
    g_paused = false;
    Serial.printf("[st] 이미 시작함 (%s), 보내기 다시 켬%s\n", stateName(g_state),
                  g_auto_send ? "" : " (연결 방식 판단이 허브 쪽이라 지금은 안 보냄)");
    return;
  }
  startDevice();  // 수동 시작: 연결 방식과 관계없이 (보내기는 연결 방식 판단이 정함)
}

void printTask(const char* name) {
  // FreeRTOS 이름은 15자까지. 더 길면 xTaskGetHandle이 assert로 멈춤 ("MQTTSocketListen" 16자, 기기에서 확인 2026-12-28)
  char key[configMAX_TASK_NAME_LEN];
  strlcpy(key, name, sizeof key);
  TaskHandle_t h = xTaskGetHandle(key);
  if (!h) {
    Serial.printf("  스택 여유 %-16s (없음)\n", name);
    return;
  }
  Serial.printf("  스택 여유 %-16s %u B\n", name, static_cast<unsigned>(uxTaskGetStackHighWaterMark(h)));
}

void cmdStatus() {
  stc::Cred c;
  const bool have = loadCred(&c);
  const int miss = have ? stc::firstMissing(c) : 0;
  stc::wipe(&c);
  Serial.printf("[st] 상태 %s%s%s, 등록 값 %s\n", stateName(g_state), g_paused ? " (st stop)" : "",
                g_auto_send ? "" : " (연결 방식: 보내기 꺼짐)",
                !have ? "없음" : (miss < 0 ? "다 있음" : stc::fieldName(miss)));
  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  Serial.printf("  힙 남음 %u B, 최대 블록 %u B, 부팅 뒤 최소 %u B\n", static_cast<unsigned>(heap_caps_get_free_size(caps)),
                static_cast<unsigned>(heap_caps_get_largest_free_block(caps)),
                static_cast<unsigned>(heap_caps_get_minimum_free_size(caps)));
  printTask("loopTask");
  printTask("iot-task");
  printTask("MQTTSocketListen");
  Serial.printf("  보냄 %u, 실패 %u, 전송 제한 알림 %u, 마지막 오류 %d\n", static_cast<unsigned>(g_sent),
                static_cast<unsigned>(g_failed), static_cast<unsigned>(g_rate_limited), g_last_err);
}

// 값 → 보내도 되는지 (없음·무시·예열·오류 센서 값은 안 보냄)
bool sensorOk(const ui::Snapshot& s, int id) {
  if (id < 0 || id >= ui::kSensorCount || s.sensorIgnored(id)) return false;
  const ui::SensorState st = s.sensors[id];
  return st == ui::SensorState::Ok || st == ui::SensorState::Warmup;  // Warmup은 값마다 warm_left로 거름
}
int tempSensor(ui::TempSource t) {
  switch (t) {
    case ui::TempSource::Sht45: return ui::kSht45;
    case ui::TempSource::Sen68: return ui::kSen68;
    case ui::TempSource::Scd41: return ui::kScd41;
    default: return -1;
  }
}
}  // namespace

#if !defined(AQ_ST_NOBT) || !AQ_ST_NOBT
volatile bool g_enable = false;

namespace {
// 예제 switch_example의 자리표시자 그대로 (가짜). BLE 온보딩 판은 용량 측정용, 실제로 시작하지 않음
const char kOnboarding[] =
    "{\"onboardingConfig\":{\"deviceOnboardingId\":\"NAME\",\"mnId\":\"MNID\",\"setupId\":\"999\","
    "\"vid\":\"VID\",\"deviceTypeId\":\"TYPE\",\"ownershipValidationTypes\":[\"JUSTWORKS\",\"BUTTON\",\"PIN\",\"QR\"],"
    "\"identityType\":\"ED25519\",\"deviceIntegrationProfileKey\":{\"id\":\"DIP_UUID\",\"majorVersion\":0,"
    "\"minorVersion\":1}}}";
const char kDeviceInfo[] =
    "{\"deviceInfo\":{\"firmwareVersion\":\"firmwareVersion_here\",\"privateKey\":\"privateKey_here\","
    "\"publicKey\":\"publicKey_here\",\"serialNumber\":\"serialNumber_here\"}}";
}  // namespace

bool begin() {
  if (g_ctx) return true;
  g_ctx = st_conn_init((unsigned char*)kOnboarding, sizeof(kOnboarding) - 1, (unsigned char*)kDeviceInfo,
                       sizeof(kDeviceInfo) - 1);
  if (!g_ctx) return false;
  st_conn_set_noti_cb(g_ctx, notiCb, nullptr);
  for (int i = 0; i < stc::kItemCount; ++i)
    g_caps[i] = st_cap_handle_init(g_ctx, "main", stc::itemCapability(i), nullptr, nullptr);
  g_status_cap = st_cap_handle_init(g_ctx, "main", stc::kStatusCap, nullptr, nullptr);
  static iot_pin_t pin;
  memcpy(pin.pin, "12345678", sizeof(pin.pin));
  return st_conn_start(g_ctx, statusCb, nullptr, &pin) == 0;
}
#endif

void command(const char* args) {
  if (strncmp(args, "set ", 4) == 0) {
    cmdSet(args + 4);
  } else if (strcmp(args, "show") == 0) {
    cmdShow();
  } else if (strncmp(args, "clear", 5) == 0) {
    cmdClear(args[5] == ' ' ? args + 6 : "");
  } else if (strcmp(args, "start") == 0) {
    cmdStart();
  } else if (strcmp(args, "stop") == 0) {
    g_paused = true;
    Serial.println("[st] 보내기 멈춤. SDK에 연결만 끊는 함수가 없어 (st_conn_cleanup은 서버의 기기까지 지움) 연결은 재부팅해야 끝남");
  } else if (strcmp(args, "status") == 0) {
    cmdStatus();
  } else {
    Serial.println("[st] 명령: st set <이름> <값> | st show | st clear confirm | st start | st stop | st status");
  }
}

namespace {
bool sendEvents(IOT_EVENT** ev, uint8_t n) {
  const int seq = st_cap_send_attr(ev, n);
  for (uint8_t k = 0; k < n; ++k) st_cap_free_attr(ev[k]);
  if (seq < 0) {
    g_failed += n;
    g_last_err = seq;
    return false;  // 기록 안 함 → 다음에 다시
  }
  g_sent += n;
  return true;
}

// pick 중 표준(custom = false) 또는 커스텀 항목만 한 메시지로
void sendItems(const bool pick[stc::kItemCount], const float r[stc::kItemCount], bool custom, uint32_t now) {
  IOT_EVENT* ev[stc::kItemCount];
  bool done[stc::kItemCount] = {};
  uint8_t n = 0;
  for (int i = 0; i < stc::kItemCount; ++i) {
    if (!pick[i] || stc::itemCustom(i) != custom) continue;
    iot_cap_val_t val;
    memset(&val, 0, sizeof val);
    val.type = IOT_CAP_VAL_TYPE_NUMBER;
    val.number = round(static_cast<double>(r[i]) * 1000.0) / 1000.0;  // float 꼬리(24.100000381) 없이
    IOT_EVENT* e = st_cap_create_attr(g_caps[i], stc::itemAttribute(i), &val, stc::itemUnit(i), nullptr);
    if (!e) continue;
    ev[n++] = e;
    done[i] = true;
  }
  if (n > 0 && sendEvents(ev, n)) g_pub.sent(done, r, now);
}

void sendStatus(const ui::Snapshot& s, uint32_t now) {
  static_assert(stc::kStatusSensors == ui::kSensorCount, "센서 수가 다름");
  if (!g_status_cap) return;
  const char* st[ui::kSensorCount];
  for (int i = 0; i < ui::kSensorCount; ++i) st[i] = s.sensorIgnored(i) ? nullptr : net::sensorStateKey(s.sensors[i]);
  char text[stc::kStatusCap_B];
  stc::sensorSummary(st, text, sizeof text);
  if (!g_status_pub.due(text, now)) return;
  iot_cap_val_t val;
  memset(&val, 0, sizeof val);
  val.type = IOT_CAP_VAL_TYPE_STRING;
  val.string = text;
  IOT_EVENT* e = st_cap_create_attr(g_status_cap, stc::kStatusAttr, &val, nullptr, nullptr);
  if (e && sendEvents(&e, 1)) g_status_pub.sent(text, now);
}

}  // namespace

void publish(const ui::Snapshot& s, uint32_t now) {
  if (!g_ctx || g_paused || !g_auto_send || g_state != State::Connected) return;
  const float v[stc::kItemCount] = {s.co2_ppm, s.co_ppm, s.pm1, s.pm25, s.pm10,
                                    s.hcho_ppb / 1000.0f /* 표준 capability는 ppm만 (ppb 없음) */, s.temp_c, s.rh,
                                    s.voc_index, s.nox_index, s.pm25};
  const int src[stc::kItemCount] = {ui::kScd41, ui::kZe07, ui::kSen68, ui::kSen68, ui::kSen68, ui::kSen68,
                                    tempSensor(s.temp_source), tempSensor(s.temp_source), ui::kSen68, ui::kSen68,
                                    ui::kSen68};
  const int warm[stc::kItemCount] = {ui::kWarmCo2, ui::kWarmCo, ui::kWarmPm, ui::kWarmPm, ui::kWarmPm,
                                     ui::kWarmHcho, -1, -1, ui::kWarmVoc, ui::kWarmNox, ui::kWarmPm};
  bool ok[stc::kItemCount];
  for (int i = 0; i < stc::kItemCount; ++i)
    ok[i] = g_caps[i] != nullptr && sensorOk(s, src[i]) && (warm[i] < 0 || s.warm_left_s[warm[i]] == 0);
  bool pick[stc::kItemCount];
  float r[stc::kItemCount];
  if (g_pub.pick(v, ok, now, pick, r) > 0) {
    sendItems(pick, r, false, now);
    sendItems(pick, r, true, now);
  }
  sendStatus(s, now);
}

bool credReady() {
  if (g_cred_ready < 0) {
    stc::Cred c;
    g_cred_ready = loadCred(&c) && stc::firstMissing(c) < 0 ? 1 : 0;
    stc::wipe(&c);
  }
  return g_cred_ready == 1;
}

st_mode::StartResult start() { return startDevice(); }

st_mode::Run run() {
  if (!g_ctx) return st_mode::Run::NotStarted;
  switch (g_state) {
    case State::Connected: return st_mode::Run::Connected;
    case State::Disconnected: return st_mode::Run::Disconnected;
    case State::Deleted: return st_mode::Run::Deleted;
    case State::Failed: return st_mode::Run::Failed;
    default: return st_mode::Run::Connecting;
  }
}

void setAutoSend(bool on) { g_auto_send = on; }

}  // namespace st_direct

#if defined(AQ_ST_NOBT) && AQ_ST_NOBT
// 서버가 값을 거절하면 알림(event: error)으로 이유를 보내지만 SDK는 버림 → 로그에만 남기고 그대로 넘김
// (링커 --wrap=iot_noti_sub_cb, platformio.ini env:esp32_st24_nobt)
extern "C" {
struct iot_context;
void __real_iot_noti_sub_cb(struct iot_context* ctx, char* payload);
void __wrap_iot_noti_sub_cb(struct iot_context* ctx, char* payload) {
  static uint32_t last_ms = 0;
  static bool any = false;
  if (payload && strstr(payload, "\"error\"") && (!any || millis() - last_ms >= 10000)) {
    any = true;
    last_ms = millis();
    const char* d = strstr(payload, "\"details\"");  // 있으면 거절한 항목부터
    Serial.printf("[st] 서버가 거절: %.400s\n", d ? d : payload);
  }
  __real_iot_noti_sub_cb(ctx, payload);
}
}
#endif
#endif  // AQ_ST_SDK
