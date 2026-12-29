#include "storage/storage.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_mac.h>
#include <esp_random.h>
#include <mbedtls/gcm.h>
#include <mbedtls/sha256.h>
#include <sys/stat.h>

#include "history_compact.h"
#include "storage/evlog_store.h"
#include "secure_store.h"

namespace storage {

namespace {

// 1분 점(1시간 그래프, DEC-DATA-02)·10분 점(24시간)
constexpr int kFileCount = 2;
const char* kFile[kFileCount] = {"/h1.bin", "/h24.bin"};
const char* kTmp[kFileCount] = {"/h1.tmp", "/h24.tmp"};  // 정리 중 임시 파일 (파일마다 따로: 끊긴 정리 복구 때 섞이지 않게)
// 0.3.2에서 없앤 30일 기록 (4시간 점): 남아 있으면 부팅 때 지움 (LittleFS 최대 약 47KB 확보)
const char* kOldFiles[2] = {"/h30.bin", "/h30.tmp"};
bool g_fs_ok = false;

// 파일이 있는지: LittleFS.exists()는 안에서 "r"로 열어 보다가 없으면 vfs_api 오류 로그
// "open(): … does not exist, no permits for creation"을 남김 (arduino-esp32 VFSImpl::exists). stat은 로그 없음
bool fsExists(const char* path) {
  char full[48];
  snprintf(full, sizeof full, "/littlefs%s", path);
  struct stat st;
  return stat(full, &st) == 0;
}

}  // namespace

bool fsMounted() { return g_fs_ok; }

namespace {

int fileIndex(int period) { return period == hist::k1h ? 0 : 1; }

// LittleFS를 hist::FileIo로 (정리 로직은 lib/history/history_compact, native 시험)
class LittleFsIo : public hist::FileIo {
 public:
  bool openRead(const char* path, size_t* size) override {
    // 없는 파일을 "r"로 열면 Arduino vfs_api가 "[E][vfs_api.cpp] open(): ... does not exist" 오류 로그를 남김 → 먼저 확인
    if (!fsExists(path)) return false;
    r_ = LittleFS.open(path, "r");
    if (!r_) return false;
    *size = r_.size();
    return true;
  }
  bool seekRead(size_t pos) override { return r_.seek(pos); }
  size_t read(uint8_t* buf, size_t n) override { return r_.read(buf, n); }
  void closeRead() override { r_.close(); }
  bool openWrite(const char* path) override {
    w_ = LittleFS.open(path, "w");
    return static_cast<bool>(w_);
  }
  size_t write(const uint8_t* buf, size_t n) override { return w_.write(buf, n); }
  void closeWrite() override { w_.close(); }
  bool exists(const char* path) override { return fsExists(path); }
  bool remove(const char* path) override { return LittleFS.remove(path); }
  bool rename(const char* from, const char* to) override { return LittleFS.rename(from, to); }

