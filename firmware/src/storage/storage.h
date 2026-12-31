// NVS(Preferences)·LittleFS 어댑터. 형식·검사는 lib/settings, lib/history (native 테스트)
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "graph_history.h"

namespace storage {

// --- 설정 (NVS "aqcfg"/"blob_e", AES-256-GCM, DEC-SEC-02) ---
// 없거나 깨졌거나 복호화 실패면 false (*c는 기본값 → Wi-Fi 없음 → 설정 모드). 예전 평문 "blob"은 읽고 암호화로 옮김
bool loadConfig(cfg::Config* c);
bool saveConfig(const cfg::Config& c);

// --- 부팅 기록 (NVS "aqboot") ---
struct BootInfo {
  int reason = 0;               // esp_reset_reason()
  uint32_t boot_count = 0;
  uint32_t brownout_count = 0;
  uint32_t watchdog_count = 0;
};
BootInfo recordBoot(int reason);

// --- 터치 보정 (NVS "aqtouch"/"cal", env:esp32_tfttest와 같은 형식) ---
bool loadTouchCal(uint16_t cal[8]);
bool saveTouchCal(const uint16_t cal[8]);

// --- 그래프 기록 (LittleFS /h1.bin, /h24.bin, REQ-DATA-03. 옛 /h30.bin은 부팅 때 지움 (0.3.2), DEC-DATA-02) ---
bool historyBegin();                      // 마운트 (처음이면 포맷)
int historyRestore(hist::Recorder& r);    // 읽은 기록 수
bool historyAppend(int period, const hist::Record& rec);
bool historyAppendMany(int period, const hist::Record* recs, int n);  // 한 번 열어 n개 (1분 점 10개 묶음)
void historyErase();                      // 기록 지우기 (공장 초기화, 시리얼 명령 hist-erase)

// --- SEN68 팬 세정 기록 (NVS "aqfan", REQ-SEN-15, DES-SEN-05) ---
// 값은 last_epoch·since_s·ever. 없으면 false (*r는 기본값 = 기록 없음)
bool loadFanClean(uint32_t* last_epoch, uint32_t* since_s, bool* ever);
bool saveFanClean(uint32_t last_epoch, uint32_t since_s, bool ever);
// 마지막 시각 (NVS "aqclock"/"last", UTC epoch, 없으면 0). 전원 켤 때 추정 시각 (사용자 2026-12-26). 공장 초기화 때 지움
uint32_t loadLastEpoch();
bool saveLastEpoch(uint32_t epoch);

#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
// --- SmartThings 직결 등록 값 (DEC-NET-15) (NVS "aqst", AES-256-GCM. 형식은 lib/st_cloud serialize). 공장 초기화 때 지움 ---
constexpr size_t kStCredMax = 512;
size_t loadStCred(char* out, size_t cap);  // 평문 길이, 없거나 복호화 실패면 0
bool saveStCred(const char* in, size_t n);
bool eraseStCred();                        // "aqst"와 SDK의 "stdk" 이름공간을 지움
#endif

// --- 공장 초기화 (REQ-UI-37, DEC-UI-24) ---
// 지움: 설정·경고 기준·토큰·Wi-Fi·허브 구독(aqcfg), 그래프 기록(LittleFS), 팬 세정 기록(aqfan), 점검 기록(/ev0·/ev1.bin, aqevlog)
// 남김: 터치 보정(aqtouch), 전압 보정 오프셋(v5_offset_mv·v33_offset_mv, 0.4.1까지는 배율), 부팅 횟수(aqboot)
// 끝나면 호출한 쪽이 재부팅 → Wi-Fi 없음 → 설정 모드, 토큰은 설정 저장 때 새로 생성
bool factoryReset(int v5_offset_mv, int v33_offset_mv);

#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
// SmartThings SDK port 층 저장의 비밀 항목 감싸기·풀기 (lib/st_port aq_st_crypt_fn 모양, 실패면 0).
// 공장 초기화는 NVS "aqst"도 지움
size_t sealSt(const uint8_t* in, size_t n, uint8_t* out, size_t cap);
size_t openSt(const uint8_t* in, size_t n, uint8_t* out, size_t cap);
#endif

}  // namespace storage
