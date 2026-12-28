// OTA 자동 복구의 판단·기록 (하드웨어 무관, 사용자 2026-12-28 "자동 복구 평소 펌웨어에도 넣어줘").
// 앱 칸은 둘(app0·app1)이고 칸마다 펌웨어 하나씩. OTA는 안 쓰는 칸에 새 것을 쓰므로 이전 펌웨어가 다른 칸에 남음.
// 새 펌웨어는 '확인 전'(부트로더 PENDING_VERIFY)으로 켜지고, ready()면 확정. 확정 전에 다시 켜지면 부트로더가 이전 칸으로.
// 기기 쪽(esp_ota·NVS)은 src/app/ota_guard_ctl.
#pragma once
#include <stdint.h>

namespace otag {

constexpr int kVerLen = 24;
constexpr uint32_t kMinUpMs = 90000;     // 켠 지 이만큼 지나고
constexpr uint32_t kWifiHoldMs = 60000;  // Wi-Fi가 이만큼 이어지면 확정
constexpr uint32_t kGiveUpMs = 300000;   // 확정 못 하면 재시작 → 이전 펌웨어

// NVS에 남기는 버전 이름. 비면 모름
struct Record {
  char current[kVerLen] = "";   // 마지막으로 확정된 펌웨어
  char previous[kVerLen] = "";  // 그 앞에 확정됐던 펌웨어
  char trial[kVerLen] = "";     // 확인 전으로 켜진 새 펌웨어 (확정되면 비움)
  char reverted[kVerLen] = "";  // 확정 못 하고 되돌아온 펌웨어 (다음 확정 때 비움)
};

// 부팅 때. pending = 이 펌웨어가 확인 전. 바뀌었으면 true (저장할 것)
bool onBoot(Record* r, const char* version, bool pending);
// 확정했을 때
void onConfirm(Record* r, const char* version);

class Gate {
 public:
  // wifi_wanted false = 사용자가 Wi-Fi를 끔 → 켠 시간만 봄
  bool ready(uint32_t now_ms, bool wifi_wanted, bool wifi_connected);

 private:
  bool up_ = false;
  uint32_t since_ = 0;
};

}  // namespace otag