 private:
  File r_, w_;
};

// 기록이 2N개를 넘으면 마지막 N개만 남겨 다시 쓴다 (하루 한 번쯤). 512B 스택 버퍼로 나눠 복사 (예전: 최대 23.8KB malloc)
void compactIfNeeded(int period) {
  const char* path = kFile[fileIndex(period)];
  LittleFsIo io;
  uint8_t buf[512];
  size_t before = 0, after = 0;
  const hist::CompactResult res = hist::compactRecords(io, path, kTmp[fileIndex(period)], hist::kRecordSize,
                                                       hist::Recorder::capacity(period), buf, sizeof buf, &before, &after);
  if (res == hist::CompactResult::kDone)
    Serial.printf("[hist] %s 정리: %u → %u개\n", path, static_cast<unsigned>(before), static_cast<unsigned>(after));
  else if (res != hist::CompactResult::kNotNeeded)
    Serial.printf("[hist] %s 정리 실패: %s (기록 %u개)\n", path, hist::compactResultText(res),
                  static_cast<unsigned>(before));
}

}  // namespace

// --- 설정 암호화 (DEC-SEC-02) -------------------------------------------------------------
// 설정 덩어리 전체(Wi-Fi SSID·비밀번호, API 토큰 = OTA 비밀번호 포함)를 lib/secure_store로 감싸 "blob_e"에 저장.
// 여기는 기기 쪽 부품만: AES-256-GCM 엔진(mbedtls), 키 공급원(공장 MAC → SHA-256), 하드웨어 난수.
// 키 공급원은 나중에 eFuse HMAC 키로 바꿀 수 있게 분리 (eFuse 굽기는 되돌릴 수 없어 자동 실행 안 함).
namespace {

const uint8_t kAad[] = {'a', 'q', 'c', 'f', 'g'};

class GcmAead : public secure::Aead {
 public:
  bool seal(const uint8_t key[secure::kKeyLen], const uint8_t nonce[secure::kNonceLen], const uint8_t* aad,
            size_t aad_len, const uint8_t* in, size_t n, uint8_t* out, uint8_t tag[secure::kTagLen]) override {
    mbedtls_gcm_context g;
    mbedtls_gcm_init(&g);
    const bool ok = mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, 256) == 0 &&
                    mbedtls_gcm_crypt_and_tag(&g, MBEDTLS_GCM_ENCRYPT, n, nonce, secure::kNonceLen, aad, aad_len,
                                              in, out, secure::kTagLen, tag) == 0;
    mbedtls_gcm_free(&g);
    return ok;
  }
  bool open(const uint8_t key[secure::kKeyLen], const uint8_t nonce[secure::kNonceLen], const uint8_t* aad,
            size_t aad_len, const uint8_t* in, size_t n, const uint8_t tag[secure::kTagLen], uint8_t* out) override {
    mbedtls_gcm_context g;
    mbedtls_gcm_init(&g);
    const bool ok = mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, 256) == 0 &&
                    mbedtls_gcm_auth_decrypt(&g, n, nonce, secure::kNonceLen, aad, aad_len, tag, secure::kTagLen,
                                             in, out) == 0;
    mbedtls_gcm_free(&g);
    return ok;
  }
};

// 지금 키: SHA-256("aqmon-nvs-key-v1" || 공장 MAC). 플래시 덤프에 글자가 그대로 보이는 것만 막는 가림 수준
class FactoryMacKey : public secure::KeySource {
 public:
  bool key(uint8_t out[secure::kKeyLen]) override {
    uint8_t mac[6];
    if (esp_efuse_mac_get_default(mac) != ESP_OK) return false;
    static const char kLabel[] = "aqmon-nvs-key-v1";
    mbedtls_sha256_context h;
    mbedtls_sha256_init(&h);
    mbedtls_sha256_starts_ret(&h, 0);
    mbedtls_sha256_update_ret(&h, reinterpret_cast<const uint8_t*>(kLabel), sizeof kLabel - 1);
    mbedtls_sha256_update_ret(&h, mac, sizeof mac);
    mbedtls_sha256_finish_ret(&h, out);
    mbedtls_sha256_free(&h);
    return true;
  }
};

void hwRandom(uint8_t* out, size_t n) { esp_fill_random(out, n); }

GcmAead g_aead;
FactoryMacKey g_key;

size_t sealBlob(const uint8_t* in, size_t n, uint8_t* out, size_t cap) {
  return secure::seal(g_aead, g_key, hwRandom, kAad, sizeof kAad, in, n, out, cap);
}
size_t openBlob(const uint8_t* in, size_t n, uint8_t* out, size_t cap) {
  return secure::open(g_aead, g_key, kAad, sizeof kAad, in, n, out, cap);
}
constexpr size_t kHead = secure::kHeadLen;

}  // namespace

