/* exp/st-sdk24: SDK의 include/bsp/esp32/iot_bsp_custom.h를 대신함 (-Iport_aq가 앞).
 * IDF 프로젝트에선 sdkconfig.h에 CONFIG_STDK_*가 들어 있지만, Arduino의 미리 빌드된 sdkconfig.h엔 없으므로
 * 예제 sdkconfig.esp32의 CONFIG_STDK_* 값을 stdk_aq_config.h에서 정의 */
#ifndef _IOT_BSP_CUSTOM_H_
#define _IOT_BSP_CUSTOM_H_
#include "sdkconfig.h"
#include "stdk_aq_config.h"
#endif
