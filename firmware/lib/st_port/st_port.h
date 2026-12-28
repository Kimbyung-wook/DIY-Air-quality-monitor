// SmartThings SDK 2.4 port 층의 하드웨어 무관 부분 (exp/st24-port, AQ_ST_PORT=1)
// 우리 Arduino 쪽이 주인이고 SDK는 읽기만 한다:
//   - Wi-Fi: 우리 net이 켜고 끄고 잇는다. SDK에는 연결 상태·MAC·RSSI만 (aq_st_snapshot)
//   - 시각: 우리 시계 (허브·화면 [시각 설정], DEC-NET-02). 모르거나 추정이면 SDK가 접속하지 않게 (TLS 인증서·JWT가 시각에 의존)
//   - 저장: SDK 이름공간은 따로, 비밀값은 평문으로 두지 않음 (버리거나 암호화 훅으로)
//   - 재부팅: SDK는 요청만, 실제 재부팅은 loop가 우리 경로(저장 뒤 재시작)로
// 이 파일은 C (extlib/stdk24/port_aq/bsp/*.c)와 C++ (src/app/st_port_glue.cpp, native 시험) 둘 다에서 씀
#ifndef AQ_ST_PORT_H
#define AQ_ST_PORT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// net::ClockSource와 같은 순서 (None, Manual, Hub, Estimated)
typedef enum {
  AQ_ST_CLOCK_NONE = 0,
  AQ_ST_CLOCK_MANUAL = 1,
  AQ_ST_CLOCK_HUB = 2,
  AQ_ST_CLOCK_ESTIMATED = 3,
} aq_st_clock_src;

// loop가 매번 채워 넘기는 우리 쪽 상태 (SDK 태스크가 복사본을 읽음)
typedef struct {
  uint8_t valid;          // 한 번이라도 채웠는지 (0이면 SDK에는 끊김으로)
  uint8_t wifi_enabled;   // 설정 '무선 켬' (B11)
  uint8_t radio_quiet;    // 원격 제어 wifi_quiet 중
  uint8_t setup_ap;       // 설정 모드 AP 중
  uint8_t sta_connected;  // STA 연결 + IP 받음 (WiFi.isConnected)
  int8_t rssi;            // dBm, 연결 중일 때만
  uint8_t mac[6];         // STA MAC
  uint8_t bssid[6];       // 연결한 AP
  char ssid[33];
  uint32_t ip;            // IPv4, 네트워크 바이트 순서
  uint8_t clock_src;      // aq_st_clock_src
  uint32_t epoch;         // 우리 시계 (UTC), 0 = 모름
  uint32_t build_epoch;   // 빌드 날짜 00:00 UTC (이보다 앞이면 깨진 시각)
} aq_st_snapshot;

// SDK가 지금 클라우드에 접속해도 되는지와 안 되는 이유
typedef enum {
  AQ_ST_READY = 0,
  AQ_ST_WAIT_NO_SNAPSHOT,      // loop가 아직 상태를 안 줌
  AQ_ST_WAIT_WIFI_OFF,         // 무선 끔 설정
  AQ_ST_WAIT_RADIO_QUIET,      // 원격 제어 wifi_quiet
  AQ_ST_WAIT_SETUP_AP,         // 설정 모드 AP 중 (Wi-Fi 설정이 바뀔 수 있고 AP가 힙을 씀)
  AQ_ST_WAIT_STA,              // 공유기에 아직 안 붙음
  AQ_ST_WAIT_TIME_UNKNOWN,     // 시각 모름
  AQ_ST_WAIT_TIME_ESTIMATED,   // 저장해 둔 마지막 시각으로 추정 중 (꺼져 있던 만큼 늦음)
  AQ_ST_WAIT_TIME_BAD,         // 빌드 날짜보다 앞 (깨진 시각)
} aq_st_reason;

