/* 우리 port 층 (AQ_ST_DIRECT, DEC-NET-15): SDK src/port/bsp/esp32/iot_bsp_wifi_esp32.c 대신.
 * Wi-Fi 주인은 우리 Arduino WiFi (src/net). SDK는 초기화·모드 변경·연결·끊기·스캔을 하지 않고
 * loop가 넘긴 상태(aq_st_snapshot)만 읽는다. 접속해도 되는지는 lib/st_port의 aq_st_judge가 정함:
 *   - 공유기 연결 전·무선 끔·wifi_quiet → DISCONNECTED → SDK는 연결 재시도 타이머로 다시 확인
 *   - 공유기엔 붙었지만 설정 모드 AP 중·시각 모름/추정/깨짐 → CONNECTED + IP NOT_ASSIGNED → SDK는 접속 안 하고 다시 확인
 *     (이유는 SDK 오류 코드 대신 aq_st_port_last_reason()으로 우리 쪽에서 봄)
 * esp_wifi_* · esp_netif_* · 이벤트 루프를 부르지 않으므로 설정 모드 AP·HTTP API·OTA·원격 제어 wifi_quiet과 부딪히지 않음 */
#include <string.h>

#include "iot_bsp_wifi.h"
#include "iot_debug.h"
#include "st_port.h"

static iot_bsp_wifi_event_cb_t s_event_cb;  // SoftAP 등록용 콜백 (등록 AP가 없으니 부르지 않음)

iot_error_t iot_bsp_wifi_init()
{
    IOT_INFO("[aq] wifi init: owned by Arduino WiFi, nothing to do");
    return IOT_ERROR_NONE;
}

iot_error_t iot_bsp_wifi_set_mode(iot_wifi_conf *conf)
{
    if (conf == NULL) {
        return IOT_ERROR_INVALID_ARGS;
    }
    switch (conf->mode) {
        case IOT_WIFI_MODE_STATION:
        case IOT_WIFI_MODE_OFF:
        case IOT_WIFI_MODE_SCAN:
            /* 우리 net이 STA를 관리함. SDK가 준 SSID·비밀번호로 다시 붙거나 끄지 않음 (성공으로 답하고 상태로 판단) */
            IOT_INFO("[aq] wifi set_mode %d ignored (Arduino WiFi owns the radio)", conf->mode);
            return IOT_ERROR_NONE;
        default:
            /* SoftAP·P2P(기기 등록용)는 없음: 등록은 PC 도구로 */
            IOT_WARN("[aq] wifi set_mode %d refused (no on-device onboarding)", conf->mode);
            return IOT_ERROR_CONN_OPERATE_FAIL;
    }
}

uint16_t iot_bsp_wifi_get_scan_result(iot_wifi_scan_result_t *scan_result)
{
    (void)scan_result;
    return 0;  // 스캔하지 않음 (무선을 건드리지 않게)
}

iot_error_t iot_bsp_wifi_get_mac(struct iot_mac *wifi_mac)
{
    aq_st_snapshot s;
    static const uint8_t zero[6] = {0};

    if (wifi_mac == NULL) {
        return IOT_ERROR_INVALID_ARGS;
    }
    aq_st_port_get(&s);
    if (!s.valid || memcmp(s.mac, zero, sizeof zero) == 0) {
        return IOT_ERROR_CONN_OPERATE_FAIL;
    }
    memcpy(wifi_mac->addr, s.mac, IOT_WIFI_MAX_BSSID_LEN);
    return IOT_ERROR_NONE;
}

iot_wifi_freq_t iot_bsp_wifi_get_freq(void)
{
    return IOT_WIFI_FREQ_2_4G_ONLY;
}

iot_error_t iot_bsp_wifi_register_event_cb(iot_bsp_wifi_event_cb_t cb)
{
    if (cb == NULL) {
        return IOT_ERROR_INVALID_ARGS;
    }
    s_event_cb = cb;
    return IOT_ERROR_NONE;
}

void iot_bsp_wifi_clear_event_cb(void)
{
    s_event_cb = NULL;
}

iot_wifi_auth_mode_bits_t iot_bsp_wifi_get_auth_mode(void)
{
    /* 원본과 같음 (기기가 붙을 수 있는 방식 알림용) */
    iot_wifi_auth_mode_bits_t bits = IOT_WIFI_AUTH_MODE_BIT_ALL;
    bits ^= IOT_WIFI_AUTH_MODE_BIT(IOT_WIFI_AUTH_WPA2_ENTERPRISE);
    return bits;
}

void iot_bsp_wifi_get_status(iot_wifi_info *wifi_info)
{
    aq_st_snapshot s;
    aq_st_reason r;

    if (wifi_info == NULL) {
        return;
    }
    memset(wifi_info, 0, sizeof(iot_wifi_info));
    aq_st_port_get(&s);
    r = aq_st_judge(&s);
    aq_st_port_set_last_reason(r);

    switch (aq_st_link_of(&s, r)) {
        case AQ_ST_LINK_READY:
        case AQ_ST_LINK_NO_IP:
            wifi_info->wifi_status = IOT_WIFI_STATUS_CONNECTED;
            memcpy(wifi_info->ap_ssid, s.ssid, IOT_WIFI_MAX_SSID_LEN);
            wifi_info->ap_ssid[IOT_WIFI_MAX_SSID_LEN] = '\0';
            memcpy(wifi_info->bssid.addr, s.bssid, IOT_WIFI_MAX_BSSID_LEN);
            wifi_info->rssi = s.rssi;
            if (r == AQ_ST_READY) {
                wifi_info->ip_status = IOT_IP_STATUS_ASSIGNED;
                wifi_info->ip = s.ip;
            } else {
                wifi_info->ip_status = IOT_IP_STATUS_NOT_ASSIGNED;
                IOT_INFO("[aq] cloud connect held: %s", aq_st_reason_key(r));
            }
            break;
        default:
            wifi_info->wifi_status = IOT_WIFI_STATUS_DISCONNECTED;
            wifi_info->last_disconnected_reason = IOT_WIFI_DISCONNECTED_REASON_UNKNOWN;
            wifi_info->ip_status = IOT_IP_STATUS_NOT_ASSIGNED;
            break;
    }
}
