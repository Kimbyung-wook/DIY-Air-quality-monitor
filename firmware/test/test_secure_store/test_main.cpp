// NVS 비밀값 암호화 층 (DEC-SEC-02, native): pio test -e native -f test_secure_store
// 실제 AES-GCM(mbedtls)은 기기 쪽. 여기서는 가짜 AEAD·고정 키·고정 난수로 형식·nonce·변조 처리를 확인.
#include <unity.h>

#include <cstdio>
#include <cstring>

#include "config.h"
#include "secure_store.h"

using namespace secure;

namespace {

// 가짜 AEAD: 키·nonce로 만든 바이트열 XOR + 키·nonce·AAD·암호문 해시 태그 (암호 강도 없음, 시험 전용)
class FakeAead : public Aead {
 public:
  bool fail_seal = false;
  bool seal(const uint8_t key[kKeyLen], const uint8_t nonce[kNonceLen], const uint8_t* aad, size_t aad_len,
            const uint8_t* in, size_t n, uint8_t* out, uint8_t tag[kTagLen]) override {
    if (fail_seal) return false;
    for (size_t i = 0; i < n; ++i) out[i] = in[i] ^ stream(key, nonce, i);
    mac(key, nonce, aad, aad_len, out, n, tag);
    return true;
  }
  bool open(const uint8_t key[kKeyLen], const uint8_t nonce[kNonceLen], const uint8_t* aad, size_t aad_len,
            const uint8_t* in, size_t n, const uint8_t tag[kTagLen], uint8_t* out) override {
    uint8_t t[kTagLen];
    mac(key, nonce, aad, aad_len, in, n, t);
    if (memcmp(t, tag, kTagLen) != 0) return false;
    for (size_t i = 0; i < n; ++i) out[i] = in[i] ^ stream(key, nonce, i);
    return true;
  }

 private:
  static uint8_t stream(const uint8_t* k, const uint8_t* nn, size_t i) {
    return static_cast<uint8_t>(k[i % kKeyLen] ^ nn[i % kNonceLen] ^ (i * 37 + 11));
  }
  static void mac(const uint8_t* k, const uint8_t* nn, const uint8_t* a, size_t al, const uint8_t* c, size_t cl,
                  uint8_t out[kTagLen]) {
    uint32_t h[4] = {2166136261u, 16777619u, 0x9e3779b9u, 0x85ebca6bu};
    auto feed = [&](const uint8_t* p, size_t n) {
      for (size_t i = 0; i < n; ++i)
        for (int j = 0; j < 4; ++j) h[j] = (h[j] ^ p[i]) * (16777619u + 2u * j);
    };
    feed(k, kKeyLen);
    feed(nn, kNonceLen);
    feed(a, al);
    feed(c, cl);
    memcpy(out, h, kTagLen);
  }
};

class FixedKey : public KeySource {
 public:
  uint8_t fill = 0x42;
  bool ok = true;
  bool key(uint8_t out[kKeyLen]) override {
    memset(out, fill, kKeyLen);
    return ok;
  }
};

uint8_t g_ctr = 0;
void counterRandom(uint8_t* out, size_t n) {
  for (size_t i = 0; i < n; ++i) out[i] = g_ctr++;
}

const uint8_t kAad[] = {'a', 'q', 'c', 'f', 'g'};

}  // namespace

void setUp() { g_ctr = 0; }
void tearDown() {}

void test_round_trip_and_format() {
  FakeAead a;
  FixedKey k;
  const char msg[] = "home-2.4G / secret-pass";
  uint8_t box[128], back[128];
  const size_t n = seal(a, k, counterRandom, kAad, sizeof kAad, reinterpret_cast<const uint8_t*>(msg), sizeof msg,
                        box, sizeof box);
  TEST_ASSERT_EQUAL(kHeadLen + sizeof msg, n);
  TEST_ASSERT_EQUAL_MEMORY("AQE1", box, 4);
  TEST_ASSERT_TRUE(isSealed(box, n));
  TEST_ASSERT_EQUAL(sizeof msg, open(a, k, kAad, sizeof kAad, box, n, back, sizeof back));
  TEST_ASSERT_EQUAL_STRING(msg, reinterpret_cast<const char*>(back));
}

