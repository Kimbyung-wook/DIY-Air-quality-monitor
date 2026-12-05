# DIY 정밀 공기질 측정기 (ESP32 NodeMCU-32S + SmartThings Edge)

CO, CO2, PM1/2.5/4/10, VOC·NOx 지수, HCHO, 온습도를 측정하는 DIY 측정기입니다. ESPHome 없이 ESP32 자체 펌웨어(PlatformIO + Arduino)로 만들고, 자체 **SmartThings Edge 드라이버**로 허브 v3에 연동합니다. 클라우드 없이 집 안 LAN에서만 동작합니다.

- MCU 보드: **NodeMCU-32S** (클래식 ESP32, 4MB 플래시, PSRAM 없음, USB-C 변형). 2026-12-04에 ESP32-S3-DevKitC-1-N8R8에서 바꿈 (DEC-HW-14). 2026-12-04 리팩토링 4단계부터 파티션 app 1.75MB × 2 + LittleFS 384KB로 OTA가 켜져 있고(DEC-NET-07, 올리는 법 [docs/firmware-upload.md](docs/firmware-upload.md)) 화면 색은 256색입니다
- 전원: USB 5V 유선 전원만 (5V 2A 충전기 권장, 시험 단계는 보드 USB-C 포트로 급전). 배터리·충전·승압 회로는 2026-12-02 제외
- 화면: 2.4" 240×320 SPI TFT (터치 포함, 기본 ILI9341 + XPT2046). 터치로 조작 (PIR·조도·엔코더·배터리는 2026-12-02 제외). 케이스에는 180° 돌려 달고 펌웨어가 화면을 180° 회전 (`AQ_TFT_ROTATION`, 기본 2)
- 연동: mDNS로 자동 검색, 30초 폴링, 센서 오류는 허브로 즉시 푸시

> 요구사항·설계·결정의 기준 문서는 [docs/spec/](docs/spec/README.md)입니다 (요구사항 REQ, 설계 DES: 핀 배정·전류 분석·API 스키마, 결정 DEC, 추적표). 화면 설계는 [UI_DESIGN.md](UI_DESIGN.md), 센서 정리는 [docs/sensors.md](docs/sensors.md), 부품·구매 이력은 [docs/project-log.md](docs/project-log.md). 이 README는 요약과 그림입니다.

---

## 측정 항목과 센서

| 측정 | 센서 | 방식 | 인터페이스 |
|---|---|---|---|
| PM1/2.5/4/10, VOC 지수, NOx 지수, HCHO | Sensirion **SEN68** | 광학 / MOX / 전기화학 | I2C 0x6B |
| CO2 | Sensirion **SCD41** | 광음향 NDIR | I2C 0x62 |
| 온도·습도 | Sensirion **SHT45** | 디지털 | I2C 0x44 |
| CO | Winsen **ZE07-CO** | 전기화학 | UART 9600 (수신 전용) |
| ~~조도~~ (제외) | VEML7700 | 포토다이오드 | I2C 0x10 |
| ~~사람 감지~~ (제외) | AM312 | PIR | GPIO |
| ~~배터리~~ (제외) | MAX17048 | 연료게이지 | I2C 0x36 |

> ⚠️ 이 장치는 **CO 경보기를 대체하지 않습니다.** 가스기기를 쓰는 곳에는 인증된 CO 경보기를 따로 설치하세요. TVOC는 농도가 아니라 상대 지수입니다.
>
> 🔒 HTTP API와 OTA는 TLS 없이 평문 HTTP입니다. API 토큰(= OTA 비밀번호)이 같은 LAN 안에서 그대로 오가므로 신뢰할 수 있는 집 안 LAN에서만 쓰세요 (REQ-SEC-10). OTA 업로드도 같은 LAN 안에서만 하세요.

---

## 전원·전장 아키텍처

### 전체 배선도 (Fritzing 스타일)

![전원·전장 배선도](docs/wiring-fritzing.svg)

