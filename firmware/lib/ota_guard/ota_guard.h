// OTA 자동 복구의 판단·기록 (하드웨어 무관, 사용자 2026-12-28 "자동 복구 평소 펌웨어에도 넣어줘").
// 앱 칸은 둘(app0·app1)이고 칸마다 펌웨어 하나씩. OTA는 안 쓰는 칸에 새 것을 쓰므로 이전 펌웨어가 다른 칸에 남음.
// 새 펌웨어는 '확인 전'(부트로더 PENDING_VERIFY)으로 켜지고, Gate::ready()면 확정. 확정 전에 다시 켜지면 부트로더가 이전 칸으로.
// 기기 쪽(esp_ota·NVS·Wi-Fi 이벤트·타이머)은 src/app/ota_guard_ctl.
//
// 확정 기준 (사용자 2026-12-28 확정 "응 둘 다 그대로 확정하고 진행해줘"):
//   - setup을 마치고 loop가 도는 상태에서 메모리·Wi-Fi 기능이 모두 정상인 채 kHoldMs (60초)
//   - 메모리: 8비트 힙 남음 kMinFreeHeap 이상, 최대 블록 kMinLargestBlock 이상
//   - Wi-Fi 기능 (연결 여부가 아님, 밖에 들고 나가 공유기가 없어도 통과): 연결됨, 검색이 오류 없이 끝남(찾은 AP 0개 포함),
//     접속 시도가 공유기를 못 찾았다·인증 실패로 끝남 = 무선이 실제로 동작함. 한 번 통과하면 유지. 사용자가 Wi-Fi를 껐으면 생략
//   - 센서 상태는 보지 않음
//   - 켠 뒤 kGiveUpMs (3분) 안에 확정 못 하면 재시작 → 이전 펌웨어
#pragma once
#include <stdint.h>

namespace otag {

constexpr int kVerLen = 24;
constexpr uint32_t kHoldMs = 60000;              // 정상인 채 이만큼 이어지면 확정
constexpr uint32_t kGiveUpMs = 180000;           // 켠 뒤 이만큼 안에 확정 못 하면 재시작 → 이전 펌웨어
constexpr uint32_t kMinFreeHeap = 40u * 1024;    // 8비트 힙 남음 (지금 기기 약 70KB, 최저 약 60KB)
constexpr uint32_t kMinLargestBlock = 16u * 1024; // 최대 블록 (TLS 없음, HTTP·OTA 버퍼가 이 안)
// 따로 하는 무선 검색 (증거가 아직 없을 때만): 켠 뒤 kScanAfterMs부터, kScanEveryMs마다 한 번
constexpr uint32_t kScanAfterMs = 20000;
constexpr uint32_t kScanEveryMs = 15000;

inline bool memoryOk(uint32_t free_heap, uint32_t largest_block) {
  return free_heap >= kMinFreeHeap && largest_block >= kMinLargestBlock;
}

// Wi-Fi 드라이버 사건 (Arduino 이벤트를 ctl이 옮김)
enum class WifiEv : uint8_t { Connected, GotIp, ScanDone, Disconnected, Other };
// 무선이 실제로 동작했다는 증거인지. status = 검색 결과 (0 성공), reason = 끊김 이유 (wifi_err_reason_t)
//   끊김 이유 중 증거: 201 NO_AP_FOUND (검색이 돌았는데 공유기 없음 = 밖), 202 AUTH_FAIL, 203 ASSOC_FAIL,
//   204 HANDSHAKE_TIMEOUT, 15 4WAY_HANDSHAKE_TIMEOUT (공유기와 주고받음). 그 밖 이유(8 ASSOC_LEAVE 등)는 증거 아님
bool wifiEvidence(WifiEv ev, uint32_t status_or_reason);

// NVS에 남기는 버전 이름. 비면 모름
struct Record {
  char current[kVerLen] = "";   // 마지막으로 확정된 펌웨어
  char previous[kVerLen] = "";  // 그 앞에 확정됐던 펌웨어
  char trial[kVerLen] = "";     // 확인 전으로 켜진 새 펌웨어 (확정되면 비움)
  char reverted[kVerLen] = "";  // 확정 못 하고 되돌아온 펌웨어 (다음 확정 때 비움)
  bool notice = false;          // 되돌림 화면 안내를 아직 안 보임 (보이면 false로 저장 → 다시 켜도 안 나옴)
};

// 부팅 때. pending = 이 펌웨어가 확인 전. 바뀌었으면 true (저장할 것). *reverted_now = 이번 부팅이 되돌아온 부팅
bool onBoot(Record* r, const char* version, bool pending, bool* reverted_now = nullptr);
// 확정했을 때
void onConfirm(Record* r, const char* version);

class Gate {
 public:
  void wifiProven() { wifi_ok_ = true; }  // 한 번 통과하면 유지
  bool wifiOk() const { return wifi_ok_; }
  // loop마다. wifi_wanted false = 사용자가 Wi-Fi를 끔 → Wi-Fi 기능은 생략
  bool ready(uint32_t now_ms, bool memory_ok, bool wifi_wanted);
  bool running() const { return run_; }
  uint32_t heldMs(uint32_t now_ms) const { return run_ ? now_ms - since_ : 0; }

 private:
  bool wifi_ok_ = false;
  bool run_ = false;
  uint32_t since_ = 0;
};

}  // namespace otag