bool loadConfig(cfg::Config* c) {
  *c = cfg::Config();
  Preferences p;
  if (!p.begin("aqcfg", false)) return false;
  uint8_t enc[cfg::kMaxBlob + kHead];
  uint8_t buf[cfg::kMaxBlob];
  bool ok = false;
  const size_t ne = p.getBytesLength("blob_e");
  if (ne > 0) {
    size_t m = 0;
    ok = ne <= sizeof enc && p.getBytes("blob_e", enc, ne) == ne && (m = openBlob(enc, ne, buf, sizeof buf)) > 0 &&
         cfg::deserialize(buf, m, c);
    if (!ok) Serial.println("[cfg] 설정 복호화 실패 (변조 또는 다른 칩) → 설정 없음으로");
  } else {
    // 예전(평문) 형식이면 읽고 암호화해 다시 쓴 뒤 평문을 지운다
    const size_t n = p.getBytesLength("blob");
    ok = n > 0 && n <= sizeof buf && p.getBytes("blob", buf, n) == n && cfg::deserialize(buf, n, c);
    if (ok) {
      const size_t m = cfg::serialize(*c, buf, sizeof buf);
      const size_t e = m > 0 ? sealBlob(buf, m, enc, sizeof enc) : 0;
      if (e > 0 && p.putBytes("blob_e", enc, e) == e) {
        p.remove("blob");
        Serial.println("[cfg] 평문 설정을 암호화 형식으로 옮김");
      }
    }
  }
  memset(buf, 0, sizeof buf);
  p.end();
  if (!ok) *c = cfg::Config();
  return ok;
}

bool saveConfig(const cfg::Config& c) {
  uint8_t buf[cfg::kMaxBlob];
  uint8_t enc[cfg::kMaxBlob + kHead];
  const size_t n = cfg::serialize(c, buf, sizeof buf);
  const size_t e = n > 0 ? sealBlob(buf, n, enc, sizeof enc) : 0;
  memset(buf, 0, sizeof buf);
  if (e == 0) return false;
  Preferences p;
  if (!p.begin("aqcfg", false)) return false;
  const bool ok = p.putBytes("blob_e", enc, e) == e;
  if (ok && p.isKey("blob")) p.remove("blob");
  p.end();
  return ok;
}

BootInfo recordBoot(int reason) {
  BootInfo b;
  b.reason = reason;
  Preferences p;
  if (!p.begin("aqboot", false)) return b;
  b.boot_count = p.getUInt("boots", 0) + 1;
  b.brownout_count = p.getUInt("brown", 0) + (reason == 9 ? 1 : 0);  // ESP_RST_BROWNOUT
  b.watchdog_count = p.getUInt("wdt", 0) + ((reason >= 5 && reason <= 7) ? 1 : 0);
  p.putUInt("boots", b.boot_count);
  p.putUInt("brown", b.brownout_count);
  p.putUInt("wdt", b.watchdog_count);
  p.putInt("last", reason);
  p.end();
  return b;
}

bool loadTouchCal(uint16_t cal[8]) {
  Preferences p;
  if (!p.begin("aqtouch", true)) return false;
  const bool ok = p.getBytes("cal", cal, 16) == 16;
  p.end();
  return ok;
}

bool saveTouchCal(const uint16_t cal[8]) {
  Preferences p;
  if (!p.begin("aqtouch", false)) return false;
  const bool ok = p.putBytes("cal", cal, 16) == 16;
  p.end();
  return ok;
}

bool historyBegin() {
  // 파티션 표의 "spiffs" 칸: 본 보드 partitions_aq_4mb.csv 384KB (옛 S3 default_8MB.csv 약 1.5MB).
  // 마운트 실패(처음, 또는 huge_app에서 파티션을 바꿔 위치가 달라진 첫 부팅)면 포맷 → 기록은 지워지고 NVS 설정은 남음.
  // 기록 파일 최대 (B8 0.3.1, 30일 없앤 0.3.2, 24시간 보관 0.3.3): /h1.bin 2×360×132 = 95,040 B, /h24.bin 2×144×132 = 38,016 B,
  // 정리 중 임시 파일 최대 360×132 = 47,520 B → 180,576 B 약 176KB (+ 파일마다 4KB 블록 올림·메타 몇 블록, 384KB 안, DEC-UI-40·DEC-DATA-02).
  // 0.3.2 이하 /h24.bin (최대 2×432줄)은 부팅 때 compactIfNeeded가 144줄로 줄임 (형식 같음)
  g_fs_ok = LittleFS.begin(true, "/littlefs", 4, "spiffs");
  Serial.printf("[hist] LittleFS %s (%u / %u bytes)\n", g_fs_ok ? "OK" : "실패",
                g_fs_ok ? static_cast<unsigned>(LittleFS.usedBytes()) : 0u,
                g_fs_ok ? static_cast<unsigned>(LittleFS.totalBytes()) : 0u);
  if (g_fs_ok) {
    for (const char* old : kOldFiles) {
      if (!fsExists(old)) continue;  // 없으면 조용히
      const bool ok = LittleFS.remove(old);
      Serial.printf("[hist] 30일 기록 %s 지움 %s\n", old, ok ? "OK" : "실패");
    }
  }
  return g_fs_ok;
}