// SDK에 보여 줄 연결 모양
typedef enum {
  AQ_ST_LINK_DOWN = 0,   // wifi_status = DISCONNECTED → SDK는 나중에 다시 시도
  AQ_ST_LINK_NO_IP,      // wifi_status = CONNECTED, ip = NOT_ASSIGNED → SDK는 DHCP 실패로 보고 다시 시도
  AQ_ST_LINK_READY,      // CONNECTED + ASSIGNED → SDK가 TLS·MQTT 접속
} aq_st_link;

typedef enum {
  AQ_ST_TIME_OK = 0,
  AQ_ST_TIME_UNKNOWN,
  AQ_ST_TIME_ESTIMATED,
  AQ_ST_TIME_BAD,
} aq_st_time;

aq_st_time aq_st_judge_time(uint8_t clock_src, uint32_t epoch, uint32_t build_epoch);
aq_st_reason aq_st_judge(const aq_st_snapshot* s);
aq_st_link aq_st_link_of(const aq_st_snapshot* s, aq_st_reason r);
const char* aq_st_reason_key(aq_st_reason r);  // "ready"·"wifi_off"·"time_estimated" …

// SDK 저장 항목(파일 이름 = NVS 키)별 처리
typedef enum {
  AQ_ST_FS_PLAIN = 0,  // 그대로 (비밀 아님: 연결 상태·서버 주소·포트·이름표·SSID 등)
  AQ_ST_FS_SEALED,     // AES-GCM으로 감싸 저장 (훅이 없으면 쓰기 거부)
  AQ_ST_FS_DROP,       // 저장 안 함: 쓰기는 성공으로 답하고 버림, 읽기는 없음 (Wi-Fi 비밀번호 = 우리 설정이 주인)
  AQ_ST_FS_DENY,       // 저장 금지: 쓰기 실패, 읽기 없음 (개인키·인증서 = 매번 st_conn_init으로 넘김)
} aq_st_fs_policy;
aq_st_fs_policy aq_st_fs_policy_of(const char* name);
// NVS 키로 쓸 수 있는 이름인지 (1~15자)
int aq_st_fs_name_ok(const char* name);
#define AQ_ST_NVS_NAMESPACE "aqst"

// ---- 공유 상태 (loop ↔ SDK 태스크). 기기에서는 임계 구역으로 보호 ----
void aq_st_port_publish(const aq_st_snapshot* s);
void aq_st_port_get(aq_st_snapshot* out);  // 없으면 valid = 0
// 마지막 판정 이유 (bsp가 SDK에 상태를 줄 때마다 갱신). 화면·로그용
aq_st_reason aq_st_port_last_reason(void);
void aq_st_port_set_last_reason(aq_st_reason r);

// SDK가 서버 시각으로 시계를 맞추려 할 때: 맞추지 않고 차이만 기록 (우리 시계 − 서버 시각, 초)
void aq_st_port_note_server_time(int64_t server_epoch, uint32_t our_epoch);
int32_t aq_st_port_server_skew_s(void);  // 기록 없으면 0
uint32_t aq_st_port_server_time_count(void);

// 재부팅 요청: SDK는 요청만 (kind 1 = reboot, 2 = poweroff). loop가 꺼내 우리 reboot() 경로로
void aq_st_port_request_reboot(int kind);
int aq_st_port_take_reboot(void);  // 0 = 없음. 꺼내면 지움

// 비밀값 감싸기 훅 (기기: src/storage의 AES-GCM). 없으면 SEALED 항목은 저장 거부
typedef size_t (*aq_st_crypt_fn)(const uint8_t* in, size_t n, uint8_t* out, size_t cap);
void aq_st_port_set_crypto(aq_st_crypt_fn seal, aq_st_crypt_fn open);
aq_st_crypt_fn aq_st_port_seal_fn(void);
aq_st_crypt_fn aq_st_port_open_fn(void);
#define AQ_ST_SEAL_OVERHEAD 32  // secure::kHeadLen ("AQE1" 4 + nonce 12 + tag 16)

// 시험용: 공유 상태 비우기
void aq_st_port_reset(void);

#ifdef __cplusplus
}
#endif

#endif  // AQ_ST_PORT_H
