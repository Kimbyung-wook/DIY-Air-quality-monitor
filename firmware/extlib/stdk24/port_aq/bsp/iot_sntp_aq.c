/* 우리 port 층 (AQ_ST_DIRECT, DEC-NET-15): SDK src/iot_sntp.c 대신 (그 파일은 빌드에서 뺌, port_aq/select_port.py).
 * 원본은 pool.ntp.org·time.google.com에 UDP 123으로 묻고 iot_bsp_system_set_time_in_sec로 시계를 맞춤.
 * 우리는 인터넷 NTP를 쓰지 않음 (REQ-SYS-04·DEC-NET-02): 망에 아무것도 보내지 않고, 우리 시계가 확정이면 성공.
 * 실제로는 aq_st_judge가 시각이 확정이 아니면 SDK에 "IP 아직"을 주므로 SDK가 여기까지 오지 않음
 * (부르는 곳: iot_main.c _check_network_status, 시계가 FIRMWARE_BUILD_EPOCH보다 앞일 때만) */
#include "iot_sntp.h"

#include "iot_debug.h"
#include "st_port.h"

iot_error_t iot_sntp_sync(void)
{
    aq_st_snapshot s;

    aq_st_port_get(&s);
    if (s.valid && aq_st_judge_time(s.clock_src, s.epoch, s.build_epoch) == AQ_ST_TIME_OK) {
        return IOT_ERROR_NONE;
    }
    IOT_WARN("[aq] SNTP disabled (DEC-NET-02): waiting for hub time");
    return IOT_ERROR_NET_SNTP;
}
