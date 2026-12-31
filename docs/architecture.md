# 구조 그림과 설명

> **어느 안**: 전원·배선·케이스 절은 수작업 안 (v2), 소프트웨어 절은 두 안 공통. [두 안 비교](../README.md#두-안-한눈에)

README에 있던 그림과 상세 설명을 옮긴 문서 (2026-12-21, 사용자 "README.md 파일이 좀 길던데, 핵심만 간결하게, 개조식으로 구조화해서 작성해줄 수 있어?").

- 기준은 [docs/spec/](spec/README.md): 핀 배정 [DES-HW-03](spec/design.md#des-hw-03-핀-배정-nodemcu-32s--구현), HTTP API [DES-NET-03](spec/design.md#des-net-03-http-api--구현--스키마-단일-기준), 전원 DES-PWR-01~04
- 여기 값이 spec과 다르면 spec이 맞음

## 전원·전장 아키텍처

USB 5V 하나로 받아 MCU 레일(보드 LDO)과 센서 레일(AMS1117)을 나눠 씀.

### 전원 트리

> 수작업 안 (v2)

```mermaid
flowchart LR
    USB["5V 2A 충전기"] --> ESP["NodeMCU-32S 보드 USB-C 포트"]
    ESP --> LDO["보드 LDO 3.3V"]
    LDO --> MR["MCU 3.3V 레일<br/>ESP32"]
    ESP -- "보드 5V/VIN 핀 (출력)" --> V5["레인 5V 단<br/>1000µF"]
    V5 --> AMS["AMS1117-3.3 모듈<br/>레인 3.3V 단 1000µF"]
    AMS --> SR["센서 3.3V 레일<br/>SEN68 · SCD41 · SHT45"]
    V5 --> ZE["ZE07-CO 5V"]
    ESP -- "보드 5V 핀에서 직접" --> TFT["TFT 모듈 VCC 5V<br/>모듈 자체 3.3V 레귤레이터 (J1 열림)"]
```

레일 분리:

- **센서 레일(AMS1117)과 MCU 레일(보드 LDO)을 분리**함
- 목적: Wi-Fi 송신·백라이트의 전류 변동이 센서 측정에 영향을 주지 않게
- GND만 공통

센서 레일 레귤레이터:

- **AMS1117-3.3 모듈** (DEC-PWR-06)[^ams-change]
- 최대 800mA
- 핀: GND·OUT·VIN (2.54mm)
- 앵글 핀헤더 그대로 모듈을 세워 전원 레인에 꽂음 (2026-12-05)
- 레인 3.3V 단에 **1000µF 일반 전해**로 발진 방지[^ams-cap]
- 3.3V 잡음 실측에서 문제가 보이면 10µF 탄탈 추가
- 평균 발열 약 0.14W → 방열판 불필요

레인:

- 눕힌 6핀 암 핀헤더 5단 + 세운 PCB 띠 한 덩어리
- 단 순서 (아래부터): GND·3.3V·5V·SCL·SDA
- 배선도: [docs/draft/v3/fold-panel-wiring.svg](draft/v3/fold-panel-wiring.svg)
- TFT 모듈: 레인을 안 거치고 NodeMCU 5V·GND 핀에 직접 납땜, 모듈의 3.3V 레귤레이터 사용. 레인 칸 4는 빔 (DEC-PWR-07)
- 전해 캡: 1000µF 2개 (5V 단·3.3V 단), 레인 띠 뒤에만 (DEC-PWR-05)
- 100nF 세라믹: ADC 2곳(IO34·IO35)만, 레인·ZE07·센서는 생략 (2026-12-05)

전류·급전:

- 5V 평균 약 0.15~0.27A, 순간 최대 약 0.72A (실측 필요)
- 어댑터: 5V 2A 권장
- 시험 단계: **보드 USB-C 포트 하나로 전부 급전** (SS34·AO3400 안 씀)
- 케이스: USB-C 앵글 플러그를 왼쪽 옆벽 구멍으로 꽂음 ([케이스](#케이스-포맥스-cnc-폴드-판-초안-5))
- 별도 USB-C 전원 입력(브레이크아웃)은 쓰지 않음 (DEC-PWR-08, 2026-12-05)
- 실측 필요: 보드 USB → 5V 핀 경로의 다이오드·전압 강하, 보드 LDO

TFT 백라이트 (DES-HW-05, 실측 필요):

| LED 핀 전류 | 연결 |
|---|---|
| 약 10mA 이하 | GPIO 32 (NodeMCU-32S) PWM에 바로 연결 |
| 그보다 큼 | MCU 3.3V에 고정, `AQ_BACKLIGHT_PWM=0`으로 빌드 |


### 본 보드 배선 (NodeMCU-32S)

> 수작업 안 (v2)

ESP-32S + TFT + SCD41 + SHT45 + SEN68 + ZE07-CO.

**본 구성 (케이스에 넣는 배선)**: USB-C → 보드 5V 핀 → 5V 레인 → AMS1117 센서 3.3V 레일, ZE07은 5V 레인, TFT VCC는 보드 5V 핀 직접 (DEC-PWR-07), 1000µF ×2, 전압 분압 GPIO 34·35 (DES-PWR-01~03).

![전체 배선도 (본 구성, NodeMCU-32S)](wiring-fritzing.svg)

- 다시 그리기: `python docs/gen_wiring_full.py` (2026-12-12 NodeMCU-32S로 새로 그림)
- 판 위 실제 배치·레인 칸: [Z접기 판 배선 그림](draft/v3/fold-panel-wiring.svg), 선 길이·색: [배선 하네스](wiring-harness.md)

**브레드보드 시험 (bring-up)**: 센서도 보드 3.3V에서 받는 간단한 구성.

![NodeMCU-32S bring-up 배선도](wiring-nodemcu32s.svg)

- 2026-12-04부터 본 MCU 보드 (DEC-HW-14)[^nodemcu-history]
- 클래식 ESP32, 4MB, PSRAM 없음, USB-C 커넥터 변형
- 보드 크기는 실측 필요
- 핀: `firmware/include/pins_nodemcu32s.h` (I2C 21·22, SPI 18·23·19 등)
- bring-up 그림은 AMS1117 모듈 없이 센서도 보드 3.3V에서 받음 (본 구성과 다름)
- 화면 색은 256색으로 줄어듦

업로드 순서:

1. `pio run -e esp32_i2cscan -t upload`
2. `esp32_tfttest`
3. `esp32`

- 자동 업로드가 안 되면: BOOT를 누른 채 EN을 눌렀다 뗌 → esptool `--before no_reset`

OTA (리팩토링 4단계, 2026-12-04부터 켜짐):

- 파티션을 바꾼 **첫 업로드는 USB로 4개 이미지 전부**[^first-upload]
- 이후: `AQ_OTA_TOKEN=<토큰>` 환경변수를 두고 `pio run -e esp32_ota -t upload`
- 자세한 방법 (처음 보는 사람용 안내서, PowerShell 기준): [docs/firmware-upload.md](firmware-upload.md)

### 케이스 (포맥스 CNC, 폴드 판 초안 5)

> 수작업 안 (v2)

포맥스 3T 판 세 장을 Z자로 접어 포맥스 케이스에 위에서 밀어 넣는 구조 (DEC-HW-13, DES-HW-01). 제작 순서는 [build-manual](build-manual.md).

- **v3 = 지금 도면** ([docs/draft/v3/](draft/v3/)): TFT 전원 보드 핀 직접, ZE07 3 올림, SEN6x 보드를 SEN68 옆면에 세움
- **v2 = 가공 주문 도면** ([docs/draft/v2/](draft/v2/), 2026-12-14 주문 d9d49f7, 동결): 시험 조각 실측으로 가공 보정 (2026-12-12)
- 판 모양은 판3 가스 개구부 (v3가 3 위)와 뚜껑 터치펜 구멍 (v3만, Ø3.6, DEC-HW-29)이 다름 (~~판3 가스 개구부만 다름~~). 이미 가공한 v2 판3은 위로 3 넓힘 (12 × 15), v2 뚜껑은 1:1 본을 대고 손으로 뚫음

![Z접기 판 펼친 평면도](draft/v3/fold-panel-top.svg)

![Z접기 판 배선 그림 (Fritzing 스타일, 같은 좌표)](draft/v3/fold-panel-wiring.svg)

![케이스 배치 한눈에 보기 (바깥 크기·정면·옆 단면·평면·깊이 쌓기·부품 위치·공기 흐름, gen_case_layout.py)](case-layout.svg)

![케이스 끼움 (부품 뺌)](draft/v3/case-fold-assembly.svg)

![포맥스 한 장 200 × 300 배치 (가공 주문 도면 v2)](draft/v2/case-sheet-layout.svg)

![케이스 제작 그림 (바깥 6면·아이소메트릭·뚜껑 뗀 조립 상태, 설명 docs/case-views.md)](draft/v3/case-views.svg)

![케이스 등각도 (총조립 · 끼움 부품)](draft/v3/case-isometric.svg)

크기[^case-old] (폭 × 높이 × 깊이, 2026-12-12 생성기 값):

| 항목 | 값 |
|---|---|
| 안쪽 | 51 × 86 × 59.6 mm (~~57.5~~) |
| 바깥 | 57 × 100 × 62.6 mm (~~55 × 97 × 59.5~~) |
| 높이 나눔 | 몸통 92 + 스탠드 (옛 발) 8[^stand8] |

구조:

용어는 [용어집](spec/glossary.md) (2026-12-12, 옛 이름 병기).

- Z접기 판 3장 = 패널 어셈블리 (옛 판 묶음). tesa 천 테이프 힌지 (옛 경첩, 힌지마다 위·아래, 판 옆면 0.5 릴리프)로 이어 접음
- 판 걸림 탭 (옛 귀, 길이 10)을 옆벽 위 노치에 걸고 뚜껑이 걸림 탭을 누름
- 판 아래 탭 (옛 혀)을 바닥 슬롯에 끼워 좌우를 잡음. 판1+판2 위는 TFT 점퍼 자리 컷아웃 (옛 따냄)이라 위 탭 없음 (DEC-HW-23)
- 판 ↔ 옆벽 클리어런스 0, 홈은 공구 한 번 폭에 마찰 끼움 (가공 보정 DEC-HW-21, [제작 규칙](spec/fabrication.md))
- 뒷벽 없음: 판 3이 장치 뒷면이라 센서 개구부 (옛 창)가 바로 바깥을 봄. 옆벽·바닥·뚜껑이 판 3 뒤로 3.5 연장 (빠짐 방지)
- 스탠드: 앞벽·옆벽을 바닥 아래로 8 연장, 앞벽 가운데 사다리꼴 컷아웃 (바닥 통기구 공기 입구)
- 케이스 판끼리는 핑거 조인트
- 뚜껑·바닥 통기구 두 줄 × 7개 (2.7 × 15 · 2.7 × 7.6) (~~11개 × 2, 2 × 15~~)

판별 부품:

| 판 | 부품 |
|---|---|
| 판 1 (부품 → 앞) | NodeMCU-32S 가로 (USB-C는 왼쪽 옆벽, 안테나는 오른쪽 끝), 1000µF ×2, 레인 5단, AMS1117 (세움), 분압 2조 |
| 판 2 (부품 → 뒤) | ZE07-CO (3 올림, 아랫면 쇠 막대 2개로 판2에서 3.45 뜸, 6번 핀만 제거[^ze-v3]), SCD41 세로 (포맥스 받침 위) |
| 판 3 (= 뒷면, 부품 → 앞) | SEN68, SHT45, SEN6x 보드 (SEN68 옆면에 세움, DEC-HW-27, ~~SHT45 위 스택~~) |
| TFT 지지판 (옛 받침판) | 감압식 터치를 누를 때 휘지 않게 TFT 뒤 SD 슬롯을 받침, 걸림 탭을 옆벽 위 끝에 걸쳐 앞으로 당긴 뒤 내려 끼움[^tft-plate] |

- 전원·업로드 플러그: 왼쪽 옆벽 USB-C 구멍 12.8 × 6.9 (플러그 몸통 가정, 자를 선 12.9 × 7.0)
- BOOT/EN 구멍 없음: 판을 빼서 누름
- 앞벽은 TFT 개구부만 (= 화면 유리 60.5 × 43 + 0.2/쪽, 유리 앞면이 앞벽과 평평, 네 모서리는 칼로 직각). TFT는 유리 밖 PCB 양 끝 띠를 앞벽 안쪽에 양면 테이프 1T (볼트 없음)
- 조립 순서 (DEC-HW-15, DES-HW-15): 상자 (앞벽·옆벽·바닥 접착) → TFT (유리를 앞벽 개구부에, 테이프) → TFT 지지판 (걸침 → 앞으로 → 내림) → 패널 어셈블리 → TFT 점퍼 (듀폰, 위에서 꽂음, DEC-HW-23) → 뚜껑. 끼움 부품은 접착하지 않아 거꾸로 빼서 수리
- 세부 치수·미결 값: [design.md DES-HW-01](spec/design.md)

한 장 배치도 (1:1 mm, 가공 주문 도면 v2):

| 항목 | 값 |
|---|---|
| 재료 | 포맥스 3T 한 장 (200 × 300) |
| 판 | 9장[^panels] + 판1 격벽 2 (여분 1) + TFT 지지판 보강판 (옛 덧판) 4 + SCD41 받침 조각 13 + 테이프 힌지 지그 4 = 32조각 (업체가 자투리를 안 줘서 모두 배치, 원판 끝까지 296) |
| 배치 | 판2 180° 반전, 조각 끌어올림, 조각을 원판 끝까지 배치 (길이 296, ~~작은 조각은 큰 판 길이 안에만~~) (DES-HW-14) |
| 간격 | 3.5 (실제 공구 Ø3.0 + 여유 0.5, 가장자리도, 2026-12-13, ~~2.7 = 엔드밀 명목~~) |
| 사용률 | 66% (d9d49f7, ~~68% 3df69bc~~, ~~63% a663856~~)[^sheet-old] |
| DXF | [case-sheet-layout.dxf](draft/v2/case-sheet-layout.dxf) (R12, 한글 ANSI_949) + [미리보기](draft/v2/case-sheet-layout-preview.png). 검토용 가공 보정 표시 (업체에 안 보냄): [case-sheet-compensation.svg](draft/v2/case-sheet-compensation.svg) |

다음 단계:

1. ~~시험 조각으로 클리어런스 확정~~ (2026-12-12 끝, 가공 보정 규칙)
2. ~~점퍼 B안 나머지 (판1 배치·격벽·ZE07 내림) 반영 → 3D 검증~~ (끝, 3D 모델 `docs/cad/`)
3. ~~v2 본 가공 주문~~ (2026-12-14 주문, d9d49f7, 32조각)
4. v2를 받으면 조립하고 Ø2 시험 구멍 실측 (실제 공구 지름 확인). 판3 가스 개구부는 위로 3 넓힘 (v3 자리)
5. 남은 가정 실측 (레인 기판·USB-C 플러그·SEN68 커넥터 등) → `docs/gen_fold_case_draft.py` 상수 고쳐 다시 그림

이전 초안 (옛 ESP32-S3, 3D 프린트 기준, 기록용, 2026-12-12 `docs/old/case-layout/`로 옮김, 그림 위 "이전 초안" 띠):

| 초안 | 그림 | 특징 |
|---|---|---|
| 5 | [docs/old/case-layout/case-layout-v5.svg](old/case-layout/case-layout-v5.svg) | TFT 앞뚜껑 + 3면 Z접기 (판 구성은 지금도 같음) |
| 4 | [docs/old/case-layout/case-layout-v4.svg](old/case-layout/case-layout-v4.svg) | 세로, L자 레인 기판 |
| 3 | [docs/old/case-layout/case-layout.svg](old/case-layout/case-layout.svg) | 가로 |

### 지난 배선도 (이전 버전, 기록용)

본 보드를 정하기 전 그림. 2026-12-12 `docs/old/wiring/`으로 백업하고 그림 위에 "이전 버전 — 현재 기준 아님" 띠를 넣음. 지금 배선은 [본 보드 배선](#본-보드-배선-nodemcu-32s).

| 그림 | 보드 | 내용 |
|---|---|---|
| [wiring-fritzing-esp32s3.svg](old/wiring/wiring-fritzing-esp32s3.svg) | 옛 ESP32-S3 | 전체 배선 (전원 구성은 지금과 같고 GPIO·캡 값이 옛것) |
| [wiring-bringup-esp32s3.svg](old/wiring/wiring-bringup-esp32s3.svg) | 옛 ESP32-S3 | USB 전원만 시험 (`env:tfttest`) |
| [wiring-nodemcu-esp8266.svg](old/wiring/wiring-nodemcu-esp8266.svg) | NodeMCU v3 (ESP8266) | ESP32 보드 오기 전 시험 (`env:nodemcu`) |

- 다시 그리기: `python docs/old/wiring/gen_wiring_*.py`



## 소프트웨어 아키텍처

측정기 펌웨어가 HTTP API를 열고, 허브의 Edge 드라이버가 30초마다 읽고 센서 오류는 즉시 푸시받음.

### 시스템 전체

```mermaid
flowchart LR
    subgraph DEV["측정기 (ESP32 NodeMCU-32S)"]
        HW["센서 (SEN68 · SCD41 · SHT45 · ZE07)<br/>터치"] --> FW["펌웨어"]
        FW --> TFT["TFT 화면"]
    end
    subgraph HUB["SmartThings Hub v3 (LAN)"]
        DRV["Edge 드라이버 (Lua)"]
    end
    FW -- "mDNS _aqmon._tcp" --> DRV
    DRV -- "GET /api/status (30초)" --> FW
    FW -- "POST /push (센서 오류)" --> DRV
    DRV -- "capability 이벤트" --> APP["SmartThings 앱<br/>자동화"]
```

### 펌웨어 모듈 구조

`lib/`는 하드웨어 무관 로직 (native 테스트), `src/`는 하드웨어 어댑터 — 모듈 표는 [design.md DES-SYS-02](spec/design.md#des-sys-02-펌웨어-모듈-구성--구현).

```mermaid
flowchart TB
    subgraph SENS["lib/sensors · lib/ze07"]
        HUB["SensorHub<br/>상태 Missing·Warmup·Ok·Error<br/>3번 실패 → 9펄스 복구"]
        SEN68["SEN68 1초 · 온도 오프셋"]
        SCD41["SCD41 저전력 30초 · 고도 · ASC · FRC"]
        SHT45["SHT45 2초"]
        ZE07["ZE07 UART 1초 · 체크섬 · 재동기화"]
    end
    subgraph PWR["lib/power_monitor · src/power"]
        VOLT["전압 ADC GPIO 34·35<br/>1초 평균 · 최저/최고 · 경고"]
    end
    subgraph DATA["lib/history · lib/settings · lib/secure_store · src/storage"]
        HIST[("그래프 기록<br/>10분 RAM · 1시간/24시간 LittleFS")]
        SET[("설정 NVS<br/>TLV·CRC · 비밀값 AES-GCM")]
    end
    subgraph UI["lib/ui · lib/touch · src/display"]
        SCREEN["화면 (LovyanGFX)<br/>메인 2열 5행 · 그래프 · 메뉴"]
        MENU["메뉴 상태 머신 · 경고 판정"]
        TOUCH["터치 제스처 (XPT2046)<br/>탭 · 스와이프 · 끌기 · 2초 누름"]
    end
    subgraph NET["lib/api · lib/net_logic · src/net"]
        WIFI["Wi-Fi<br/>설정 모드 AP → STA"]
        MDNS["mDNS aqmon-xxxx.local"]
        API["HTTP API · 토큰 인증"]
        PUSH["이벤트 푸시 sensor_error/ok"]
        CLOCK["허브 시각 (subscribe time)"]
        OTA["OTA (비밀번호 = 토큰)"]
    end

    SENS --> HIST
    SENS --> SCREEN
    SENS --> API
    HUB --> PUSH
    VOLT --> SCREEN
    VOLT --> API
    TOUCH --> MENU --> SCREEN
    MENU --> SET
    API --> SET
    SET --> SENS
    API --> CLOCK --> HIST
    WIFI --> MDNS
    WIFI --> API
```

- 위 모듈을 잇는 층은 `src/app/` (2027-01-01 리팩토링 2단계, DEC-SYS-06): `snapshot_ctl` (센서 → 스냅샷·그래프 기록), `screen_ctl` (화면·백라이트·OTA 상자), `input_ctl` (터치·BOOT·시리얼 명령), `action_ctl` (메뉴 동작·재부팅·초기화·I2C 스캔), `clock_save_ctl` (마지막 시각), `parts` (main이 만든 객체 묶음) 등. `main.cpp`는 만들기·`setup`·`loop` 순서만
  - 큰 파일은 주제별로 나눔 (2027-01-01 리팩토링 3단계): `lib/api` (`api`·`api_build`·`api_pages`·`api_parse`), `lib/net_logic` (`_wifi`·`_hub`·`_clock`·`_web`·`_send`), `src/net` (`net_wifi`·`net_web`·`net_ota`·`net_clock`), `lib/ui` 메뉴 (`menu`·`menu_graph`·`menu_sensors`·`menu_adjust`·`menu_system`), `lib/sensors/sensor_hub_i2c`, `lib/evlog/evlog_query`. 500줄 넘는 파일 0, 100줄 넘는 함수 0
  - 의존 방향: `main` → `app` → `display`·`net`·`sensors`·`storage` → `lib` ([refactoring-plan.md](refactoring-plan.md) R7)
- 전압 ADC 핀은 NodeMCU-32S 기준[^adc-old]

실행 구조 (`main.cpp`의 `loop`가 차례로 부름, 일은 `src/app/` 모듈):

| 순서 | 작업 | 주기·조건 |
|---|---|---|
| 1 | 센서 상태 머신 | 막지 않음 |
| 2 | 터치 | 10ms, T_IRQ가 HIGH면 SPI를 읽지 않음 |
| 3 | 화면 갱신 | 1초 |
| 4 | HTTP 서버 | |
| 5 | 푸시 | |

- 워치독 5초

### 화면·터치 상태 머신

화면은 첫 터치로 켜지고 유지 시간 뒤 꺼짐 — 자세한 규칙은 [UI_DESIGN.md](../UI_DESIGN.md) §5.

```mermaid
stateDiagram-v2
    [*] --> Off
    Off --> On: 첫 터치 (화면만 켬, 손을 뗄 때까지 메뉴에 안 넘김)
    On --> Off: 유지 시간(기본 30초) 동안 터치 없음 (상시 켜기 아닐 때)
    On --> On: 터치 → 타이머 연장

    state On {
        [*] --> Main
        Main --> Graph: 타일 탭
        Graph --> Graph: 가로로 끌기 (시간 이동) / 위아래 스와이프 (다음·이전 항목)
        Graph --> Main: < 뒤로
        Main --> Menu: 상태바 시계 탭
        Main --> Sub: 상태바 Wi-Fi·허브 아이콘 탭 (Wi-Fi 연결 · 허브 연결)
        Menu --> Main: < 메인
        Menu --> Sub: 줄 탭 (Wi-Fi 연결 · 허브 연결 · 화면 · 메인 화면 구성 · 터치 보정 · 센서 값 · 경고 기준 · 설치 고도 · 온습도 출처 · I2C ID 스캔 · 센서 기능 · 기기 정보 · 글자 크기 보기 · 재부팅)
        Sub --> Menu: < 메뉴
        Menu --> Co2Set: CO2 보정 (−/+ 로 ppm)
        Co2Set --> Co2Confirm: [다음]
        Co2Confirm --> Menu: [취소] 탭 / [실행] 2초 누름
    }
```

- 화면 방향: 케이스에 180° 돌려 달고 펌웨어가 180° 회전 (`AQ_TFT_ROTATION`, 기본 2)
- 되돌리기 어려운 동작은 버튼 2초 누름으로만 실행, 탭으로는 안 됨[^hold]
- 화면이 꺼지면 메인으로 돌아가고 편집 중이던 값은 버림

### 허브 연동 시퀀스

mDNS로 찾고, subscribe로 허브 주소·시각을 넘긴 뒤 30초 폴링 + 오류 푸시.

```mermaid
sequenceDiagram
    autonumber
    participant ESP as ESP32 NodeMCU-32S (aqmon-xxxx.local)
    participant DRV as Edge 드라이버 (허브 v3)
    participant APP as SmartThings 앱

    Note over DRV: 기기 검색
    DRV->>ESP: mDNS 질의 _aqmon._tcp
    ESP-->>DRV: IP · 포트 (실패 시 preference IP 사용)
    DRV->>DRV: cosock TCP 서버 열기 (이벤트 수신용)
    DRV->>ESP: POST /api/subscribe {host, port, time} + X-Auth-Token
    ESP-->>DRV: 200 (NVS 저장, 허브 시각으로 시계 맞춤)

    loop 30초마다
        DRV->>ESP: GET /api/status
        ESP-->>DRV: JSON (pm25, co2_ppm, co_ppm, ...)
        DRV->>APP: capability 이벤트 (fineDustSensor, carbonDioxideMeasurement, ...)
        Note over ESP: 마지막 폴링 시각 → 상태바 집 아이콘 초록
    end

    Note over ESP: 센서 오류 (또는 복구)
    ESP->>DRV: POST /push {"event":"sensor_error","value":"scd41"}
    DRV->>ESP: GET /api/status (즉시)
    DRV->>APP: 센서 상태 · 값 갱신
    Note over ESP,DRV: 푸시 실패 시 1회 재시도, 이후 다음 폴링이 보정
```

### Edge 드라이버 구조

검색·폴링·push 서버가 값을 표준 capability와 커스텀 capability로 나눠 보냄.

```mermaid
flowchart LR
    subgraph DRIVER["edge-driver/"]
        DISC["discovery<br/>mDNS + 수동 IP"]
        POLL["poller<br/>30초 (preference)"]
        SRV["push 서버<br/>cosock TCP"]
        MAP["capability 매핑<br/>단위 변환 (HCHO ppb → ppm)"]
        CUST["커스텀 capability<br/>VOC 지수 · NOx 지수 · 센서 상태"]
        PREF["preferences<br/>IP · 폴링 주기 · API 토큰"]
    end
    DISC --> POLL
    PREF --> POLL
    PREF --> SRV
    POLL --> MAP
    SRV --> MAP
    MAP --> CAPS["표준 capability<br/>veryFineDust · fineDust · dust<br/>carbonDioxide · carbonMonoxide<br/>formaldehyde · temperature · humidity"]
    MAP --> CUST
```

- 파일 (2027-01-01 정리): `src/init.lua`는 조립만 (99줄). `src/aq/` `discovery`·`poll` (폴링·장비 확인·push 처리)·`subscription` (구독·push 서버)·`pairing` (허브 연결)·`store` (필드·주소·토큰)·`emit` (값 보내기·숨기기)·`convert`·`refresh`·`presence`·`client`·`httpwire`·`push_server`·`custom`. 시험 `tests/lua/test_driver_{discovery,pair,poll,subscribe,values}.lua`



## 저장소 구조

펌웨어(`firmware/`), Edge 드라이버(`edge-driver/`), 문서(`docs/`) 세 덩어리.

```
airqualitymonitor/
├── CLAUDE.md          # 작업 지침 (로컬 전용, git 제외)
├── README.md          # 입구 문서 (요약)
├── UI_DESIGN.md       # 화면 설계 (그림 docs/ui/*.png, 시뮬레이터 docs/ui/simulator.html)
├── firmware/          # PlatformIO 프로젝트 (env 7개: esp32·esp32_ota = 제품, esp32_i2cscan·esp32_tfttest·esp32_sensortest, native·render. 옛 보드 빌드는 2027-01-01 삭제)
│   ├── include/pins_nodemcu32s.h  # 본 보드 핀 (board.h = 기능 플래그·직결 스위치 AQ_ST_DIRECT, pins.h가 표를 고름. 옛 S3·ESP8266 표는 삭제)
│   ├── lib/           # 하드웨어 무관 로직: api, bridge, history, i2c_check, net_logic, power_monitor,
│   │                  #   secure_store, sensirion_data, sensors, settings, touch, ui, util, ze07
│   ├── src/           # main.cpp (조립만), app/ (화면·입력·동작·스냅샷 등), display/, net/, sensors/, st/ (직결), storage/, power/, bringup/ (시험 펌웨어)
│   └── test/          # test_<모듈>/ — pio test -e native
├── edge-driver/       # SmartThings Edge 드라이버 (Lua): src/, capabilities/, profiles/, tests/, tools/
└── docs/
    ├── spec/          # 요구사항·설계·결정·추적표 (기준)
    ├── architecture.md  # 이 문서: 전원·배선·케이스·소프트웨어 구조 그림 (README에서 옮김)
    ├── sensors.md     # 센서 4종 연결·동작·보정·한계
    ├── datasheets/    # 데이터시트 목록 (PDF는 git에 넣지 않음)
    ├── cost.md        # 1대분 금액: 수작업 안 (v2) / PCB 보드 안
    ├── inventory/     # 부품 재고관리 페이지 (두 안의 BOM과 보유 수량)
    ├── project-log.md # 부품·구매·진행 이력
    ├── build-manual.md, wiring-harness.md  # v2 제작 매뉴얼·선 목록
    ├── pcb/           # PCB 보드 안 개념 설계
    ├── edge/          # capability 단위, 설치 방법
    ├── ui/            # 화면 그림, 시뮬레이터
    ├── wiring-*.svg   # 배선도: fritzing = 본 구성 전체 (gen_wiring_full.py) · nodemcu32s = bring-up. 옛 S3·ESP8266 그림은 old/wiring/
    ├── draft/         # 케이스 도면 출력 (폴드 판 초안 5, 포맥스 3T, NodeMCU-32S, v3/ = 현재 · v2/ = 가공 주문본 (동결) · v1/ = 보정 전): fold-panel-top·fold-panel-wiring·case-fold-assembly·case-sheet-layout(.svg/.dxf) ← gen_fold_case_draft.py, fit-coupon(.svg/.dxf) ← gen_fit_coupon.py, case-isometric.svg ← gen_case_isometric, case-views.svg ← gen_case_views.py. DWG는 ODA File Converter가 있을 때만
    ├── case-layout.svg  # 케이스 배치 한눈에 보기 (폴드 v2, gen_case_layout.py)
    └── old/case-layout/  # 이전 케이스 초안 3~5 (옛 S3, gen_case_layout*.py, 현재 기준 아님)
```

## 각주

[^ams-change]: 2026-12-03 LM1117 TO-220 → AMS1117-3.3 모듈로 변경.
[^ams-cap]: 모듈에는 세라믹 캡만 있음. 세라믹만이면 ESR이 너무 낮아 발진할 수 있음.
[^nodemcu-history]: 처음엔 S3를 구하기 전 임시 시험 보드였음 (DEC-HW-12).
[^first-upload]: 설정은 유지, 그래프 기록은 지워짐.
[^case-old]: 옛 값 → 새 값 (2026-12-05, DES-HW-01). 폴드 판 초안 4 (2026-12-04): 판 1 왼쪽 아래에 보드를 세로로 붙이고 USB-C는 바닥 쪽, 그림의 보드 크기 약 26 × 52, USB-C 앵글 플러그를 바닥 구멍(약 13 × 8)으로 꽂고 케이블은 바닥 아래 양 다리 사이로 뺌, TFT는 판을 넣은 뒤 케이스 앞면에 볼트로 닮, 바깥 약 54 × 90 × 48.1 mm, 다리 포함 높이 약 105 mm. 당시 예정(보드 실측 후 판 1에 가로로 눕힘, 케이스 안쪽 폭 = 보드 길이 + 1 mm, USB-C는 옆벽 쪽 구멍, 다리 다시 검토)은 초안 5에서 반영. 2026-12-05 레인 5단으로 판 1 앞 공간이 늘어 깊이가 커짐.
[^stand8]: 2026-12-12 사용자 "높이 를 99가 아닌 100으로" → 스탠드 7 → 8 (옛 바깥 57 × 99 × 62.6). 높이 100은 보기 좋게 고른 설계 값 (DES-HW-11, 요구사항 상한 아님).
[^tft-plate]: 포맥스 3T. 양 옆벽 노치에 걸림 탭으로 위, 바닥 슬롯에 탭으로 아래를 잡음. 핀헤더 홈이 위로 열림 (깊이 18.5): TFT를 앞벽에 붙인 뒤 지지판을 핀 끝 뒤에서 걸림 탭을 옆벽 위 끝에 걸침 → 앞으로 당김 → 10 내림 (2026-12-12, ~~위에서 수직으로~~: 내려오며 핀과 부딪힘). ~~TFT는 M3 볼트 4 + 받침판 황동 인서트 (스페이서), 받침판째 밀어 넣음~~. 핀헤더 방향은 생성기 상수 `TFT_HEADER_UP`.
[^panels]: 앞벽·옆벽 ×2·바닥·뚜껑, Z판 ×3, TFT 지지판 (옛 받침판).
[^ze-v3]: 막대 자리·누르는 법은 [design.md DES-HW-01](spec/design.md) 판 2, 실물 실측 전.
[^sheet-old]: 옛 값 → 새 값: 2T 약 58% → 60% (2026-12-05), 3T 64% (2026-12-09, 덧판 4), e954ac1 64% (28조각), v2 70% (2026-12-12, 덧판 8·받침 16) → 67% (깊이 줄고 받침 19) → 67% (받침판 홈 깊게, 덧판 4·받침 22). → 64% (판2 반전·조각 끌어올림, 보강판 4·받침 15 = 28조각, 2026-12-12 dad5157·e954ac1).
[^adc-old]: 옛 값 GPIO 4·5 (옛 ESP32-S3) → GPIO 34·35 (NodeMCU-32S, DEC-HW-14).
[^hold]: CO2 보정 실행, Wi-Fi 설정 모드, API 토큰 재생성·허브 연결.
