// NVS 비밀값 암호화 층 (DEC-SEC-02). 하드웨어 무관: 암호 엔진(AEAD)·키 공급원·난수는 주입한다.
//   기기: AES-256-GCM (mbedtls) + 공장 MAC에서 유도한 키 (src/storage/storage.cpp)
//   시험: 가짜 AEAD·고정 키·고정 난수 (test/test_secure_store)
// 형식: "AQE1" + nonce 12 + tag 16 + 암호문. 저장할 때마다 새 nonce.
// 열기 실패(변조·다른 칩·형식 틀림) → false → 호출 쪽은 "설정 없음"으로 처리해 설정 모드로.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace secure {

constexpr size_t kKeyLen = 32;
constexpr size_t kNonceLen = 12;
constexpr size_t kTagLen = 16;
constexpr size_t kHeadLen = 4 + kNonceLen + kTagLen;

// 인증 암호 (AES-GCM 등)
class Aead {
 public:
  virtual ~Aead() {}
  virtual bool seal(const uint8_t key[kKeyLen], const uint8_t nonce[kNonceLen], const uint8_t* aad, size_t aad_len,
                    const uint8_t* in, size_t n, uint8_t* out, uint8_t tag[kTagLen]) = 0;
  // 태그가 안 맞으면 false
  virtual bool open(const uint8_t key[kKeyLen], const uint8_t nonce[kNonceLen], const uint8_t* aad, size_t aad_len,
                    const uint8_t* in, size_t n, const uint8_t tag[kTagLen], uint8_t* out) = 0;
};

// 키 공급원: 지금은 칩 고유값(공장 MAC)에서 유도. 나중에 eFuse HMAC 키로 바꿀 때 이것만 교체
// (eFuse 굽기는 되돌릴 수 없으므로 자동 실행 금지, 사용자 확인 후)
class KeySource {
 public:
  virtual ~KeySource() {}
  virtual bool key(uint8_t out[kKeyLen]) = 0;
};

using FillRandom = void (*)(uint8_t* out, size_t n);

// in[n] → out[kHeadLen + n]. 쓴 길이, 실패면 0
size_t seal(Aead& aead, KeySource& keys, FillRandom rnd, const uint8_t* aad, size_t aad_len, const uint8_t* in,
            size_t n, uint8_t* out, size_t cap);
// in[n] → out[n - kHeadLen]. 평문 길이, 실패면 0 (평문이 0바이트인 경우는 쓰지 않음)
size_t open(Aead& aead, KeySource& keys, const uint8_t* aad, size_t aad_len, const uint8_t* in, size_t n,
            uint8_t* out, size_t cap);
// 암호화 형식 머리("AQE1")인지
bool isSealed(const uint8_t* in, size_t n);

}  // namespace secure
