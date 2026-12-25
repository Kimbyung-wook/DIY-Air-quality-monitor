# Edge 드라이버 설치 절차

> **어느 안**: 두 안 공통 (수작업 안 v2 / PCB 보드 안). [두 안 비교](../../README.md#두-안-한눈에)

SmartThings Edge 드라이버를 시험·등록·허브 설치하고 측정기를 앱에 추가하는 절차.
드라이버 이름 `BwAQM10in1 Air Quality (LAN)`, 기기 모델 `BwAQM10in1` (제조사 `BwHome`, 2026-12-03).

## 한눈에 보기

0. [로컬 확인](#0-로컬-확인-계정-필요-없음) — 계정 없이 시험·zip 만들기
1. [커스텀 capability 등록](#1-커스텀-capability-등록-한-번만) — 한 번만
2. [네임스페이스를 드라이버 파일에 넣기](#2-네임스페이스를-드라이버-파일에-넣기)
3. [커스텀 capability 화면 정의 올리기](#3-커스텀-capability-화면-정의-올리기)
4. [채널 만들기](#4-채널-만들기-한-번만) — 한 번만, 허브 등록
5. [드라이버 업로드 → 채널 배정 → 허브 설치](#5-드라이버-업로드--채널-배정--허브-설치) — 고친 뒤 다시 올릴 때도
6. [기기 추가 (SmartThings 앱)](#6-기기-추가-smartthings-앱) — 검색, [허브 연결]로 토큰 전달, 기기 설정
7. [로그 보기](#7-로그-보기) — `[aq]` 로그 뜻
8. [실물 없이 시험 (가짜 장치)](#8-실물-없이-시험-가짜-장치)
9. [지우기](#9-지우기)

공통

- SmartThings 계정 작업 (로그인, 커스텀 capability 등록, 업로드, 채널, 허브 설치)은 **직접 실행**함
- 명령은 모두 저장소 맨 위 폴더 (`airqualitymonitor`)에서 PowerShell로 실행, SmartThings CLI 3.0.0 기준
- 처음 명령을 실행하면 브라우저가 열려 SmartThings 로그인을 물음

> 🔒 **보안 주의 (REQ-SEC-10)**: 측정기와 허브는 TLS 없이 **평문 HTTP**로 통신함.
> - API 토큰 (= OTA 비밀번호)이 요청마다 그대로 실려 같은 LAN 안에서는 엿볼 수 있음
> - 신뢰할 수 있는 집 안 LAN에서만 사용, 손님용 Wi-Fi·공용 네트워크에 두지 않음
> - 토큰이 샜다고 생각되면: 측정기 메뉴 '허브 연결'에서 [재생성]을 2초 눌러 바꾸고 [허브 연결]을 다시 하거나 (아래 §6) 기기 설정의 API 토큰을 새 값으로 고침
> - 허브 연결 (`/api/pair`)도 같은 평문 HTTP → 창이 열린 2분 동안은 같은 LAN에서 토큰을 볼 수 있음
> - 측정기에 "허브에 연결됨"이 떴는데 앱이 연결되지 않았으면 [재생성]

## 0. 로컬 확인 (계정 필요 없음)

시험용 가상환경에서 드라이버 시험을 돌리고, 업로드 없이 zip을 만듦.

처음 한 번만 시험용 가상환경을 만듦[^venv].
```powershell
python -m venv edge-driver\.venv
```
```powershell
edge-driver\.venv\Scripts\python.exe -m pip install -r edge-driver\tests\requirements.txt
```
시험 실행:
```powershell
edge-driver\.venv\Scripts\python.exe edge-driver\tests\run_tests.py
```
- 결과 끝에 `합계: 통과 109, 실패 0` (2026-12-25 PM 실행, ~~95 (2026-12-25 아침)~~, ~~85 (2026-12-21)~~, ~~74 (2026-12-05)~~)[^tests62]

```powershell
smartthings edge:drivers:package --build-only "$env:TEMP\aq-monitor.zip" edge-driver
```
- 업로드 없이 zip만 만듦 (프로필·config 서버 검증은 업로드 때 함)

프로필을 고칠 때:
- `profiles/aq-monitor.yml`만 고치고 숨김용 15개 (`aq-monitor-no-*.yml`)를 다시 만듦 (REQ-ST-21)
```powershell
python edge-driver/tools/gen_profiles.py
```
- `--check`: 지금 파일이 최신인지 (시험도 확인함)

## 1. 커스텀 capability 등록 (한 번만)

VOC 지수·NOx 지수·센서 상태 capability 3개를 계정 네임스페이스에 만듦.

```powershell
smartthings capabilities:create -i edge-driver/capabilities/vocIndex.json
```
```powershell
smartthings capabilities:create -i edge-driver/capabilities/noxIndex.json
```
```powershell
smartthings capabilities:create -i edge-driver/capabilities/sensorStatus.json
```
- 출력의 ID는 `<네임스페이스>.vocIndex` 꼴 (예: `amberpiano12345.vocIndex`)
- 계정에 네임스페이스가 여럿이면 `-n <네임스페이스>`로 정해 만듦 (예: `smartthings capabilities:create -n <네임스페이스> -i ...`)
- 네임스페이스는 이것으로도 볼 수 있음:
```powershell
smartthings capabilities:namespaces
```

## 2. 네임스페이스를 드라이버 파일에 넣기

드라이버 파일의 자리표시 `REPLACE_NAMESPACE`를 실제 네임스페이스로 바꿈.

```powershell
python edge-driver/tools/set_namespace.py <네임스페이스>
```
- 바뀌는 파일: `src/aq/custom.lua`, `profiles/*.yml` (16개), `capabilities/*.presentation.json`
- `--show`로 현재 값 확인, 다시 실행하면 이전 값 → 새 값으로 바꿈

## 3. 커스텀 capability 화면 정의 올리기

capability마다 화면 정의 (presentation)를 올림.

```powershell
smartthings capabilities:presentation:create <네임스페이스>.vocIndex -i edge-driver/capabilities/vocIndex.presentation.json
```
```powershell
smartthings capabilities:presentation:create <네임스페이스>.noxIndex -i edge-driver/capabilities/noxIndex.presentation.json
```
```powershell
smartthings capabilities:presentation:create <네임스페이스>.sensorStatus -i edge-driver/capabilities/sensorStatus.presentation.json
```
- 등록 직후에는 앱·허브에 반영되기까지 몇 분 걸릴 수 있음
- capability를 만든 직후 `Request to API failed with status 403` (빈 응답) → 잠시 뒤 같은 명령을 다시 실행[^403]
- 확인: `smartthings capabilities:presentation <네임스페이스>.noxIndex`

> 5단계 업로드 오류
> - `Capability does not exist: <네임스페이스>.vocIndex version 1` (422): 1단계를 안 했거나 다른 네임스페이스에 만든 것
> - `Invalid device profile specification` (400, details 없음): 화면 정의 (3단계)가 빠진 capability가 있는 것

## 4. 채널 만들기 (한 번만)

채널을 만들고 허브를 채널에 등록함.

```powershell
smartthings edge:channels:create
```
- 이름 (예: "DIY AQ"), 설명, 약관 URL (아무 주소)을 물어봄
- 나온 채널 ID를 적어 둠

허브를 채널에 등록:
```powershell
smartthings edge:channels:enroll
```

## 5. 드라이버 업로드 → 채널 배정 → 허브 설치

한 명령으로 하거나 단계별로 함.

한 번에 (채널·허브를 물어봄):
```powershell
smartthings edge:drivers:package edge-driver --install
```
또는 단계별로:
```powershell
smartthings edge:drivers:package edge-driver
```
```powershell
smartthings edge:channels:assign
```
```powershell
smartthings edge:drivers:install
```

- 고친 뒤 다시 올릴 때도 `smartthings edge:drivers:package edge-driver --install` (허브가 새 버전을 받음)

## 6. 기기 추가 (SmartThings 앱)

앱에서 검색 → 측정기에서 [허브 연결] 2초 → 필요하면 기기 설정.

**1. 준비**: ESP32 (또는 가짜 장치)를 켜고 같은 LAN에 둠

**2. 검색**: 앱 → 기기 추가 → **주변 기기 검색**

- mDNS `_aqmon._tcp`로 찾으면 장비마다 "공기질 측정기 xxxx"가 생김[^xxxx]
- 기기 구분은 IP가 아닌 장비 ID (DNI `aqmon-xxxx`)
- 못 찾으면 기기를 만들지 않음 (logcat `[aq] mDNS(_aqmon._tcp)로 측정기를 못 찾음`) → 측정기 전원·Wi-Fi, 허브와 같은 LAN인지 확인 후 다시 검색 (DEC-ST-06)

**3. 허브 연결** (토큰 자동 전달, REQ-SEC-11·12, REQ-ST-15~17)

- 기기가 생기면 측정기에서 메뉴 › **허브 연결** (옛 이름 API 토큰, 또는 메인 상태바의 집 아이콘)을 열고 **[허브 연결]을 2초** 누름
- 화면에 "허브 연결 대기 중 1:59"
- 2분 안에 드라이버가 다음 폴링 (기본 30초) 때 토큰을 받아 가면
  - 화면에 **"허브에 연결됨"**
  - 로그에 `[aq] 허브 연결(페어링) 완료`
- 토큰을 앱에 칠 필요 없음
- 대기 중에 토큰 화면을 떠나거나 화면이 꺼지면 창이 닫힘 → 그 화면에서 기다림
- 받은 토큰은 드라이버 기기 필드에 저장 (재시작해도 유지)
- 측정기에서 [재생성]하면: 다음 구독 (새로고침하면 바로)에서 401 → 드라이버가 받은 토큰을 지우고 다시 기다림 → [허브 연결] 2초를 다시 누름
- 예전 펌웨어 (`/api/pair` 없음, 404): 드라이버는 1시간마다 한 번만 확인하고 폴링은 그대로 → 아래 수동 입력

**4. 기기 설정 (preference)**

| 설정 | 내용 |
|---|---|
| **API 토큰** | 수동 입력 (허브 연결 대신). 측정기 메뉴 '허브 연결' 화면의 'API 토큰' 값. 넣으면 허브 연결로 받은 토큰보다 우선[^token-none] |
| **폴링 주기** | 기본 30초 (10~3600) |
| **기기 IP** | 비우면 mDNS로 찾은 값. `192.168.0.20` 또는 `192.168.0.20:8080` |

**5. IP가 바뀔 때**

- 측정기에 공유기 DHCP 고정 IP를 주면 편함
- 드라이버는 폴링이 2번 연속 실패하면 mDNS로 같은 장비 ID의 IP를 다시 찾음 (기기 IP preference가 비었을 때만)
- 주소가 바뀌면 `/api/info`의 `device_id`로 그 주소의 장비가 맞는지 확인, 다른 장비면 실패로 셈

**6. 수동 IP 기기** (2026-12-08 전 드라이버가 만든 "공기질 측정기 (IP 입력 필요)")

- 새로 만들지 않음 (DEC-ST-06). 이미 있는 것은 기기 IP preference로 그대로 동작
- 수동 IP로 추가한 기기는 `/api/info`의 `device_id`를 기억함 → 나중에 mDNS로 같은 장비가 보여도 새로 만들지 않음
- 이미 등록된 장비의 IP를 수동 기기에 넣으면 '센서 상태'에 "중복: xxxx 장비는 이미 등록됨"이 뜨고 오프라인 → 그 수동 기기를 삭제

## 7. 로그 보기

logcat에서 `[aq]` 로그로 구독·연결 상태를 봄.

```powershell
smartthings edge:drivers:logcat
```
허브와 드라이버를 고르면 `[aq]`로 시작하는 로그가 나옴.

| 로그 | 뜻·할 일 |
|---|---|
| `push 서버 포트 NNNNN` | 허브 쪽 이벤트 수신 포트 |
| `이벤트 구독 등록: 허브IP:포트->기기IP:80 (허브 시각 …, 장치 시각 맞춤 true\|false)` | 등록 때 허브 시각 (`os.time()`)도 보내 측정기 시계를 맞춤 (DEC-NET-02)[^ntp] |
| `capability 없음 (커스텀 등록·네임스페이스 확인)` | 1~3단계 확인 |
| `구독 거부(401)` | API 토큰 확인 |
| `허브 연결로 받은 토큰이 더는 맞지 않음` | 측정기에서 토큰을 재생성함 → [허브 연결] 2초 다시 |
| `허브 연결(페어링) 완료` | `/api/pair`로 토큰을 받아 저장, 바로 구독 |
| `측정기 펌웨어에 허브 연결(/api/pair)이 없음` | 예전 펌웨어 (한 번만 나옴). 토큰을 설정에 직접 넣거나 펌웨어 업데이트 |
| `다시 구독: 장치 재시작 \| 장치에 구독 없음 \| 장치 시각 없음` | 측정기가 재부팅·재플래시로 구독이나 허브 시각을 잃어 바로 다시 등록 (REQ-ST-18) |
| `저장된 IP 없음 → mDNS로 찾음: xxxx = IP:포트` | 스스로 복구 (2026-12-03)[^ip-recover] |
| `기기 IP 없음 (mDNS로도 못 찾음)` | 오프라인. 측정기 전원·Wi-Fi, 허브와 같은 LAN인지 확인[^no-ip] |
| `push 서버 시작 오류 (폴링만 동작, 구독·허브 시각 전달 안 됨)` | 폴링은 계속, 폴링 때마다 서버를 다시 띄워 보며 뜨면 바로 구독[^reuseaddr] |

## 8. 실물 없이 시험 (가짜 장치)

PC에서 가짜 측정기를 띄워 허브 연동을 시험함.

```powershell
python edge-driver/tools/fake_device.py --port 8080 --token test-token --id a1b2
```
장비 2대를 흉내 내려면 다른 창에서 포트·ID·구독 파일을 바꿔 하나 더:
```powershell
python edge-driver/tools/fake_device.py --port 8081 --token test-token --id c3d4 --sub-file edge-driver/tools/fake_device_sub_c3d4.json
```

- mDNS 광고를 안 함 → 앱 검색으로는 안 생김. 예전에 만든 수동 기기가 있으면 기기 IP에 `PC의 IP:8080`, API 토큰 `test-token`. 새로 더하는 길은 미정 (DEC-ST-06 남은 것)
- Windows 방화벽이 8080 수신을 막으면 허브가 못 붙음 (처음 실행 때 뜨는 방화벽 창에서 '개인 네트워크' 허용)

콘솔 명령

| 명령 | 동작 |
|---|---|
| `err scd41` | 오류 + `sensor_error` push |
| `ok scd41` | 복구 + `sensor_ok` push |
| `push`, `null co2_ppm`, `set co2_ppm 1800`, `chunked on`, `status`, `sub` | |
| `pair` | 허브 연결 창 2분 |
| `reboot` | 가동시간·시각 초기화 |
| `unsub` | 구독 잃음 |

- 허브 연결 시험: `--token`에 16진수 32자를 주고 앱 토큰을 비운 채 `pair` → 다음 폴링에 `[fake] 허브 연결: … 토큰을 건넴`
- `err scd41` 뒤 앱의 '센서 상태'가 바로 "scd41: 오류"로 바뀌면 push 경로가 동작하는 것

## 9. 지우기

앱에서 기기를 삭제하면 드라이버가 `DELETE /api/subscribe`로 등록을 해제함.

드라이버 제거:
```powershell
smartthings edge:drivers:uninstall
```

## 각주

[^venv]: `lupa` 버전은 `edge-driver/tests/requirements.txt`에 고정, Lua 5.3 내장. `.venv`는 git·드라이버 패키지에 들어가지 않음.
[^tests62]: 옛 기록: `합계: 통과 62, 실패 0`.
[^403]: 2026-12-03 noxIndex에서 겪음, 재시도로 해결.
[^xxxx]: xxxx = 장비 ID, MAC 끝 4자리. 측정기 화면·AP 이름 `AQMON-XXXX`와 같음.
[^token-none]: 둘 다 없으면 폴링만 되고 이벤트 즉시 전달 (구독)·허브 시각 전달은 안 됨. 평문 HTTP로 오가므로 위 '보안 주의' 참고.
[^ntp]: 측정기는 인터넷 NTP를 쓰지 않음.
[^ip-recover]: 검색 직후 드라이버가 재시작돼 첫 IP를 잃어도 init·폴링 때 DNI의 장비 ID로 mDNS에서 다시 찾아 저장함.
[^no-ip]: 기기 IP preference가 비었고 mDNS로도 못 찾은 경우. 폴링마다 다시 찾으므로 장비가 보이면 저절로 온라인. 급하면 설정에서 **기기 IP** 입력.
[^reuseaddr]: 예전 드라이버는 `setoption("reuseaddr")`를 허브가 거부해 서버가 안 떠 구독·허브 시각이 한 번도 안 갔음 (2026-12-03 수정).
