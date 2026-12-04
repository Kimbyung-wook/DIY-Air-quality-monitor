# 펌웨어 올리기 (본 보드 NodeMCU-32S, env:esp32)

2026-12-04 리팩토링 4단계부터 `env:esp32`는 파티션 표 `firmware/partitions_aq_4mb.csv`를 쓰고 OTA가 켜져 있다 (DEC-NET-07, REQ-NET-14·SEC-04).

| 이름 | 종류 | 위치 | 크기 | 비고 |
|---|---|---|---|---|
| nvs | data/nvs | 0x9000 | 0x5000 (20KB) | 설정·토큰·Wi-Fi·터치 보정·부팅 횟수. huge_app.csv와 같은 자리 → **유지** |
| otadata | data/ota | 0xE000 | 0x2000 (8KB) | 어느 앱 칸으로 부팅할지. huge_app.csv와 같은 자리 |
| app0 | app/ota_0 | 0x10000 | 0x1C0000 (1.75MB) | 예전 3MB 한 칸 |
| app1 | app/ota_1 | 0x1D0000 | 0x1C0000 (1.75MB) | 새로 생김 (OTA 받는 칸) |
| spiffs | data/spiffs | 0x390000 | 0x60000 (384KB) | LittleFS 그래프 기록. 예전 0x310000 896KB → **위치가 바뀌어 첫 부팅에 포맷 (기록 지워짐)** |
| coredump | data/coredump | 0x3F0000 | 0x10000 (64KB) | huge_app.csv와 같음. 끝 0x400000 = 4MB |

## 1. 처음 한 번: USB로 4개 이미지 전부 (huge_app → 새 파티션)

파티션 표가 바뀌므로 첫 번째는 **반드시 USB**로 부트로더·파티션 표·boot_app0·앱 4개를 모두 올린다. OTA로는 파티션 표를 바꿀 수 없다 (지금 기기의 huge_app 표에는 app1 칸이 없어 OTA가 실패함).

1. 빌드: `cd firmware` → `pio run -e esp32`
2. 보드를 다운로드 모드로: **BOOT를 누른 채 EN을 눌렀다 떼고, BOOT를 뗌** (자동 리셋은 이 보드에서 안 됨, DEC-NET-07)
3. 올리기 (둘 중 하나)
   - PlatformIO: `pio run -e esp32 -t upload --upload-port COM8` (PlatformIO는 4개 이미지를 모두 올림. 자동 리셋이 실패하면 아래 esptool로)
   - esptool 직접 (`<PIO>` = PlatformIO 코어 폴더, 보통 `%USERPROFILE%\.platformio`):
     ```
     python <PIO>/packages/tool-esptoolpy/esptool.py --chip esp32 --port COM8 --baud 460800 --before no_reset --after hard_reset ^
       write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB ^
       0x1000  .pio/build/esp32/bootloader.bin ^
       0x8000  .pio/build/esp32/partitions.bin ^
       0xe000  <PIO>/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin ^
       0x10000 .pio/build/esp32/firmware.bin
     ```
   - (선택) 옛 기록 자리를 확실히 비우려면 위 write_flash 전에 같은 다운로드 모드에서
     `esptool.py --chip esp32 --port COM8 --before no_reset --after no_reset erase_region 0x390000 0x60000`
     (NVS 0x9000은 건드리지 않음. 안 해도 첫 부팅에 마운트 실패 → 자동 포맷)
4. 첫 부팅 시리얼에서 확인 (`pio device monitor -e esp32`):
   - `[hist] LittleFS OK (… / 393216 bytes)` (마운트 실패 → 포맷 → OK. 그래프 24시간·30일 기록은 비어 있음)
   - Wi-Fi가 예전 설정으로 바로 연결되고 API 토큰이 그대로 (NVS 유지). `[ota] 준비 (포트 3232, 비밀번호 = API 토큰)`

`erase_flash`(칩 전체 지우기)는 쓰지 말 것: NVS의 설정·토큰·터치 보정까지 지워진다.

## 2. 그다음부터: OTA (Wi-Fi)

비밀번호는 API 토큰 (화면 메뉴 > API 토큰, DEC-SEC-04). 토큰을 파일에 적지 말고 환경변수 `AQ_OTA_TOKEN`으로 넘긴다.

```
# PowerShell
$env:AQ_OTA_TOKEN = "<TOKEN>"
pio run -e esp32_ota -t upload                              # 기본 aqmon-f9d0.local
pio run -e esp32_ota -t upload --upload-port 192.168.0.25   # .local 이름이 안 풀리면 IP

# Git Bash
export AQ_OTA_TOKEN=<TOKEN>
pio run -e esp32_ota -t upload
```

- `env:esp32_ota`는 `env:esp32`와 같은 펌웨어를 `upload_protocol = espota`, `--port=3232 --auth=${sysenv.AQ_OTA_TOKEN}`로 올린다
- espota.py 직접: `python <PIO>/packages/framework-arduinoespressif32/tools/espota.py -i aqmon-f9d0.local -p 3232 -a <TOKEN> -f .pio/build/esp32/firmware.bin` (`-a`가 비밀번호)
- espota는 PC 쪽에서 임시 TCP 포트를 열고 기기가 거기로 접속해 받아 간다 → Windows 방화벽이 Python을 막으면 허용 필요
- 업로드 중에는 화면이 멈추고 센서 읽기·HTTP API·허브 폴링이 멈춤 (loop 워치독은 그동안 끔, 끝나면 다시 켜고 재부팅). 진행은 시리얼 `[ota] 10%…`. 실패하면 `[ota] 오류 n` 뒤 그대로 동작 (기존 앱 칸 유지)
- 토큰이 틀리면 espota가 인증 실패(Authenticating…FAIL)로 끝나고 기기는 바뀌지 않음 (시리얼 `[ota] 오류 0`)
- 토큰을 재생성하면 OTA 비밀번호도 곧바로 새 토큰으로 바뀜. 토큰이 없으면(Wi-Fi 설정 전) OTA를 열지 않음
- 다른 기기 이름이면 `--upload-port aqmon-xxxx.local` (xxxx = MAC 끝 4자리)

> 🔒 OTA는 TLS가 없다. 비밀번호는 MD5 챌린지로 오가지만 펌웨어 자체는 LAN 안에서 평문으로 전송된다. 신뢰할 수 있는 집 안 LAN에서만 (REQ-SEC-10).

## 3. 되돌리기

`huge_app.csv`(앱 3MB 한 칸)로 돌아가려면 `platformio.ini`의 `board_build.partitions`를 바꾸고 `-DAQ_HAS_OTA=0`을 더한 뒤 1번처럼 USB로 4개 이미지를 올린다. 그래프 기록은 다시 지워지고 NVS 설정은 남는다.