int historyRestore(hist::Recorder& r) {
  if (!g_fs_ok) return 0;
  int total = 0;
  const int periods[kFileCount] = {hist::k24h, hist::k1h};
  for (int k = 0; k < kFileCount; ++k) {
    compactIfNeeded(periods[k]);
    const char* path = kFile[fileIndex(periods[k])];
    if (!fsExists(path)) continue;  // 첫 부팅·초기화 뒤: 오류 로그 없이 건너뜀
    File f = LittleFS.open(path, "r");
    if (!f) continue;
    uint8_t buf[hist::kRecordSize];
    int good = 0, bad = 0;
    while (f.read(buf, sizeof buf) == sizeof buf) {
      hist::Record rec;
      if (hist::decodeRecord(buf, &rec)) {
        r.restore(periods[k], rec);
        ++good;
      } else {
        ++bad;
      }
    }
    f.close();
    Serial.printf("[hist] %s: %d개 읽음, 깨진 것 %d\n", path, good, bad);
    total += good;
  }
  r.finishRestore();
  return total;
}

bool historyAppend(int period, const hist::Record& rec) { return historyAppendMany(period, &rec, 1); }

bool historyAppendMany(int period, const hist::Record* recs, int n) {
  if (!g_fs_ok || n <= 0) return false;
  File f = LittleFS.open(kFile[fileIndex(period)], "a");
  if (!f) return false;
  bool ok = true;
  uint8_t buf[hist::kRecordSize];
  for (int i = 0; i < n && ok; ++i) {
    hist::encodeRecord(recs[i], buf);
    ok = f.write(buf, sizeof buf) == sizeof buf;
  }
  f.close();
  compactIfNeeded(period);
  return ok;
}

void historyErase() {
  if (!g_fs_ok) return;
  for (int k = 0; k < kFileCount; ++k) {
    if (fsExists(kFile[k])) LittleFS.remove(kFile[k]);
    if (fsExists(kTmp[k])) LittleFS.remove(kTmp[k]);
  }
  for (const char* old : kOldFiles)
    if (fsExists(old)) LittleFS.remove(old);
  if (fsExists("/tmp.bin")) LittleFS.remove("/tmp.bin");  // 예전 펌웨어의 임시 파일
}

bool loadFanClean(uint32_t* last_epoch, uint32_t* since_s, bool* ever) {
  *last_epoch = 0;
  *since_s = 0;
  *ever = false;
  Preferences p;
  if (!p.begin("aqfan", true)) return false;
  const bool ok = p.isKey("since");
  if (ok) {
    *last_epoch = p.getUInt("last", 0);
    *since_s = p.getUInt("since", 0);
    *ever = p.getBool("ever", false);
  }
  p.end();
  return ok;
}

bool saveFanClean(uint32_t last_epoch, uint32_t since_s, bool ever) {
  Preferences p;
  if (!p.begin("aqfan", false)) return false;
  const bool ok = p.putUInt("last", last_epoch) == 4 && p.putUInt("since", since_s) == 4 && p.putBool("ever", ever) == 1;
  p.end();
  return ok;
}

uint32_t loadLastEpoch() {
  Preferences p;
  if (!p.begin("aqclock", true)) return 0;  // 한 번도 안 썼으면 이름공간이 없어 실패 → 0
  const uint32_t e = p.getUInt("last", 0);
  p.end();
  return e;
}

bool saveLastEpoch(uint32_t epoch) {
  Preferences p;
  if (!p.begin("aqclock", false)) return false;
  const bool ok = p.putUInt("last", epoch) == 4;
  p.end();
  return ok;
}

