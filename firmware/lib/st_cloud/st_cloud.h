// exp/st-sdk24: SmartThings 직접 연결(블루투스 뺀 SDK 2.4)의 하드웨어 무관 부분 (native 시험 test_st_cloud)
//   1) 등록 값 (PC 도구 manual_onboarding 결과): 칸 검사·직렬화. 기기는 암호화해 NVS에 저장 (src/st, secure_store)
//   2) 보내기 규칙: 바뀐 값만, 항목마다 최소 60초, 60초 창에 최대 kMaxPerWindow개 (SDK 제한 분당 50 안)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace stc {

// --- 등록 값 ---
struct Cred {
  char device_id[37] = "";    // UUID (manual_onboarding이 준 deviceId)
  char server_url[96] = "";   // "ssl://mqtt-....smartthings.com:8883"
  char sn[33] = "";           // 일련번호 (device_info serialNumber)
  char pubkey[64] = "";       // ED25519 공개키 base64 (44자)
  char prikey[64] = "";       // ED25519 개인키 base64 (44자). 화면·로그·API로 내보내지 않음
  char mnid[8] = "";          // mnId (4자)
  char dip_id[37] = "";       // 기기 프로필 UUID
  int dip_major = -1, dip_minor = -1;
};

// 칸 이름 (시리얼 'st set <이름> <값>'과 저장 형식이 같은 이름)
enum Field : uint8_t { kDeviceId, kServerUrl, kSn, kPubkey, kPrikey, kMnid, kDipId, kDipMajor, kDipMinor, kFieldCount };
const char* fieldName(int f);
int fieldByName(const char* name);  // 없으면 -1
bool isSecret(int f);               // 개인키

enum class SetResult : uint8_t { Ok, UnknownField, BadValue };
SetResult setField(Cred& c, int f, const char* value);
bool hasField(const Cred& c, int f);
// 다 찼으면 -1, 아니면 처음 빠진 칸
int firstMissing(const Cred& c);

// "이름=값\n" 줄들. 쓴 길이 (넘치면 0)
size_t serialize(const Cred& c, char* out, size_t cap);
// serialize 결과를 읽음. 형식이 틀리거나 값이 틀리면 false (*c는 빈 값)
bool parse(const char* in, size_t n, Cred* c);
void wipe(Cred* c);  // 비밀값이 메모리에 남지 않게 0으로

// --- 보내기 규칙 ---
enum Item : uint8_t { kCo2, kCo, kPm1, kPm25, kPm10, kHcho, kTemp, kRh, kVoc, kNox,
                      kPm25Dust /* dustSensor의 PM2.5 칸. 안 보내면 앱에 NaN으로 남음 (Edge 드라이버도 둘 다 보냄) */, kItemCount };
const char* itemCapability(int i);  // SmartThings 표준 또는 커스텀 capability (edge-driver/capabilities와 같음)
// 커스텀 항목 (VOC·NOx). 개발자 사이트 프로필에 없으면 서버가 메시지를 통째로 거절할 수 있어 표준 항목과 따로 보냄
bool itemCustom(int i);
const char* itemAttribute(int i);
const char* itemUnit(int i);  // 단위가 없으면 nullptr
float itemStep(int i);  // 보낼 때 반올림하는 단위 (이만큼 바뀌어야 "바뀐 값")

constexpr uint32_t kMinIntervalMs = 60000;
constexpr uint32_t kWindowMs = 60000;
constexpr int kMaxPerWindow = 40;  // SDK CONFIG_STDK_IOT_CORE_PUBLISH_RATE_LIMIT_COUNT 50보다 작게

class Publisher {
 public:
  // 이번에 보낼 항목을 out[]에 표시, 값은 반올림해 rounded[]에. 보낼 개수. ok[i] = 값이 있고 센서 정상 (없음·무시·예열·오류 아님)
  int pick(const float v[kItemCount], const bool ok[kItemCount], uint32_t now, bool out[kItemCount],
           float rounded[kItemCount]);
  // 실제로 보냈으면 기록 (실패면 부르지 않음 → 다음에 다시)
  void sent(const bool which[kItemCount], const float rounded[kItemCount], uint32_t now);
  void reset();

 private:
  bool have_[kItemCount] = {};
  float last_[kItemCount] = {};
  uint32_t last_ms_[kItemCount] = {};
  uint32_t window_start_ = 0;
  int window_count_ = 0;
  bool window_valid_ = false;
};

// --- 센서 상태 글 (커스텀 sensorStatus.summary, Edge 드라이버 convert.lua sensor_summary와 같은 글) ---
constexpr char kStatusCap[] = "towerbrook05775.sensorStatus";
constexpr char kStatusAttr[] = "summary";
constexpr int kStatusSensors = 4;  // sen68, scd41, sht45, ze07
constexpr size_t kStatusCap_B = 128;
// state[i] = "ok" "missing" "warmup" "error", nullptr = 무시한 센서 (건너뜀). 모두 정상이면 "정상"
void sensorSummary(const char* const state[kStatusSensors], char* out, size_t cap);

// 바뀐 글만, 최소 kMinIntervalMs 간격
class TextPublisher {
 public:
  bool due(const char* text, uint32_t now) const;
  void sent(const char* text, uint32_t now);  // 보냈을 때만
  void reset() { *this = TextPublisher(); }

 private:
  char last_[kStatusCap_B] = "";
  uint32_t last_ms_ = 0;
  bool have_ = false;
};

}  // namespace stc
