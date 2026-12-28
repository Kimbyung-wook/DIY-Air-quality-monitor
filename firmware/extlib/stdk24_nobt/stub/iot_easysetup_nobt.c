/* exp/st-sdk24 블루투스 뺀 판 (AQ_ST_NOBT): 기기 안 등록(BLE·SoftAP·HTTP easysetup)은 넣지 않음.
 * 등록은 PC 도구(SDK tools/manual_onboarding)로, 기기는 st_device_init()으로 이미 등록된 값을 받아 접속.
 * SDK 코어(iot_main.c·iot_api.c)가 링크 때 찾는 easysetup 함수 두 개만 여기서 채움:
 *   - iot_easysetup_deinit: 시작한 easysetup이 없으므로 할 일이 없음 (void, 성공·실패를 돌려주지 않는 정리 함수)
 *   - offline_diagnostics_wifi_update_command_handler: BLE 오프라인 진단 전용. 이 판에선 지원 안 함 → 오류 로그만, 아무것도 안 함
 * 등록 정보 없이 st_conn_init()을 부르면 SDK는 IOT_STATE_PROV_ENTER → (BLE·SoftAP가 없어) PROV_SLEEP로 멈춤 = 등록 안 됨 */
#include "iot_debug.h"
#include "iot_easysetup.h"
#include "iot_main.h"

#if !defined(CONFIG_STDK_IOT_CORE_EASYSETUP_BLE) && !defined(CONFIG_STDK_IOT_CORE_EASYSETUP_HTTP)

void iot_easysetup_deinit(struct iot_context *ctx)
{
    (void)ctx;
}

void offline_diagnostics_wifi_update_command_handler(struct iot_context *ctx, device_work_param param)
{
    (void)ctx;
    (void)param;
    IOT_ERROR("offline diagnostics wifi update: not supported (no BLE easysetup in this build)");
}

#endif