#if defined(AQ_ST_PORT) && AQ_ST_PORT
// exp/st24-port: SmartThings SDK 저장 항목 감싸기 (설정과 같은 AES-256-GCM·키, AAD만 "aqst"로 달리 함)
namespace {
const uint8_t kAadSt[] = {'a', 'q', 's', 't'};
}  // namespace
size_t sealSt(const uint8_t* in, size_t n, uint8_t* out, size_t cap) {
  return secure::seal(g_aead, g_key, hwRandom, kAadSt, sizeof kAadSt, in, n, out, cap);
}
size_t openSt(const uint8_t* in, size_t n, uint8_t* out, size_t cap) {
  return secure::open(g_aead, g_key, kAadSt, sizeof kAadSt, in, n, out, cap);
}
#endif

#if defined(AQ_ST_SDK) && AQ_ST_SDK
// --- exp/st-sdk24: SmartThings 등록 값 (NVS "aqst"/"cred_e", AES-256-GCM, 설정과 다른 AAD) ---
namespace {
const uint8_t kStAad[] = {'a', 'q', 's', 't'};
}  // namespace

size_t loadStCred(char* out, size_t cap) {
  Preferences p;
  if (!p.begin("aqst", true)) return 0;  // 한 번도 안 썼으면 이름공간이 없음
  uint8_t enc[kStCredMax + kHead];
  const size_t ne = p.getBytesLength("cred_e");
  size_t m = 0;
  if (ne > 0 && ne <= sizeof enc && p.getBytes("cred_e", enc, ne) == ne)
    m = secure::open(g_aead, g_key, kStAad, sizeof kStAad, enc, ne, reinterpret_cast<uint8_t*>(out), cap);
  p.end();
  memset(enc, 0, sizeof enc);
  return m;
}

bool saveStCred(const char* in, size_t n) {
  uint8_t enc[kStCredMax + kHead];
  if (n == 0 || n > kStCredMax) return false;
  const size_t e = secure::seal(g_aead, g_key, hwRandom, kStAad, sizeof kStAad, reinterpret_cast<const uint8_t*>(in), n,
                                enc, sizeof enc);
  if (e == 0) return false;
  Preferences p;
  if (!p.begin("aqst", false)) return false;
  const bool ok = p.putBytes("cred_e", enc, e) == e;
  p.end();
  return ok;
}

bool eraseStCred() {
  bool ok = true;
  Preferences p;
  if (p.begin("aqst", false)) {
    ok = p.clear() && ok;
    p.end();
  }
  if (p.begin("stdk", false)) {  // SDK가 기본 NVS에 쓰는 이름공간 (iot_bsp_fs_esp32.c STDK_NV_DATA_NAMESPACE)
    ok = p.clear() && ok;
    p.end();
  }
  return ok;
}
#endif

bool factoryReset(int v5_offset_mv, int v33_offset_mv) {
  bool ok = true;
  Preferences p;
  if (p.begin("aqcfg", false)) {
    ok = p.clear() && ok;
    p.end();
  }
  if (p.begin("aqclock", false)) {  // 마지막 시각 (추정 시작용)
    ok = p.clear() && ok;
    p.end();
  }
  if (p.begin("aqfan", false)) {
    ok = p.clear() && ok;
    p.end();
  }
#if defined(AQ_ST_SDK) && AQ_ST_SDK
  ok = eraseStCred() && ok;  // exp/st-sdk24: SmartThings 등록 값
#endif
  // OTA 버전 기록(NVS "aqota")은 지우지 않음: 펌웨어 칸 상태와 짝이라 지우면 되돌림을 못 알아봄 (사용자 2026-12-28)
  // 시계 밀림 학습 값(NVS "aqdrift")은 보드 고유 값이라 남김 (전압 보정처럼, 사용자 2026-12-28)
  historyErase();
  evlog::Logger::wipe(evlogIo(), evlogStore());  // 점검 기록 파일·켬 상태 (NVS "aqevlog")
  // 전압 보정만 남긴 새 설정 (Wi-Fi·토큰 없음 → 다음 부팅은 설정 모드)
  cfg::Config c;
  c.v5_offset_mv = v5_offset_mv;  // 0.4.2: 옛 배율 대신 오프셋 (배율은 부팅 때 이미 옮김 → 1)
  c.v33_offset_mv = v33_offset_mv;
  ok = saveConfig(c) && ok;
  Serial.printf("[reset] 공장 초기화 %s (터치·전압 보정은 유지)\n", ok ? "OK" : "일부 실패");
  return ok;
}

}  // namespace storage
