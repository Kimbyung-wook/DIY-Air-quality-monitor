#include "secure_store.h"

#include <string.h>

namespace secure {

namespace {
const uint8_t kMagic[4] = {'A', 'Q', 'E', '1'};

void wipe(uint8_t* p, size_t n) {
  volatile uint8_t* v = p;
  while (n--) *v++ = 0;
}
}  // namespace

bool isSealed(const uint8_t* in, size_t n) { return n > kHeadLen && memcmp(in, kMagic, 4) == 0; }

size_t seal(Aead& aead, KeySource& keys, FillRandom rnd, const uint8_t* aad, size_t aad_len, const uint8_t* in,
            size_t n, uint8_t* out, size_t cap) {
  if (n == 0 || cap < kHeadLen + n) return 0;
  uint8_t key[kKeyLen];
  if (!keys.key(key)) return 0;
  memcpy(out, kMagic, 4);
  uint8_t* nonce = out + 4;
  uint8_t* tag = nonce + kNonceLen;
  rnd(nonce, kNonceLen);  // 저장할 때마다 새 nonce
  const bool ok = aead.seal(key, nonce, aad, aad_len, in, n, out + kHeadLen, tag);
  wipe(key, sizeof key);
  if (!ok) {
    wipe(out, kHeadLen + n);
    return 0;
  }
  return kHeadLen + n;
}

size_t open(Aead& aead, KeySource& keys, const uint8_t* aad, size_t aad_len, const uint8_t* in, size_t n,
            uint8_t* out, size_t cap) {
  if (!isSealed(in, n) || cap < n - kHeadLen) return 0;
  uint8_t key[kKeyLen];
  if (!keys.key(key)) return 0;
  const uint8_t* nonce = in + 4;
  const uint8_t* tag = nonce + kNonceLen;
  const size_t m = n - kHeadLen;
  const bool ok = aead.open(key, nonce, aad, aad_len, in + kHeadLen, m, tag, out);
  wipe(key, sizeof key);
  if (!ok) {
    wipe(out, m);
    return 0;
  }
  return m;
}

}  // namespace secure
