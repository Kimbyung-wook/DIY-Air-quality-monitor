/* 우리 port 층 (AQ_ST_DIRECT, DEC-NET-15): SDK src/port/bsp/esp32/iot_bsp_fs_esp32.c 대신.
 *   - 이름공간 "aqst" (우리 aqcfg·aqboot·aqclock·aqfan·aqtouch·aqevlog와 따로). 원본은 "stdk"
 *   - nvs_flash_init·nvs_flash_erase를 부르지 않음 (NVS는 Arduino가 부팅 때 이미 엶). 지우기는 키 하나씩만
 *   - 항목별 처리는 lib/st_port aq_st_fs_policy_of:
 *       PLAIN  그대로 문자열 (연결 상태·서버 주소·포트·이름표·SSID 등, 비밀 아님)
 *       SEALED AES-GCM으로 감싸 blob (기기 ID 등). 감싸기 훅(src/storage)이 없으면 쓰기 거부 → 평문으로 떨어지지 않음
 *       DROP   Wi-Fi 비밀번호: 저장 안 함 (우리 설정이 주인, SDK는 Wi-Fi에 붙지 않음). 쓰기는 성공으로 답하고 버림
 *       DENY   개인키·인증서·시리얼: 저장 금지. 매번 st_conn_init의 device_info로 넘김
 *   - 원본처럼 읽기 길이는 끝 NUL을 포함 (nvs_get_str의 required_size와 같은 뜻) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "iot_bsp_fs.h"
#include "iot_debug.h"
#include "nvs.h"
#include "st_port.h"

iot_error_t iot_bsp_fs_init()
{
    nvs_handle_t h;
    /* NVS가 열려 있는지만 확인 (없으면 실패로 답함. 초기화·지우기는 우리 쪽 일) */
    esp_err_t ret = nvs_open(AQ_ST_NVS_NAMESPACE, NVS_READWRITE, &h);
    if (ret != ESP_OK) {
        IOT_ERROR("[aq] nvs open '%s' failed %d", AQ_ST_NVS_NAMESPACE, ret);
        return IOT_ERROR_INIT_FAIL;
    }
    nvs_close(h);
    return IOT_ERROR_NONE;
}

iot_error_t iot_bsp_fs_deinit()
{
    return IOT_ERROR_NONE;
}

iot_error_t iot_bsp_fs_open(const char *filename, iot_bsp_fs_open_mode_t mode, iot_bsp_fs_handle_t *handle)
{
    nvs_handle_t h;

    if (filename == NULL || handle == NULL || !aq_st_fs_name_ok(filename)) {
        return IOT_ERROR_INVALID_ARGS;
    }
    esp_err_t ret = nvs_open(AQ_ST_NVS_NAMESPACE, mode == FS_READONLY ? NVS_READONLY : NVS_READWRITE, &h);
    if (ret != ESP_OK) {
        /* 처음(아직 쓴 적 없음) 읽기 전용으로 열면 NOT_FOUND → 원본과 같게 여는 실패 */
        IOT_DEBUG("[aq] nvs open failed %d", ret);
        return IOT_ERROR_FS_OPEN_FAIL;
    }
    handle->fd = (int)h;
    snprintf(handle->filename, sizeof(handle->filename), "%s", filename);
    return IOT_ERROR_NONE;
}

static iot_error_t _read_plain(nvs_handle_t h, const char *key, char *buffer, size_t *length)
{
    size_t need = 0;
    esp_err_t ret = nvs_get_str(h, key, NULL, &need);
    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        return IOT_ERROR_FS_NO_FILE;
    } else if (ret != ESP_OK) {
        return IOT_ERROR_FS_READ_FAIL;
    }
    if (*length < need) {
        IOT_ERROR("[aq] length is not enough (%u < %u)", (unsigned)*length, (unsigned)need);
        return IOT_ERROR_FS_READ_FAIL;
    }
    ret = nvs_get_str(h, key, buffer, &need);
    if (ret != ESP_OK) {
        return IOT_ERROR_FS_READ_FAIL;
    }
    *length = need;
    return IOT_ERROR_NONE;
}

static iot_error_t _read_sealed(nvs_handle_t h, const char *key, char *buffer, size_t *length)
{
    aq_st_crypt_fn open_fn = aq_st_port_open_fn();
    size_t need = 0;
    iot_error_t err = IOT_ERROR_FS_DECRYPT_FAIL;

    esp_err_t ret = nvs_get_blob(h, key, NULL, &need);
    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        return IOT_ERROR_FS_NO_FILE;
    } else if (ret != ESP_OK || need <= AQ_ST_SEAL_OVERHEAD) {
        return IOT_ERROR_FS_READ_FAIL;
    }
    if (open_fn == NULL) {
        return IOT_ERROR_FS_DECRYPT_FAIL;
    }
    uint8_t *enc = malloc(need);
    uint8_t *plain = malloc(need);
    if (enc == NULL || plain == NULL) {
        free(enc);
        free(plain);
        return IOT_ERROR_MEM_ALLOC;
    }
    if (nvs_get_blob(h, key, enc, &need) == ESP_OK) {
        size_t n = open_fn(enc, need, plain, need);
        if (n > 0 && n + 1 <= *length) {
            memcpy(buffer, plain, n);
            buffer[n] = '\0';
            *length = n + 1;
            err = IOT_ERROR_NONE;
        } else if (n > 0) {
            err = IOT_ERROR_FS_READ_FAIL;  // 버퍼 모자람
        }
    } else {
        err = IOT_ERROR_FS_READ_FAIL;
    }
    memset(plain, 0, need);
    free(plain);
    free(enc);
    return err;
}

