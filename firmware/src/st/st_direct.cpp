// exp/st-sdk24: SmartThings Device SDK 2.4.2 직접 연결 (용량 실측용)
// device_info·onboarding_config는 가짜 자리표시자 (진짜 키·MNID 아님, 삼성 서버 접속 시험 안 함)
#include "st_direct.h"

#if defined(AQ_ST_SDK) && AQ_ST_SDK
#include <math.h>
#include <string.h>

#include "snapshot.h"
extern "C" {
#include "st_dev.h"
}

// Arduino initArduino()는 btInUse()가 false면 BT 컨트롤러 DRAM(0xdb5c = 56,156 B)을 힙에 돌려줌 → SDK의 BLE 시작이 실패.
// SDK를 쓰려면 true여야 함 = 그 56KB를 부팅부터 힙에서 뺌 (지금 펌웨어는 false라 힙에 들어가 있음)
extern "C" bool btInUse() { return true; }

namespace st_direct {

volatile bool g_enable = false;

namespace {
// 예제 switch_example의 자리표시자 그대로 (가짜). 실제 기기에는 Developer Workspace에서 만든 값이 필요
const char kOnboarding[] =
    "{\"onboardingConfig\":{\"deviceOnboardingId\":\"NAME\",\"mnId\":\"MNID\",\"setupId\":\"999\","
    "\"vid\":\"VID\",\"deviceTypeId\":\"TYPE\",\"ownershipValidationTypes\":[\"JUSTWORKS\",\"BUTTON\",\"PIN\",\"QR\"],"
    "\"identityType\":\"ED25519\",\"deviceIntegrationProfileKey\":{\"id\":\"DIP_UUID\",\"majorVersion\":0,"
    "\"minorVersion\":1}}}";
const char kDeviceInfo[] =
    "{\"deviceInfo\":{\"firmwareVersion\":\"firmwareVersion_here\",\"privateKey\":\"privateKey_here\","
    "\"publicKey\":\"publicKey_here\",\"serialNumber\":\"serialNumber_here\"}}";

IOT_CTX* g_ctx = nullptr;
volatile bool g_connected = false;
uint32_t g_last_ms = 0;
constexpr uint32_t kPublishMs = 60000;

struct Cap {
  const char* capability;
  const char* attribute;
  const char* unit;
  IOT_CAP_HANDLE* handle;
};
// 우리 값 → 표준 capability (Edge 드라이버 profiles/aq-monitor.yml과 같은 짝)
Cap g_caps[] = {
    {"carbonDioxideMeasurement", "carbonDioxide", "ppm", nullptr},
    {"temperatureMeasurement", "temperature", "C", nullptr},
    {"relativeHumidityMeasurement", "humidity", "%", nullptr},
    {"fineDustSensor", "fineDustLevel", "\xCE\xBCg/m^3", nullptr},
    {"dustSensor", "dustLevel", "\xCE\xBCg/m^3", nullptr},
    {"veryFineDustSensor", "veryFineDustLevel", "\xCE\xBCg/m^3", nullptr},
    {"carbonMonoxideMeasurement", "carbonMonoxideLevel", "ppm", nullptr},
    {"formaldehydeMeasurement", "formaldehydeLevel", "ppb", nullptr},
};
constexpr int kCapCount = sizeof(g_caps) / sizeof(g_caps[0]);

void statusCb(st_device_status status, void*) {
  g_connected = (status == ST_DEVICE_STATUS_CLOUD_CONNECTED);
}

void notiCb(iot_noti_data_t* noti, void*) {
  if (noti && noti->type == IOT_NOTI_TYPE_DEV_DELETED) g_connected = false;
}

IOT_EVENT* makeNumber(const Cap& c, float v) {
  iot_cap_val_t val;
  memset(&val, 0, sizeof(val));
  val.type = IOT_CAP_VAL_TYPE_NUMBER;
  val.number = v;
  return st_cap_create_attr(c.handle, c.attribute, &val, c.unit, nullptr);
}
}  // namespace

bool begin() {
  if (g_ctx) return true;
  g_ctx = st_conn_init((unsigned char*)kOnboarding, sizeof(kOnboarding) - 1, (unsigned char*)kDeviceInfo,
                       sizeof(kDeviceInfo) - 1);
  if (!g_ctx) return false;
  st_conn_set_noti_cb(g_ctx, notiCb, nullptr);
  for (int i = 0; i < kCapCount; ++i) g_caps[i].handle = st_cap_handle_init(g_ctx, "main", g_caps[i].capability, nullptr, nullptr);
  static iot_pin_t pin;
  memcpy(pin.pin, "12345678", sizeof(pin.pin));
  return st_conn_start(g_ctx, statusCb, nullptr, &pin) == 0;
}

void publish(const ui::Snapshot& s, uint32_t now) {
  if (!g_ctx || !g_connected) return;
  if (g_last_ms != 0 && now - g_last_ms < kPublishMs) return;
  g_last_ms = now;
  const float v[kCapCount] = {s.co2_ppm, s.temp_c, s.rh, s.pm25, s.pm10, s.pm1, s.co_ppm, s.hcho_ppb};
  IOT_EVENT* ev[kCapCount];
  uint8_t n = 0;
  for (int i = 0; i < kCapCount; ++i) {
    if (!g_caps[i].handle || isnan(v[i])) continue;
    IOT_EVENT* e = makeNumber(g_caps[i], v[i]);
    if (e) ev[n++] = e;
  }
  if (n) st_cap_send_attr(ev, n);
  for (uint8_t i = 0; i < n; ++i) st_cap_free_attr(ev[i]);
}

}  // namespace st_direct
#endif  // AQ_ST_SDK