현재 설계 (USB 5V 유선, 2026-12-03): 보드 USB → 보드 5V 핀 → 레인 5V → AMS1117-3.3 모듈 센서 레일, ZE07-CO는 5V에서 직접, TXD만 연결 (RXD 미연결, DEC-HW-09). 5V·센서 3.3V는 100kΩ/100kΩ 분압으로 잽니다 (본 보드 NodeMCU-32S는 GPIO 34·35). 그림은 `python docs/gen_wiring_full.py`로 다시 만듭니다.

> ⚠ 이 그림과 아래 시험 배선도(`wiring-bringup.svg`)는 **옛 ESP32-S3 보드**(GPIO 번호 포함)를 그린 것입니다. 2026-12-04부터 본 보드는 NodeMCU-32S이므로 핀은 [NodeMCU-32S 배선도](docs/wiring-nodemcu32s.svg)와 [핀 배정표 (design.md DES-HW-03)](docs/spec/design.md#des-hw-03-핀-배정-nodemcu-32s--구현)를 기준으로 하세요. 전원 연결 관계(5V 레인·AMS1117·캡)는 그대로입니다. 그림은 보드 모양과 핀 순서를 단순화했습니다.

### 시험 배선 (USB 전원만: TFT + SCD41 + SHT45 + SEN68 + ZE07-CO)

![bring-up 배선도](docs/wiring-bringup.svg)

(옛 ESP32-S3 기준 기록) 보드의 네이티브 USB 포트 하나로 화면·터치·I2C를 확인합니다. AMS1117 모듈 없이 센서 3개도 보드 3V3에서 받고, ZE07-CO는 보드 5V 핀에서 받는 임시 구성입니다(TXD → IO16만, RXD 미연결). 펌웨어는 `pio run -e tfttest -t upload`, 로그는 `pio device monitor -e tfttest`. 본 보드에서는 아래 NodeMCU-32S 배선을 쓰세요.

### 본 보드 배선 (NodeMCU-32S: ESP-32S + TFT + SCD41 + SHT45 + SEN68 + ZE07-CO)

![NodeMCU-32S 배선도](docs/wiring-nodemcu32s.svg)

2026-12-04부터 본 MCU 보드입니다(DEC-HW-14, 처음엔 S3를 구하기 전 임시 시험 보드였음, DEC-HW-12). 클래식 ESP32, 4MB, PSRAM 없음, USB-C 커넥터 변형(보드 크기는 실측 필요). 핀은 `firmware/include/pins_nodemcu32s.h`(I2C 21·22, SPI 18·23·19 등). 지금 배선은 AMS1117 모듈 없이 센서도 보드 3.3V에서 받는 bring-up 구성입니다. 이 보드에서는 화면 색이 256색으로 줄어듭니다. OTA는 리팩토링 4단계(2026-12-04)부터 켜짐: 파티션을 바꾼 **첫 업로드는 USB로 4개 이미지 전부**(설정은 유지, 그래프 기록은 지워짐), 이후 `AQ_OTA_TOKEN=<토큰>` 환경변수를 두고 `pio run -e esp32_ota -t upload` ([docs/firmware-upload.md](docs/firmware-upload.md)). 순서: `pio run -e esp32_i2cscan -t upload` → `esp32_tfttest` → `esp32`. 업로드가 자동으로 안 되면 BOOT를 누른 채 EN을 눌렀다 떼고 esptool `--before no_reset`으로 올립니다.

### 임시 시험 (NodeMCU v3 ESP8266: TFT + SCD41 + SEN68 + ZE07-CO)

![NodeMCU 시험 배선도](docs/wiring-nodemcu.svg)

(기록) ESP32-S3 보드가 오기 전에 NodeMCU로 센서 값과 화면을 먼저 확인합니다. TFT VCC는 VU(USB 5V)에 연결합니다(모듈 뒷면 J1 점퍼가 열려 있을 때만). 펌웨어는 `pio run -e nodemcu -t upload`, 로그는 `pio device monitor -e nodemcu`.

### 케이스 (포맥스 CNC, 3면 Z접기 판 초안 4)

![Z접기 판 펼친 평면도](docs/fold-panel-top.svg)

![Z접기 판 배선 그림 (Fritzing 스타일, 같은 좌표)](docs/fold-panel-wiring.svg)

![케이스 끼움 (부품 뺌)](docs/case-fold-assembly.svg)

![포맥스 한 장 200 × 300 배치](docs/case-sheet-layout.svg)

포맥스 2T 한 장(200 × 300)에서 판 9장(앞벽·옆벽 ×2·바닥·뚜껑, Z판 ×3, TFT 받침판)을 자르는 배치도 (1:1 mm). 판을 눕혀 200 방향에 두 장씩 붙여 놓고 (간격 2 = 공구 지름 가정), 사용률 약 58%, 남는 큰 칸 약 82 × 124. DXF는 업체 도면 때 만듭니다.

폴드 판 초안 4 (2026-12-04, 실측 전, DEC-HW-13·DES-HW-01): 포맥스 2T 판 세 장을 테이프 경첩으로 이어 Z자로 접고, 케이스에 위에서 아래로 밀어 넣습니다. 판 귀(길이 10)를 옆벽 위 노치에 걸어 높이를 정하고, 바닥·뚜껑 슬롯에 혀(폭 20)를 끼워 좌우만 잡습니다. 뒷벽은 없고 판 3이 뒷면이라 센서 창이 바로 바깥을 봅니다. 판 1에는 NodeMCU-32S(USB-C 변형, 약 26 × 52로 그림, 실측 필요)를 왼쪽 아래에 세로로 붙여 USB-C가 바닥을 향하고, USB-C 앵글 플러그를 바닥 구멍(약 13 × 8)으로 꽂아 케이블을 바닥 아래 양 다리 사이로 뺍니다. TFT는 판을 넣은 뒤 케이스 앞면에 볼트로 답니다. 바깥 약 54 × 90 × 48.1 mm, 다리 포함 높이 약 105 mm. 생성기 `docs/gen_fold_case_draft.py`의 상수를 실측값으로 고쳐 다시 그립니다.

예정: 보드를 실측하면 판 1에 가로로 눕히고 케이스 안쪽 폭을 보드 길이 + 1 mm로 키우며, USB-C는 옆벽 쪽 구멍으로 뺍니다(다리는 다시 검토).

이전 초안 (MCU가 옛 ESP32-S3, 3D 프린트 기준, 기록용): 초안 5 [docs/case-layout-v5.svg](docs/case-layout-v5.svg) (TFT 앞뚜껑 + 3면 Z접기, 판 구성은 지금도 같음), 초안 4 [docs/case-layout-v4.svg](docs/case-layout-v4.svg) (세로, L자 레인 기판), 초안 3 [docs/case-layout.svg](docs/case-layout.svg) (가로).

### 전원 트리

```mermaid
flowchart LR
    USB["5V 2A 충전기"] --> ESP["NodeMCU-32S 보드 USB-C 포트"]
    ESP --> LDO["보드 LDO 3.3V"]
    LDO --> MR["MCU 3.3V 레일<br/>ESP32"]
    ESP -- "보드 5V/VIN 핀 (출력)" --> V5["레인 5V 단<br/>1000µF + 100nF"]
    V5 --> AMS["AMS1117-3.3 모듈<br/>레인 3.3V 단 1000µF + 100nF"]
    AMS --> SR["센서 3.3V 레일<br/>SEN68 · SCD41 · SHT45"]
    V5 --> ZE["ZE07-CO 5V"]
    V5 --> TFT["TFT 모듈 VCC 5V<br/>모듈 자체 3.3V 레귤레이터 (J1 열림)"]
```

- **센서 레일(AMS1117)과 MCU 레일(보드 LDO)을 분리**해서 Wi-Fi 송신이나 백라이트의 전류 변동이 센서 측정에 영향을 주지 않게 합니다. GND만 공통입니다.
- 센서 레일 레귤레이터는 **AMS1117-3.3 모듈**(2026-12-03 LM1117 TO-220에서 변경, DEC-PWR-06, 최대 800mA)입니다. 핀은 GND·OUT·VIN(2.54mm)이고, 앵글 핀헤더 그대로 모듈을 세워 전원 레인에 꽂습니다 (2026-12-05). 모듈에는 세라믹 캡만 있어서 레인 3.3V 단에 **1000µF 일반 전해**를 달아 발진을 막습니다(세라믹만이면 ESR이 너무 낮음). 3.3V 잡음 실측에서 문제가 보이면 10µF 탄탈을 추가합니다. 평균 발열 약 0.14W라 방열판은 필요 없습니다.
- 레인은 눕힌 6핀 암 핀헤더 5단 + 세운 PCB 띠 한 덩어리입니다 (단 아래부터 GND·3.3V·5V·SCL·SDA, 배선도 [docs/fold-panel-wiring.svg](docs/fold-panel-wiring.svg)). TFT 모듈은 레인 5V에서 받아 모듈의 3.3V 레귤레이터를 씁니다 (DEC-PWR-07). 전해 캡은 1000µF 2개 (5V 단·3.3V 단)를 레인 띠 뒤에만 답니다 (DEC-PWR-05). 센서 보드에 100nF가 없으면 센서 쪽에 100nF를 더합니다.
- 소모 전류는 5V 기준 평균 약 0.15~0.27A, 순간 최대 약 0.72A입니다(실측 필요). 어댑터는 5V 2A를 권장합니다.
- 시험 단계는 **보드의 USB-C 포트 하나로 전부 급전**합니다(SS34·AO3400 안 씀). 케이스에서는 USB-C 앵글 플러그를 바닥 구멍으로 꽂습니다. 별도 USB-C 전원 입력은 시험 후 정하며, 그때는 보드 USB 포트와 동시에 꽂지 않습니다. 보드 USB → 5V 핀 경로의 다이오드·전압 강하와 보드 LDO는 실측 필요입니다.
- TFT 백라이트는 LED 핀 전류가 약 10mA 이하일 때만 GPIO 32(NodeMCU-32S) PWM에 바로 연결하고, 더 크면 MCU 3.3V에 고정하고 `AQ_BACKLIGHT_PWM=0`으로 빌드합니다 (DES-HW-05, 실측 필요).

### 핀 배정 (NodeMCU-32S)

기준은 [design.md DES-HW-03](docs/spec/design.md#des-hw-03-핀-배정-nodemcu-32s--구현) (요약, 코드 `firmware/include/pins_nodemcu32s.h`)

| 기능 | GPIO | | 기능 | GPIO |
|---|---|---|---|---|
| I2C SDA / SCL | 21 / 22 | | TFT SCK / MOSI (VSPI) | 18 / 23 |
| 5V 전압 ADC (분압) | 34 | | TFT CS / DC / RST | 27 / 26 / 25 |
| 센서 3.3V 전압 ADC (분압) | 35 | | TFT 백라이트 PWM | 32 |
| (비움) | 13 / 14 / 17 / 36 / 39 | | UART1 RX ← ZE07 TX (수신 전용, ZE07 RXD 미연결) | 16 |
| SPI MISO (TFT SDO · 터치 T_DO) | 19 | | 터치 CS / IRQ (XPT2046) | 33 / 4 |

사용 금지: 6~11 (내장 플래시), 0·2·5·12·15 (스트래핑), 1·3 (UART0 = USB 로그·업로드). 34~39는 입력 전용·풀업 없음. 옛 ESP32-S3 핀 표는 design.md DES-HW-03 아래 '옛 표'에 기록으로 남겼습니다.

---

## 소프트웨어 아키텍처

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

모듈 표는 [design.md DES-SYS-02](docs/spec/design.md#des-sys-02-펌웨어-모듈-구성--구현). `lib/`는 하드웨어 무관 로직(native 테스트), `src/`는 하드웨어 어댑터입니다.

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
        VOLT["전압 ADC GPIO 4·5<br/>1초 평균 · 최저/최고 · 경고"]
    end
    subgraph DATA["lib/history · lib/settings · lib/secure_store · src/storage"]
        HIST[("그래프 기록<br/>1시간 RAM · 24시간/30일 LittleFS")]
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

**실행 구조:** `main.cpp`의 `loop`가 센서 상태 머신(막지 않음), 터치(10ms, T_IRQ가 HIGH면 SPI를 읽지 않음), 화면 갱신(1초), HTTP 서버, 푸시를 차례로 돌립니다. 워치독 5초.

### 화면·터치 상태 머신

```mermaid
stateDiagram-v2
    [*] --> Off
    Off --> On: 첫 터치 (화면만 켬, 손을 뗄 때까지 메뉴에 안 넘김)
    On --> Off: 유지 시간(기본 30초) 동안 터치 없음 (상시 켜기 아닐 때)
    On --> On: 터치 → 타이머 연장

    state On {
        [*] --> Main
        Main --> Graph: 타일 탭
        Graph --> Graph: 좌우 스와이프 (이전·다음 항목)
        Graph --> Main: < 뒤로
        Main --> Menu: [메뉴] 탭
        Menu --> Main: < 메인
        Menu --> Sub: 줄 탭 (센서 값 · I2C 스캔 · Wi-Fi · 경고 기준 · 화면 · 고도 · 터치 보정 · API 토큰 · 기기 정보)
        Sub --> Menu: < 메뉴
        Menu --> Co2Set: CO2 보정 (−/+ 로 ppm)
        Co2Set --> Co2Confirm: [다음]
        Co2Confirm --> Menu: [취소] 탭 / [실행] 2초 누름
    }
```

되돌리기 어려운 동작(CO2 보정 실행, Wi-Fi 설정 모드, API 토큰 재생성·허브 연결)은 버튼을 2초 누르고 있어야 실행되고, 탭으로는 실행되지 않습니다. 화면이 꺼지면 메인으로 돌아가고 편집 중이던 값은 버립니다. 자세한 규칙은 [UI_DESIGN.md](UI_DESIGN.md) §5.

### 허브 연동 시퀀스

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
        Note over ESP: 마지막 폴링 시각 → 화면 "허브 OK"
    end

    Note over ESP: 센서 오류 (또는 복구)
    ESP->>DRV: POST /push {"event":"sensor_error","value":"scd41"}
    DRV->>ESP: GET /api/status (즉시)
    DRV->>APP: 센서 상태 · 값 갱신
    Note over ESP,DRV: 푸시 실패 시 1회 재시도, 이후 다음 폴링이 보정
```

### Edge 드라이버 구조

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

---

## HTTP API 요약

스키마 기준은 [design.md DES-NET-03](docs/spec/design.md#des-net-03-http-api--구현-일부-계획--스키마-단일-기준). 🔒 표시는 `X-Auth-Token` 헤더가 필요합니다. 토큰은 처음 설정할 때 생성되며 메뉴 › API 토큰에서 확인합니다. 허브에는 메뉴 › API 토큰 **[허브 연결] 2초**로 2분 동안 `POST /api/pair`를 열어 한 번 건넵니다 (앱에 직접 입력도 가능, DEC-SEC-06).

| 메서드 | 경로 | 설명 |
|---|---|---|
| GET | `/api/status` | 측정값 JSON (스키마 고정) |
| GET | `/api/info` | 펌웨어 버전, 가동시간, 장비 ID, 센서 상태, SCD41 변종, 전압, 재부팅 원인, FRC 결과, 허브 연결, 마지막 팬 세정, 센서 통신 통계 |
| GET / 🔒 POST | `/api/settings` | 화면 유지 시간·밝기·상시 켜기, 취침 모드(시간대·밝기), 시간대, 설치 고도, SEN68 온도 오프셋, 팬 세정 주기, 전압 보정, 경고 기준 |
| 🔒 POST | `/api/calibrate/co2` | SCD41 강제 보정 (400~2000ppm, 202 후 `/api/info`에서 결과) |
| 🔒 POST / DELETE | `/api/subscribe` | 이벤트를 받을 허브 주소 등록·해제, 허브 시각 `time` |
| POST | `/api/pair` | 허브 연결 창(측정기 [허브 연결] 2초, 2분)이 열려 있을 때만 `{"token"}` 한 번, 아니면 403 |
| → 허브 | `POST /push` | 센서 오류·복구 이벤트 (`sensor_error`, `sensor_ok`) |

---

## 저장소 구조

```
airqualitymonitor/
├── CLAUDE.md          # 작업 지침 (로컬 전용, git 제외)
├── README.md          # 이 문서
├── UI_DESIGN.md       # 화면 설계 (그림 docs/ui/*.png, 시뮬레이터 docs/ui/simulator.html)
├── firmware/          # PlatformIO 프로젝트 (env: esp32 = 본 보드 NodeMCU-32S, esp32_i2cscan, esp32_tfttest, native; 옛 S3 esp32s3·i2cscan·tfttest, ESP8266 nodemcu)
│   ├── include/pins_nodemcu32s.h  # 본 보드 핀 (board.h = 보드별 기능 플래그, pins.h가 보드에 맞는 표를 고름, pins_esp32s3.h는 옛 S3 표)
│   ├── lib/           # 하드웨어 무관 로직: api, bridge, history, i2c_check, net_logic, power_monitor,
│   │                  #   secure_store, sensirion_data, sensors, settings, touch, ui, util, ze07
│   ├── src/           # main.cpp, display/, net/, sensors/, storage/, power/, bringup/ (시험 펌웨어)
│   └── test/          # test_<모듈>/ — pio test -e native
├── edge-driver/       # SmartThings Edge 드라이버 (Lua): src/, capabilities/, profiles/, tests/, tools/
└── docs/
    ├── spec/          # 요구사항·설계·결정·추적표 (기준)
    ├── sensors.md     # 센서 4종 연결·동작·보정·한계
    ├── datasheets/    # 데이터시트 목록 (PDF는 git에 넣지 않음)
    ├── project-log.md # 부품·구매·진행 이력
    ├── edge/          # capability 단위, 설치 방법
    ├── ui/            # 화면 그림, 시뮬레이터
    ├── wiring-*.svg   # 배선도: nodemcu32s (본 보드) · fritzing 전체 (gen_wiring_full.py, 옛 S3) · bringup (옛 S3) · nodemcu (ESP8266)
    ├── fold-panel-top.svg, fold-panel-wiring.svg, case-fold-assembly.svg, case-sheet-layout.svg  # 케이스 폴드 판 초안 5 (포맥스, NodeMCU-32S, Fritzing 스타일 배선 그림, 한 장 배치도) ← gen_fold_case_draft.py
    └── case-layout*.svg  # 이전 케이스 초안 3~5 (옛 S3, gen_case_layout*.py)
```

## 진행 상황

NodeMCU-32S(클래식 ESP32)에서 센서 3종(SEN68·SCD41·SHT45)·화면·터치가 동작하고, SmartThings Hub v3에 Edge 드라이버를 설치해 앱으로 값 갱신·허브 시각 동기화·[허브 연결] 페어링까지 확인했습니다 (2026-12-04). 2026-12-04에 이 보드를 본 MCU 보드로 정했습니다 (DEC-HW-14, ESP32-S3에서 변경). USB 업로드는 BOOT 누른 채 EN → esptool `--before no_reset`, 리팩토링 4단계(2026-12-04)부터는 OTA(`env:esp32_ota`)도 됩니다 (기기 확인 필요). 펌웨어 가독성·효율화 리팩토링과 용량 다이어트를 진행 중이며, 2단계 글꼴 서브셋으로 앱이 약 1.2MB가 되어 4단계에서 파티션을 app 1.75MB × 2 + LittleFS 384KB로 바꿔 OTA를 켰습니다 (DEC-NET-07). ZE07-CO 연결, 전원 실측(보드 USB-C → 5V 핀 경로 포함), 케이스(포맥스 CNC, 폴드 판 초안 4 → 보드 실측 뒤 가로 배치, DEC-HW-13), 보정·24시간 시험이 남았습니다. native 시험 237개, 드라이버 시험 74개 통과. 요구사항별 구현·검증 상태는 [docs/spec/traceability.md](docs/spec/traceability.md), 진행 이력은 [docs/project-log.md](docs/project-log.md)를 참고하세요.
