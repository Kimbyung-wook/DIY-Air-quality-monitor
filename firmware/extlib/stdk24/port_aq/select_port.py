# stdk24_nobt library.json "extraScript": 직결 빌드(AQ_ST_DIRECT=1)에서 SDK 원본 일부를 빼고 우리 port 층 port_aq/bsp/로 바꿈
# (원본 파일은 그대로 둠, DEC-NET-15). AQ_ST_DIRECT가 없으면 아무것도 안 함
#   뺌: src/port/bsp/esp32/iot_bsp_{wifi,system,fs}_esp32.c, src/iot_sntp.c
#   넣음: port_aq/bsp/*.c (iot_bsp_wifi_aq·iot_bsp_system_aq·iot_bsp_fs_aq·iot_sntp_aq)
#   iot_bsp_nv_data_esp32.c(이름표만, 하드웨어 안 건드림)는 원본 그대로 씀
Import("env", "pio_lib_builder")


def _defined(name):
    for d in env.get("CPPDEFINES", []):
        key, val = (d[0], d[1]) if isinstance(d, (list, tuple)) else (d, None)
        if key == name:
            return val is None or str(val) not in ("0", "")
    return False


if _defined("AQ_ST_DIRECT"):
    build = pio_lib_builder._manifest.setdefault("build", {})
    filt = list(build.get("srcFilter", ["+<*>"]))
    # stdk24_nobt는 srcDir이 extlib/라 경로 앞에 stdk24/가 붙음
    pre = "stdk24/" if any("<stdk24/" in f for f in filt) else ""
    filt += [
        "-<" + pre + "src/port/bsp/esp32/iot_bsp_wifi_esp32.c>",
        "-<" + pre + "src/port/bsp/esp32/iot_bsp_system_esp32.c>",
        "-<" + pre + "src/port/bsp/esp32/iot_bsp_fs_esp32.c>",
        "-<" + pre + "src/iot_sntp.c>",
        "+<" + pre + "port_aq/bsp/*.c>",
    ]
    build["srcFilter"] = filt
    print("stdk24: AQ_ST_DIRECT=1 -> port_aq/bsp (wifi, system, fs, sntp)")
