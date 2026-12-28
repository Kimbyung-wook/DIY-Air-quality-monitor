/* exp/st24-port (AQ_ST_PORT=1): SDK src/port/bsp/esp32/iot_bsp_system_esp32.c 대신.
 *   - 재부팅·끄기: esp_restart를 부르지 않고 요청만 (aq_st_port_request_reboot). loop가 꺼내 우리 reboot()
 *     (설정·점검 기록·시각 저장 뒤 재시작)로. SDK 태스크에서 불렸으면 그 태스크는 재부팅까지 멈춰 기다림
 *     (원본처럼 돌아오지 않는 함수로). loop에서 불렸으면 바로 돌아옴 (loop가 다음 차례에 재부팅)
 *   - 시각 읽기: 우리 시계 (gettimeofday = src/net이 허브·화면 시각으로 맞춘 것, DEC-NET-02)
 *   - 시각 쓰기: SDK가 서버 시각으로 맞추려 해도 바꾸지 않음. 차이만 기록 (aq_st_port_server_skew_s) */
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "iot_bsp_system.h"
#include "iot_debug.h"
#include "st_port.h"

const char *iot_bsp_get_bsp_name()
{
    return "esp32-aq";
}

const char *iot_bsp_get_bsp_version_string()
{
    return esp_get_idf_version();
}

static void _wait_for_loop_reboot(int kind)
{
    const char *name = pcTaskGetTaskName(NULL);

    aq_st_port_request_reboot(kind);
    IOT_WARN("[aq] SDK asked %s: handed to loop (our reboot path)", kind == 1 ? "reboot" : "poweroff");
    if (name != NULL && strcmp(name, "loopTask") == 0) {
        return;  // loop 자신이 부름 → 막으면 loop WDT. 다음 loop에서 재부팅
    }
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void iot_bsp_system_reboot()
{
    _wait_for_loop_reboot(1);
}

void iot_bsp_system_poweroff()
{
    _wait_for_loop_reboot(2);  // 끄는 기능 없음: 원본도 재시작
}

iot_error_t iot_bsp_system_get_time_in_sec(time_t *time_in_sec)
{
    struct timeval tv = {0};

    if (time_in_sec == NULL) {
        return IOT_ERROR_INVALID_ARGS;
    }
    gettimeofday(&tv, NULL);
    *time_in_sec = tv.tv_sec;
    return IOT_ERROR_NONE;
}

iot_error_t iot_bsp_system_set_time_in_sec(time_t time_in_sec)
{
    struct timeval tv = {0};

    gettimeofday(&tv, NULL);
    aq_st_port_note_server_time((int64_t)time_in_sec, (uint32_t)tv.tv_sec);
    IOT_INFO("[aq] SDK time %lld not applied (our clock %lld)", (long long)time_in_sec, (long long)tv.tv_sec);
    return IOT_ERROR_NONE;  /* 부르는 곳(easysetup·capability)은 결과를 보지 않음 */
}

iot_error_t iot_bsp_system_set_timezone(char *timezoneid)
{
    (void)timezoneid;
    return IOT_ERROR_BAD_REQ;  // 원본과 같음
}