void test_new_nonce_every_seal() {
  FakeAead a;
  FixedKey k;
  const uint8_t msg[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  uint8_t b1[64], b2[64];
  const size_t n1 = seal(a, k, counterRandom, kAad, sizeof kAad, msg, sizeof msg, b1, sizeof b1);
  const size_t n2 = seal(a, k, counterRandom, kAad, sizeof kAad, msg, sizeof msg, b2, sizeof b2);
  TEST_ASSERT_EQUAL(n1, n2);
  TEST_ASSERT_TRUE(memcmp(b1 + 4, b2 + 4, kNonceLen) != 0);              // nonce 다름
  TEST_ASSERT_TRUE(memcmp(b1 + kHeadLen, b2 + kHeadLen, sizeof msg) != 0);  // 같은 평문도 암호문 다름
}

void test_tamper_wrong_key_or_aad_fails() {
  FakeAead a;
  FixedKey k;
  const uint8_t msg[16] = {'t', 'o', 'k', 'e', 'n'};
  uint8_t box[64], back[64];
  const size_t n = seal(a, k, counterRandom, kAad, sizeof kAad, msg, sizeof msg, box, sizeof box);
  const size_t spots[] = {4, 4 + kNonceLen, kHeadLen, n - 1};  // nonce, tag, 암호문 처음·끝
  for (size_t s : spots) {
    box[s] ^= 0x01;
    TEST_ASSERT_EQUAL(0, open(a, k, kAad, sizeof kAad, box, n, back, sizeof back));
    box[s] ^= 0x01;
  }
  box[0] = 'X';  // 머리
  TEST_ASSERT_EQUAL(0, open(a, k, kAad, sizeof kAad, box, n, back, sizeof back));
  box[0] = 'A';
  const uint8_t other[] = {'x'};
  TEST_ASSERT_EQUAL(0, open(a, k, other, sizeof other, box, n, back, sizeof back));
  FixedKey k2;  // 다른 칩 = 다른 키
  k2.fill = 0x43;
  TEST_ASSERT_EQUAL(0, open(a, k2, kAad, sizeof kAad, box, n, back, sizeof back));
  TEST_ASSERT_EQUAL(sizeof msg, open(a, k, kAad, sizeof kAad, box, n, back, sizeof back));
}

void test_rejects_bad_sizes_and_key_failure() {
  FakeAead a;
  FixedKey k;
  const uint8_t msg[10] = {};
  uint8_t box[64], back[64];
  TEST_ASSERT_EQUAL(0, seal(a, k, counterRandom, kAad, sizeof kAad, msg, sizeof msg, box, kHeadLen + 9));
  TEST_ASSERT_EQUAL(0, seal(a, k, counterRandom, kAad, sizeof kAad, msg, 0, box, sizeof box));
  const size_t n = seal(a, k, counterRandom, kAad, sizeof kAad, msg, sizeof msg, box, sizeof box);
  TEST_ASSERT_EQUAL(0, open(a, k, kAad, sizeof kAad, box, kHeadLen, back, sizeof back));  // 짧음
  TEST_ASSERT_EQUAL(0, open(a, k, kAad, sizeof kAad, box, n, back, 9));                 // 출력 모자람
  k.ok = false;
  TEST_ASSERT_EQUAL(0, open(a, k, kAad, sizeof kAad, box, n, back, sizeof back));
  TEST_ASSERT_EQUAL(0, seal(a, k, counterRandom, kAad, sizeof kAad, msg, sizeof msg, box, sizeof box));
  k.ok = true;
  a.fail_seal = true;
  TEST_ASSERT_EQUAL(0, seal(a, k, counterRandom, kAad, sizeof kAad, msg, sizeof msg, box, sizeof box));
}

// 설정 덩어리(Wi-Fi SSID·비밀번호·토큰 포함)를 통째로 감쌌을 때 글자가 그대로 보이지 않고 되돌아옴
void test_config_blob_secrets_not_plain() {
  cfg::Config c;
  snprintf(c.wifi_ssid, sizeof c.wifi_ssid, "%s", "MyHomeWifi");
  snprintf(c.wifi_pass, sizeof c.wifi_pass, "%s", "hunter2hunter2");
  snprintf(c.token, sizeof c.token, "%s", "0123456789abcdef0123456789abcdef");
  uint8_t plain[cfg::kMaxBlob], box[cfg::kMaxBlob + kHeadLen], back[cfg::kMaxBlob];
  const size_t n = cfg::serialize(c, plain, sizeof plain);
  TEST_ASSERT_TRUE(n > 0);
  FakeAead a;
  FixedKey k;
  const size_t m = seal(a, k, counterRandom, kAad, sizeof kAad, plain, n, box, sizeof box);
  TEST_ASSERT_EQUAL(n + kHeadLen, m);
  const char* secrets[] = {"MyHomeWifi", "hunter2hunter2", "0123456789abcdef"};
  for (const char* s : secrets) {
    const size_t sl = strlen(s);
    for (size_t i = 0; i + sl <= m; ++i) TEST_ASSERT_FALSE(memcmp(box + i, s, sl) == 0);
  }
  TEST_ASSERT_EQUAL(n, open(a, k, kAad, sizeof kAad, box, m, back, sizeof back));
  cfg::Config d;
  TEST_ASSERT_TRUE(cfg::deserialize(back, n, &d));
  TEST_ASSERT_EQUAL_STRING("MyHomeWifi", d.wifi_ssid);
  TEST_ASSERT_EQUAL_STRING("hunter2hunter2", d.wifi_pass);
  TEST_ASSERT_EQUAL_STRING(c.token, d.token);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_round_trip_and_format);
  RUN_TEST(test_new_nonce_every_seal);
  RUN_TEST(test_tamper_wrong_key_or_aad_fails);
  RUN_TEST(test_rejects_bad_sizes_and_key_failure);
  RUN_TEST(test_config_blob_secrets_not_plain);
  return UNITY_END();
}
