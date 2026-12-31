# 펌웨어 올리기 안내서 (처음 보는 사람용)

> **어느 안**: 두 안 공통 (수작업 안 v2 / PCB 보드 안). [두 안 비교](../README.md#두-안-한눈에)

이 저장소를 처음 받은 사람이 공기질 측정기(NodeMCU-32S)에 펌웨어를 올리는 순서.

- 첫 번째는 USB, 그다음부터는 Wi-Fi(OTA)로 올림
- Windows PowerShell 기준. Git Bash·macOS/Linux는 다른 점만 짧게 적음
- 위에서부터 순서대로 따라 하면 됨. 막히면 [5. 문제 해결](#5-문제-해결)

## 한눈에 보기

| 순서 | 할 일 | 한 번만? |
|---|---|---|
| [0. 준비](#0-준비) | Git·Python·PlatformIO 설치, USB 드라이버, 저장소 받기, OTA용 방화벽 규칙 | PC마다 한 번 |
| [1. 기기 정보 알아내기](#1-기기-정보-알아내기) | 화면 메뉴에서 기기 이름·IP·펌웨어 버전·API 토큰 보기 | 올릴 때마다 |
| [2. 처음 한 번: USB](#2-처음-한-번-usb) | COM 포트 찾기 → BOOT 누른 채 EN → 올리기 | 새 보드·고장 때 |
| [3. OTA (Wi-Fi)](#3-ota-wi-fi) | 토큰을 환경변수로 → `pio run -e esp32_ota -t upload` | 평소 |
| [4. 성공 확인](#4-성공-확인) | 브라우저로 `http://<IP>/api/info`의 `fw` | 올릴 때마다 |

빌드 환경 (DEC-SYS-06, 2027-01-01): 두 기기가 같은 환경

| 화면 | 제품 펌웨어 (USB) | OTA | 화면·터치 점검 | 기기 |
|---|---|---|---|---|
| 이전 화면 (ILI9341) | `esp32` | `esp32_ota` (기본 주소) | `esp32_tfttest` | `aqmon-f9d0` |
| 이번 화면 (ST7789) | `esp32` | `esp32_ota` + `--upload-port aqmon-2d70.local` | `esp32_tfttest` | `aqmon-2d70` |

- 두 화면을 부팅 때 자동 판별 (0.4.1 0b3419a, 두 기기 화면 확인 2026-12-31). 스마트싱스 직결 포함 (쓸지는 메뉴)
- ~~화면 칩별 빌드 `esp32_st7789`·`esp32_st7789_ota`·`esp32_st7789_tfttest` (DEC-HW-26, 2026-12-23)~~, ~~직결 판 `esp32_st24_nobt_ota`·`esp32_st24_nobt_st7789_ota`~~ → 2027-01-01 삭제. 옛 펌웨어가 필요하면 태그 `fw-v0.5.1`
- 어느 화면인지 모르면: 시리얼 `[tft]` 로그 또는 `/api/info`의 `panel`. 판별이 틀리면 개발자 메뉴 › 기타 › 화면 칩

꼭 지킬 것

- **모든 `pio` 명령은 `firmware` 폴더에서** 실행 (저장소 맨 위 폴더가 아님)
- **API 토큰은 파일·커밋·채팅에 남기지 않음**: 환경변수로만 넘김
- `erase_flash`(칩 전체 지우기)는 쓰지 않음: Wi-Fi 설정·토큰·터치 보정까지 지워짐
- OTA는 암호화(TLS)가 없음 → 믿을 수 있는 집 안 LAN에서만 (REQ-SEC-10)

## 0. 준비

### 설치할 것

| 무엇 | 어떻게 | 확인 명령 |
|---|---|---|
| Git | https://git-scm.com 에서 설치 | `git --version` |
| Python 3 | https://www.python.org 에서 설치 ("Add python.exe to PATH" 체크)[^py] | `python --version` |
| PlatformIO Core | 아래 둘 중 하나 | `pio --version` |

PlatformIO 설치 (둘 중 하나)

- 명령줄: `pip install -U platformio`
  - `pio`를 못 찾으면 `python -m platformio` 로 바꿔 쓰면 됨
- VS Code: 확장 "PlatformIO IDE" 설치 → 아래 터미널 창에서 `pio` 사용
- 확인한 버전: PlatformIO Core 6.2.0[^pio-ver]
- 보드 지원 패키지(`espressif32@7.1.3`)와 라이브러리 버전은 `firmware/platformio.ini`에 고정되어 있어, 첫 빌드 때 자동으로 받음 (몇 분 걸림)

### USB 케이블·드라이버

- 케이블: **데이터선이 있는** USB-C 케이블 (충전 전용 케이블은 COM 포트가 안 생김)
- 보드의 USB-UART 칩에 맞는 드라이버[^uart]
  - 보드 USB-C 옆 작은 칩 글자를 보거나, 꽂은 뒤 장치 관리자 이름으로 구분
  - **CP2102** (이 프로젝트 실물): Silicon Labs "CP210x USB to UART Bridge VCP" 드라이버
  - **CH340**: WCH "CH341SER" 드라이버
  - Windows 11은 자동으로 잡히는 경우가 많음 → 먼저 꽂아 보고 [COM 포트 찾기](#com-포트-찾기)

### 저장소 받기

```powershell
git clone <저장소 주소>
```

```powershell
cd <받은 폴더>\firmware
```

- 이 뒤의 `pio` 명령은 모두 이 `firmware` 폴더에서 실행
- 폴더가 틀리면 `NotPlatformIOProjectError` (→ [문제 해결](#5-문제-해결))

### 빌드만 먼저 해 보기 (선택)

```powershell
pio run -e esp32
```

- 끝에 `SUCCESS`가 나오면 준비 끝
- 빌드 전에 한글 글꼴 검사 스크립트가 자동으로 돎 (`tools/pio_font_check.py`, 따로 할 일 없음)

### OTA용 방화벽 열기 (PC마다 한 번)

OTA는 인증 뒤 **기기가 PC 쪽 TCP 3233 포트로 거꾸로 접속**해 펌웨어를 받아 감[^espota-port]. Windows 방화벽이 이 연결을 막으면 `No response from device`로 실패함 (특히 Wi-Fi가 '공용(Public)' 네트워크일 때).

1. 네트워크 종류 확인 (일반 창에서 됨):

   ```powershell
   Get-NetConnectionProfile
   ```

   - `NetworkCategory`가 `Public`이면 막힐 가능성이 큼
2. **관리자 권한 PowerShell**을 엶: 시작 메뉴에서 PowerShell 오른쪽 클릭 → "관리자 권한으로 실행"
   - 일반 창에서 하면 `액세스가 거부되었습니다` (Windows System Error 5)
3. 규칙 추가 (`<기기 IP>` 자리에 [1.](#1-기기-정보-알아내기)에서 본 IP):

   ```powershell
   New-NetFirewallRule -DisplayName "AQ monitor OTA (espota 3233)" -Direction Inbound -Protocol TCP -LocalPort 3233 -RemoteAddress <기기 IP> -Action Allow -Profile Any
   ```

   - 기기 IP가 바뀌면 규칙도 바꿔야 함. 번거로우면 `-RemoteAddress LocalSubnet` (같은 공유기 안 모든 기기 허용, 조금 덜 좁음)
   - 받는 포트 3233은 `platformio.ini` `env:esp32_ota`의 `--host_port=3233`으로 고정해 둔 값
- 2026-12-06 OTA 시험에서 찾은 방법. 이 규칙으로 OTA 성공 확인 (fw 0.3.2·0.3.3, 2026-12-06)

## 1. 기기 정보 알아내기

측정기 화면(터치)에서 봄. 화면이 꺼져 있으면 아무 곳이나 한 번 눌러 깨움.

- **메뉴 여는 법**: 화면 맨 위 상태바의 **시계**를 누름
- 메뉴는 분류별로 나뉨: 통신 · 화면 · 센서 · 기타

| 알고 싶은 것 | 화면 위치 | 모양 |
|---|---|---|
| IP 주소 | 메뉴 › 통신 › **Wi-Fi** (또는 개발자 메뉴 › 기타 › 기기 정보, 메뉴 제목을 한 번 누르면 개발자 메뉴) | 예: `192.168.0.25` |
| 기기 이름 | 메뉴 › 통신 › **Wi-Fi**의 MAC 끝 4자리 | `aqmon-` + 끝 4자리 소문자, 예: MAC `…:F9:D0` → `aqmon-f9d0` |
| 펌웨어 버전 | 개발자 메뉴 › 기타 › **기기 정보** (메뉴 제목을 한 번 누름, ~~메뉴 › 기타 ›~~ 0.4.1-5a7d부터) | 예: `0.4.1-cd07` (배포는 `0.4.1`) |
| API 토큰 (OTA 비밀번호) | 메뉴 › 통신 › **허브 연결** 화면의 API 토큰 (옛 메뉴 이름 API 토큰, 상태바 왼쪽 집 모양 아이콘으로도 열림) | 16진수 32자, 화면에 16자씩 두 줄 → **두 줄을 이어 붙인 것**이 토큰 |

- Wi-Fi 화면 상단 상태바의 Wi-Fi 아이콘을 눌러도 Wi-Fi 화면이 열림
- 토큰 자리에 "Wi-Fi 설정 후 생성됩니다"가 보이면 아직 Wi-Fi 설정 전 → Wi-Fi 화면 [설정 모드]를 2초 눌러 공유기에 먼저 연결[^wifi-setup]
- 토큰 화면의 **[재생성]은 누르지 않음**: 누르면 토큰이 바뀌어 SmartThings 허브 연결을 다시 해야 함
- IP를 알면 PC 브라우저로 `http://<IP>/api/info` 에서도 `hostname`·`ip`·`fw`를 볼 수 있음 (토큰은 안 나옴)

## 2. 처음 한 번: USB

새 보드, 칩을 지운 보드, 파티션이 다른 옛 펌웨어 보드는 USB로 올려야 함. OTA는 이미 이 펌웨어가 들어 있는 기기에서만 됨.

### COM 포트 찾기

1. 보드를 PC에 USB로 꽂음
2. 시작 버튼 오른쪽 클릭 → **장치 관리자** → **포트(COM & LPT)** 펼치기
3. `Silicon Labs CP210x USB to UART Bridge (COM8)` 또는 `USB-SERIAL CH340 (COM5)` 같은 줄의 **COMn**이 포트
   - 뺐다 꽂을 때 사라졌다 나타나는 줄이 이 보드
   - 명령으로 보려면 `pio device list`

### 올리기

1. **다운로드 모드로 넣기**: 보드의 **BOOT 버튼을 누른 채 EN 버튼을 눌렀다 떼고, BOOT를 뗌**
   - 이 보드는 PC가 자동으로 다운로드 모드로 넣지 못함 (DEC-NET-07)
   - 손 케이스 (`aqmon-2d70`, COM14)는 버튼 없이 올라감 (PC 자동 리셋). 가끔 자동 리셋이 실패하면 같은 명령을 다시 실행 (2026-12-29)
2. 올리기 (`COM8` 자리에 찾은 포트):

   ```powershell
   pio run -e esp32 -t upload --upload-port COM8
   ```

   - `Connecting....` 에서 멈추거나 실패하면 1번을 다시 하고 바로 다시 실행
   - 그래도 안 되면 [부록 A](#부록-a-예전-기기-이전-2026-12-04)의 esptool 직접 명령 (`--before no_reset`)
3. 끝나고 `Hard resetting via RTS pin...` 이 나와도 기기가 안 켜지면 **EN을 한 번** 누름

### 확인

```powershell
pio device monitor -e esp32
```

- 시리얼 로그에 다음 줄이 보이면 정상 (끝낼 때 `Ctrl+C`)
  - `[net] mDNS aqmon-xxxx.local, …` → 기기 이름
  - `[ota] 준비 (포트 3232, 비밀번호 = API 토큰)` → 다음부터 OTA 가능
  - `[ota] API 토큰이 없어 OTA를 열지 않음` → Wi-Fi 설정 전 ([1.](#1-기기-정보-알아내기)의 설정 모드)
- 화면에 메인 측정값이 뜨는지 봄

## 3. OTA (Wi-Fi)

PC와 측정기가 **같은 공유기(LAN)**에 있어야 함. 비밀번호는 API 토큰.

### 1) 토큰을 환경변수로 넣기

PowerShell 창에서 아래 줄을 **글자 그대로** 실행:

```powershell
$env:AQ_OTA_TOKEN = Read-Host "API 토큰"
```

- `API 토큰:` 프롬프트가 뜨면 **토큰(32자)을 붙여 넣고 Enter**
  - 따옴표 안 "API 토큰"은 프롬프트에 보일 안내문일 뿐, 바꾸지 않음
  - 명령 줄 자체에 토큰을 적지 않음 → 명령 기록에 안 남음
- 들어갔는지 확인 (토큰 값은 보이지 않고 길이만):

  ```powershell
  $env:AQ_OTA_TOKEN.Length
  ```

  - `32`가 나와야 함. `0`이나 빈 줄이면 다시 넣기
- 이 값은 **지금 이 PowerShell 창에만** 있음: 창을 닫거나 다른 창에서는 다시 넣어야 함

### 2) 올리기 (같은 창에서)

```powershell
pio run -e esp32_ota -t upload --upload-port 192.168.0.25
```

- `192.168.0.25` 자리에 [1.](#1-기기-정보-알아내기)에서 본 IP
  - 기기 이름도 됨: `--upload-port aqmon-f9d0.local` (안 풀리면 IP로)
  - `--upload-port`를 빼면 `platformio.ini` 기본값으로 감: `esp32_ota`는 `aqmon-f9d0.local` (손 케이스는 `--upload-port aqmon-2d70.local`, ~~`esp32_st7789_ota`는 `aqmon-2d70.local`~~ 2027-01-01 삭제)
- 진행: `Authenticating...OK` → `Uploading: [====…] 100%` → `SUCCESS`
- 올리는 동안 측정기 화면·센서·HTTP API가 잠깐 멈춤. 끝나면 스스로 재부팅 (정상)[^ota-wdt]
- fw 0.3.4부터 측정기 화면에 "펌웨어 업데이트 중" 상자와 진행 %가 뜸. **새 기능은 그다음 OTA부터 보임**: 상자를 그리는 건 지금 기기에 들어 있는 (받는 쪽) 펌웨어라, 0.3.3에서 0.3.4로 올릴 때는 상자가 없음
- 토큰이 틀리면 화면에는 아무것도 안 뜨고 PC에 `Authenticating...FAIL`만 나옴
- 실패해도 기기는 원래 펌웨어로 계속 동작 (앱 칸 2개를 번갈아 씀)
- **자동 복구** (0.4.1부터, DEC-NET-13): 새 펌웨어는 켜진 뒤 메모리·Wi-Fi 기능이 60초 정상이면 확정. 확정 전에 다시 켜지거나 3분 안에 확정 못 하면 이전 펌웨어로 돌아가고 화면에 안내가 한 번 뜸
  - Wi-Fi는 연결이 아니라 무선 기능만 봄 → 공유기 없는 곳에서도 확정. Wi-Fi를 꺼 두었으면 생략
  - **올린 뒤 약 1분은 전원을 끄지 말 것** (확정 전에 끄면 이전 펌웨어로 돌아감)
  - USB로 올린 펌웨어는 해당 없음. 이 기능이 없는 옛 펌웨어에서 처음 올릴 때는 안내가 안 나옴

### 3) 끝나면 토큰 지우기 (선택)

```powershell
Remove-Item Env:AQ_OTA_TOKEN
```

### 다른 셸

- Git Bash: `read -rsp "API 토큰: " AQ_OTA_TOKEN; export AQ_OTA_TOKEN` → `echo ${#AQ_OTA_TOKEN}` 로 길이 확인 → 같은 창에서 `pio run …`
- macOS/Linux: 위 Git Bash와 같음. USB 포트는 `/dev/cu.SLAB_USBtoUART`(macOS)·`/dev/ttyUSB0`(Linux) 꼴

### 토큰 다루기

- 파일(`platformio.ini`, 메모장, 스크립트)·커밋·채팅·스크린숏에 남기지 않음
- **OTA 출력을 로그·이슈·채팅에 붙일 때 `'auth': '…'` 줄을 지움**: 토큰이 그대로 찍혀 나옴. 이미 붙였으면 토큰 재생성
- 토큰이 새어 나갔다고 생각되면 기기 화면 허브 연결 › [재생성] 2초 → OTA 비밀번호도 곧바로 새 토큰으로 바뀜 (허브 연결은 다시)[^regen]

## 4. 성공 확인

브라우저 주소창에:

```
http://192.168.0.25/api/info
```

- 맨 앞 `"fw":"0.4.1-cd07"` 같은 값이 **올린 버전**이면 성공
  - 올린 버전 = `firmware/VERSION` + `firmware/`를 마지막으로 바꾼 커밋 앞 4자리 (문서만 커밋하면 그대로. `firmware/`에 커밋 안 된 변경이 있으면 끝에 `+`, 태그 `fw-v<버전>` 뒤로 `firmware/` 변경이 없으면 `0.4.1`만)[^ver]
  - ~~`firmware/src/main.cpp`의 `AQ_FW_VERSION`~~ (0.4.0까지)
- 측정기 화면 개발자 메뉴 › 기타 › 기기 정보의 펌웨어 버전도 같아야 함
- 한 번 더 확인하려면 `"uptime_s"`가 작은 수 (방금 재부팅)
- 0.4.1부터: 1분쯤 뒤 `"ota"`의 `"pending":false`면 확정됨. `"reverted"`에 버전이 있으면 그 펌웨어가 확정 못 하고 되돌아온 것

## 5. 문제 해결

| 증상 (화면·로그) | 원인 | 할 일 |
|---|---|---|
| `NotPlatformIOProjectError` | `firmware` 폴더가 아닌 곳에서 실행 | `cd <받은 폴더>\firmware` 뒤 다시 |
| `'auth': ''` 이 보이고 `Authenticating...FAIL` | **이 창에 토큰이 없음**: 다른 창에서 넣었거나 `Read-Host`에서 빈 Enter | 같은 창에서 [3-1)](#1-토큰을-환경변수로-넣기) 다시, `.Length`가 32인지 확인 |
| `auth` 값은 있는데 `Authenticating...FAIL` | 토큰이 틀림 (오타·앞뒤 공백·두 줄 중 한 줄만) 또는 기기에서 재생성됨 | 기기 화면 허브 연결의 API 토큰을 다시 보고 넣기 (시리얼에는 `[ota] 오류 0`) |
| `Host aqmon-xxxx.local Not Found` 등 이름이 안 풀림 | PC에서 mDNS(.local)가 안 됨 | `--upload-port <IP>` 로 |
| `Authenticating...OK` 뒤 `Waiting for device...` → `No response from device` | 기기가 PC 3233 포트로 거꾸로 접속하는데 Windows 방화벽이 막음 (특히 '공용' 네트워크)[^espota-port] | [방화벽 열기](#ota용-방화벽-열기-pc마다-한-번) 규칙 추가, 기기 IP가 바뀌었으면 규칙의 `-RemoteAddress`도 바꿈 |
| 방화벽을 열었는데도 `No response from device`, 시리얼에 `Updater begin malloc failed` 또는 `[ota] 오류 1` | 기기 메모리 부족 (fw 0.3.1 버그, DEC-SYS-03) | [2.](#2-처음-한-번-usb) USB로 0.3.2 이상을 올림 |
| `New-NetFirewallRule` 에서 `액세스가 거부되었습니다` (System Error 5) | 일반 PowerShell 창 | 관리자 권한 PowerShell에서 다시 |
| 인증은 OK인데 업로드가 멈추거나 시간 초과 | Windows 방화벽이 Python을 막음[^espota-port] | 위 3233 규칙, 또는 "Windows Defender 방화벽 › 앱 허용"에서 Python 허용 |
| 포트 `3232` 연결 안 됨 | 기기가 OTA를 안 엶 (토큰 없음·Wi-Fi 끊김·OTA 없는 옛 펌웨어) | 화면에서 Wi-Fi 연결·토큰 확인, 옛 펌웨어면 [2.](#2-처음-한-번-usb) USB로 |
| 장치 관리자에 COM 포트가 없음 | 충전 전용 케이블·드라이버 없음 | 데이터 케이블로 바꾸기, [드라이버](#usb-케이블드라이버) 설치 |
| `Could not open COM8` / 접근 거부 | 다른 프로그램(시리얼 모니터 등)이 포트를 잡고 있음 | 모니터 창 `Ctrl+C`로 닫고 다시 |
| `Failed to connect to ESP32: … Wrong boot mode` / `Connecting....` 반복 | 다운로드 모드가 아님 | BOOT 누른 채 EN → BOOT 떼고 곧바로 다시 실행 |
| OTA 뒤 "이전 펌웨어로 돌아옴" 안내, `fw`가 옛 버전, `/api/info` `ota.reverted`에 새 버전 | 새 펌웨어가 3분 안에 확정 못 함 (메모리 부족·멈춤·Wi-Fi 기능 이상) 또는 확정 전 전원 끔·재시작 (DEC-NET-13) | 전원을 끄지 않고 다시 OTA. 또 돌아오면 시리얼 로그·기기 정보·점검 기록을 보고 펌웨어를 고침 |
| OTA 중 화면이 멈춤·센서 값이 안 바뀜 | 정상 (업로드 중에는 다른 일을 멈춤) | 끝나고 재부팅될 때까지 기다림 (1분 안쪽) |
| `pio`를 찾을 수 없음 | PlatformIO가 PATH에 없음 | `python -m platformio run …` 또는 VS Code PlatformIO 터미널 |

## 부록 A. 예전 기기 이전 (2026-12-04)

2026-12-04 전 펌웨어(파티션 `huge_app.csv`, 앱 3MB 한 칸, OTA 없음)가 든 기기를 지금 파티션으로 옮길 때만 해당. 새 보드는 [2.](#2-처음-한-번-usb)만 하면 됨.

- OTA로는 파티션 표를 바꿀 수 없음[^ota-fail] → 반드시 USB로 4개 이미지 전부 (부트로더·파티션 표·boot_app0·앱)
- 첫 USB 업로드 뒤 그래프 기록은 지워지고 NVS 설정(Wi-Fi·토큰·터치 보정)은 남음
- `env:esp32`는 파티션 표 `firmware/partitions_aq_4mb.csv`를 씀 (DEC-NET-07, REQ-NET-14·SEC-04)

### 파티션 표

새 파티션: 앱 칸 2개 (1.75MB씩) + LittleFS 384KB. NVS는 예전 자리 그대로.

| 이름 | 종류 | 위치 | 크기 | 비고 |
|---|---|---|---|---|
| nvs | data/nvs | 0x9000 | 0x5000 (20KB) | 설정·토큰·Wi-Fi·터치 보정·부팅 횟수. huge_app.csv와 같은 자리 → **유지** |
| otadata | data/ota | 0xE000 | 0x2000 (8KB) | 어느 앱 칸으로 부팅할지. huge_app.csv와 같은 자리 |
| app0 | app/ota_0 | 0x10000 | 0x1C0000 (1.75MB) | 예전 3MB 한 칸 |
| app1 | app/ota_1 | 0x1D0000 | 0x1C0000 (1.75MB) | 새로 생김 (OTA 받는 칸) |
| spiffs | data/spiffs | 0x390000 | 0x60000 (384KB) | LittleFS 그래프 기록. **위치가 바뀌어 첫 부팅에 포맷 (기록 지워짐)**[^spiffs-old] |
| coredump | data/coredump | 0x3F0000 | 0x10000 (64KB) | huge_app.csv와 같음. 끝 0x400000 = 4MB |

### esptool 직접 올리기

`pio run -e esp32 -t upload`가 다운로드 모드에서도 실패할 때. 먼저 `pio run -e esp32`로 빌드하고, BOOT 누른 채 EN으로 다운로드 모드에 넣은 뒤 `firmware` 폴더에서 (`<PIO>` = PlatformIO 코어 폴더, 보통 `$env:USERPROFILE\.platformio`):

```powershell
python <PIO>\packages\tool-esptoolpy\esptool.py --chip esp32 --port COM8 --baud 460800 --before no_reset --after hard_reset write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB 0x1000 .pio\build\esp32\bootloader.bin 0x8000 .pio\build\esp32\partitions.bin 0xe000 <PIO>\packages\framework-arduinoespressif32\tools\partitions\boot_app0.bin 0x10000 .pio\build\esp32\firmware.bin
```

- (선택) 옛 기록 자리 비우기: 위 명령 전에 같은 다운로드 모드에서
  `python <PIO>\packages\tool-esptoolpy\esptool.py --chip esp32 --port COM8 --before no_reset --after no_reset erase_region 0x390000 0x60000`
  - NVS 0x9000은 건드리지 않음
  - 안 해도 첫 부팅에 마운트 실패 → 자동 포맷

### 첫 부팅 확인 (`pio device monitor -e esp32`)

- `[hist] LittleFS OK (… / 393216 bytes)`[^lfs-first]
- Wi-Fi가 예전 설정으로 바로 연결되고 API 토큰이 그대로 (NVS 유지)
- `[ota] 준비 (포트 3232, 비밀번호 = API 토큰)`

### espota 직접 (OTA 대안)

`pio run -e esp32_ota`가 안 될 때 같은 일을 직접 (`-a`가 비밀번호, 환경변수에서 읽음):

```powershell
python <PIO>\packages\framework-arduinoespressif32\tools\espota.py -i 192.168.0.25 -p 3232 -P 3233 -a $env:AQ_OTA_TOKEN -f .pio\build\esp32\firmware.bin
```

### 되돌리기 (huge_app로)

1. `platformio.ini`의 `board_build.partitions`를 `huge_app.csv`로 바꿈
2. `build_flags`에 `-DAQ_HAS_OTA=0`을 더함
3. 위처럼 USB로 4개 이미지를 올림

- 그래프 기록은 다시 지워지고 NVS 설정은 남음

## 각주

[^py]: PlatformIO가 Python 위에서 돎. 확인한 버전 Python 3.12.
[^pio-ver]: 2026-12-06 이 프로젝트 PC 기준. PlatformIO Core 버전 자체는 저장소에 고정하지 않음 (보드 패키지·라이브러리는 `platformio.ini`에 고정).
[^uart]: NodeMCU-32S는 판매처에 따라 CP2102 또는 CH340을 씀 (DEC-HW-14). 이 프로젝트 실물은 CP2102, COM8.
[^wifi-setup]: 설정 모드를 열면 측정기가 AP `AQMON-XXXX`를 열고 화면에 비밀번호(숫자 8자리)를 보여 줌. 폰으로 접속하면 설정 페이지가 뜨고(안 뜨면 `http://192.168.4.1`), 2.4GHz 공유기를 골라 저장. API 토큰은 이때 처음 만들어짐. 자세한 화면 설명은 [UI_DESIGN.md](../UI_DESIGN.md) §3.6 Wi-Fi 연결.
[^ota-wdt]: 업로드 중에는 loop 워치독을 끔. 끝나면 다시 켜고 재부팅. 시리얼에는 `[ota] 시작` → `[ota] 10%…` → `[ota] 끝, 재부팅`, 실패면 `[ota] 오류 n (0 인증, 1 시작, 2 연결, 3 수신, 4 끝)`.
[^regen]: 재생성하면 SmartThings 쪽은 측정기 허브 연결 화면 [허브 연결] 2초로 다시 이어야 함 ([edge/install.md](edge/install.md)). 옛 토큰으로는 API 401·OTA 거부.
[^ver]: 버전 규칙은 [releases.md](releases.md).
[^espota-port]: espota는 PC 쪽에서 TCP 포트를 열고, 인증 뒤 기기가 그 포트로 접속해 펌웨어를 받아 감. 그래서 PC 방화벽이 들어오는 연결을 막으면 인증은 되고 업로드만 멈춤. 포트는 원래 매번 임의로 정해지는데, 방화벽 규칙을 하나로 두려고 `--host_port=3233`(espota `-P`)으로 고정 (2026-12-06).
[^ota-fail]: 옛 huge_app 표에는 app1 칸이 없어 OTA가 실패함.
[^spiffs-old]: 예전 위치·크기 0x310000 896KB.
[^lfs-first]: 마운트 실패 → 포맷 → OK. 그래프 1시간·24시간 기록은 비어 있음.