iot_error_t iot_bsp_fs_read(iot_bsp_fs_handle_t handle, char *buffer, size_t *length)
{
    if (buffer == NULL || length == NULL) {
        return IOT_ERROR_INVALID_ARGS;
    }
    switch (aq_st_fs_policy_of(handle.filename)) {
        case AQ_ST_FS_PLAIN:
            return _read_plain((nvs_handle_t)handle.fd, handle.filename, buffer, length);
        case AQ_ST_FS_SEALED:
            return _read_sealed((nvs_handle_t)handle.fd, handle.filename, buffer, length);
        default:
            return IOT_ERROR_FS_NO_FILE;  // DROP·DENY: 저장한 적 없음
    }
}

static iot_error_t _write_sealed(nvs_handle_t h, const char *key, const char *data, size_t n)
{
    aq_st_crypt_fn seal_fn = aq_st_port_seal_fn();
    iot_error_t err = IOT_ERROR_FS_ENCRYPT_FAIL;

    if (seal_fn == NULL) {
        IOT_ERROR("[aq] '%s' not stored: no seal hook (never plain)", key);
        return IOT_ERROR_FS_ENCRYPT_FAIL;
    }
    size_t cap = n + AQ_ST_SEAL_OVERHEAD;
    uint8_t *enc = malloc(cap);
    if (enc == NULL) {
        return IOT_ERROR_MEM_ALLOC;
    }
    size_t e = seal_fn((const uint8_t *)data, n, enc, cap);
    if (e > 0 && nvs_set_blob(h, key, enc, e) == ESP_OK && nvs_commit(h) == ESP_OK) {
        err = IOT_ERROR_NONE;
    } else if (e > 0) {
        err = IOT_ERROR_FS_WRITE_FAIL;
    }
    free(enc);
    return err;
}

iot_error_t iot_bsp_fs_write(iot_bsp_fs_handle_t handle, const char *data, size_t length)
{
    nvs_handle_t h = (nvs_handle_t)handle.fd;
    size_t n;

    if (data == NULL) {
        return IOT_ERROR_INVALID_ARGS;
    }
    n = strnlen(data, length);  // 원본도 문자열로 저장 (nvs_set_str)
    switch (aq_st_fs_policy_of(handle.filename)) {
        case AQ_ST_FS_PLAIN: {
            /* data가 NUL로 끝나지 않을 수 있어 복사 */
            char *tmp = malloc(n + 1);
            if (tmp == NULL) {
                return IOT_ERROR_MEM_ALLOC;
            }
            memcpy(tmp, data, n);
            tmp[n] = '\0';
            esp_err_t ret = nvs_set_str(h, handle.filename, tmp);
            free(tmp);
            if (ret != ESP_OK || nvs_commit(h) != ESP_OK) {
                return IOT_ERROR_FS_WRITE_FAIL;
            }
            return IOT_ERROR_NONE;
        }
        case AQ_ST_FS_SEALED:
            return _write_sealed(h, handle.filename, data, n);
        case AQ_ST_FS_DROP:
            IOT_INFO("[aq] '%s' not stored (owned by our settings)", handle.filename);
            return IOT_ERROR_NONE;
        default:
            IOT_ERROR("[aq] '%s' must not be stored", handle.filename);
            return IOT_ERROR_FS_WRITE_FAIL;
    }
}

iot_error_t iot_bsp_fs_close(iot_bsp_fs_handle_t handle)
{
    nvs_close((nvs_handle_t)handle.fd);
    return IOT_ERROR_NONE;
}

iot_error_t iot_bsp_fs_remove(const char *filename)
{
    nvs_handle_t h;

    if (filename == NULL || !aq_st_fs_name_ok(filename)) {
        return IOT_ERROR_INVALID_ARGS;
    }
    if (nvs_open(AQ_ST_NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) {
        return IOT_ERROR_FS_REMOVE_FAIL;
    }
    esp_err_t ret = nvs_erase_key(h, filename);  // 키 하나만 (nvs_flash_erase·nvs_erase_all 안 씀)
    if (ret == ESP_OK) {
        ret = nvs_commit(h);
    }
    nvs_close(h);
    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        return IOT_ERROR_FS_NO_FILE;
    }
    return ret == ESP_OK ? IOT_ERROR_NONE : IOT_ERROR_FS_REMOVE_FAIL;
}
