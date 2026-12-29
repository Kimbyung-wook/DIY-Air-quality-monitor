"""제조사 공식 3D 파일을 vendor/에 받음 (이미 있으면 건너뜀). 확인한 날 2026-12-29."""
import pathlib
import urllib.request

HERE = pathlib.Path(__file__).parent
S = "https://sensirion.com/media/documents"
A = "https://raw.githubusercontent.com/adafruit/Adafruit_CAD_Parts/main"
FILES = {
    "SEN6x.step": f"{S}/0005B7E5/68C12844/PS_CD_SEN6x_D1.STEP",
    "SCD4x.step": f"{S}/260AFF2D/616531AE/Sensirion_CO2_Sensors_SCD4x_STEP_file.step",
    "SHT45_5665.step": f"{A}/5665%20SHT45%20Sensor/5665%20SHT45%20Sensor.step",
    "SEN6x_6331.step": f"{A}/6331%20SEN6X%20Breakout/6331%20SEN6X%20Breakout.step",
}

if __name__ == "__main__":
    (HERE / "vendor").mkdir(exist_ok=True)
    for name, url in FILES.items():
        p = HERE / "vendor" / name
        if p.exists():
            print("있음", name)
            continue
        req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
        p.write_bytes(urllib.request.urlopen(req, timeout=90).read())
        print("받음", name, p.stat().st_size)
