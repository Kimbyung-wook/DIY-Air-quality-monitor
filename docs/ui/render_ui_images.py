"""simulator.html의 ?shot= 화면을 PNG로 저장 (UI_DESIGN.md 그림용).

실행: python docs/ui/render_ui_images.py
- Edge(또는 Chrome) headless로 480×640 (화면 240×320을 2배) 스크린샷
- 결과: docs/ui/<이름>.png
- --mode=pc : 바꾸기 전 방식(PC 글꼴, 흐림) 비교 샘플 → docs/ui/before_pc/<이름>.png
"""
import pathlib
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
SHOTS = ["main", "main_alert", "main_offline", "status_off", "status_down", "status_hub_down", "wifi_off", "token_hub_off", "wifi_down", "main_fallback", "graph", "graph_10m", "graph_24h", "graph_past", "graph_past_hours", "graph_drag", "graph_oldest", "graph_short", "main_warmup", "sensors_warmup", "menu", "menu_dev", "menu_dev_title_pressed", "menu_links", "menu_links_red", "thresholds", "threshold_edit",
         "sensors", "i2c", "wifi", "wifi_ap", "co2_confirm", "info", "display",
         "main_select", "main_select_page2", "main_index", "main_select_index", "graph_voc", "ota_box", "ota_box_fail", "main_select_alert", "main_layout", "main_layout_all",
         "token", "token_pairing", "token_paired", "menu_scrolled", "temp_source", "sensors_scrolled", "font_sizes", "reboot", 
         "clock", "clock_unknown", "log_off", "log_running", "log_paused", "log_running_time_unknown", "menu_end_time_unknown", "logview_all_newest", "logview_all_oldest", "logview_i2c_only", "logview_none", "logview_time_unknown",
         "main_beat", "main_select_beat", "sensors_beat", "i2c_bad", "main_scd41_missing", "i2c_scd41_missing", "main_fault", "sensors_fault", "sensors_fault2", "i2c_fault", "i2c_warmup", "i2c_speed_25", "i2c_speed_100", "i2c_speed_fault", "i2c_variant", "time_est_main", "time_est_menu", "time_est_clock", "time_est_info",
         "fn_list", "fn_fan", "fn_reset", "fn_heat", "fn_test", "fn_interval", "fn_asc", "fn_factory",
         "tuning", "tuning_end", "panel_chip", "panel_confirm",
         "menu_remote_deny", "menu_remote_allow", "menu_remote_active", "remote_deny", "remote_allow", "remote_active",
         "st_dev", "st_mode", "st_menu_auto", "st_menu_auto_direct", "st_menu_direct", "st_auto", "st_direct", "st_direct_enroll", "st_direct_time", "st_direct_off", "st_main_direct_off", "st_token", "st_main_direct",
         "menu_offsets", "offsets", "offset_edit_volt", "offset_edit_temp", "offset_edit_co2", "offset_edit_co",
         "ignore", "main_ignore", "sensors_ignore", "info_voltage",
         "volt", "volt_10m", "volt_33",
         "fn_list_missing", "fn_fan_running", "fn_heat_hold", "fn_heat_none", "fn_test_bad"]
CANDIDATES = [
    r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
    r"C:\Program Files\Google\Chrome\Application\chrome.exe",
    "msedge", "google-chrome", "chromium",
]


def find_browser():
    for c in CANDIDATES:
        if pathlib.Path(c).exists() or shutil.which(c):
            return c
    sys.exit("Edge/Chrome를 찾지 못함")


def main():
    browser = find_browser()
    page = (HERE / "simulator.html").as_uri()
    args = sys.argv[1:]
    mode = None
    if args and args[0].startswith("--mode="):
        mode = args.pop(0).split("=", 1)[1]
    outdir = HERE / f"before_{mode}" if mode else HERE
    outdir.mkdir(exist_ok=True)
    for name in args or SHOTS:
        out = outdir / f"{name}.png"
        subprocess.run([browser, "--headless=new", "--disable-gpu", "--hide-scrollbars",
                        "--force-device-scale-factor=1", "--window-size=480,640",
                        "--virtual-time-budget=2000", f"--screenshot={out}",
                        f"{page}?shot={name}" + (f"&mode={mode}" if mode else "")], check=True, capture_output=True)
        print("saved", out.name)


if __name__ == "__main__":
    main()
