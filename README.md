# DIY 정밀 공기질 측정기 (ESP32-S3 + SmartThings Edge)

CO, CO2, PM1/2.5/4/10, VOC·NOx 지수, HCHO, 온습도를 측정하는 DIY 측정기입니다. ESPHome 없이 ESP32-S3 자체 펌웨어(PlatformIO + Arduino)로 만들고, 자체 **SmartThings Edge 드라이버**로 허브 v3에 연동합니다. 클라우드 없이 집 안 LAN에서만 동작합니다.

- 전원: USB 5V 유선 전원만 (5V 2A 충전기 권장, 시험 단계는 ESP32 보드 USB 포트로 급전). 배터리·충전·승압 회로는 2026-12-02 제외
- 화면: 2.4" 240×320 SPI TFT (터치 포함, 기본 ILI9341 + XPT2046). 터치로 조작 (PIR·조도·엔코더·배터리는 2026-12-02 제외, Fritzing 배선도와 펌웨어 모듈 그림의 전원 부분은 아직 이전 설계). 케이스에는 180° 돌려 달고 펌웨어가 화면을 180° 회전 (`AQ_TFT_ROTATION`, 기본 2)
- 연동: mDNS로 자동 검색, 30초 폴링, 센서 오류는 허브로 즉시 푸시

> 설계 기준 문서는 [CLAUDE.md](CLAUDE.md)입니다 (부품, 전류 분석, 핀 배정, API 스키마, 진행 상황). 이 README는 요약과 그림입니다.

---

## 측정 항목과 센서

| 측정 | 센서 | 방식 | 인터페이스 |
|---|---|---|---|
| PM1/2.5/4/10, VOC 지수, NOx 지수, HCHO | Sensirion **SEN68** | 광학 / MOX / 전기화학 | I2C 0x6B |
| CO2 | Sensirion **SCD41** | 광음향 NDIR | I2C 0x62 |
| 온도·습도 | Sensirion **SHT45** | 디지털 | I2C 0x44 |
| CO | Winsen **ZE07-CO** | 전기화학 | UART 9600 |
| ~~조도~~ (제외) | VEML7700 | 포토다이오드 | I2C 0x10 |
| ~~사람 감지~~ (제외) | AM312 | PIR | GPIO |
| ~~배터리~~ (제외) | MAX17048 | 연료게이지 | I2C 0x36 |

> ⚠️ 이 장치는 **CO 경보기를 대체하지 않습니다.** 가스기기를 쓰는 곳에는 인증된 CO 경보기를 따로 설치하세요. TVOC는 농도가 아니라 상대 지수입니다.

---

## 전원·전장 아키텍처

### 배선도 (Fritzing 스타일)

![전원·전장 배선도](docs/wiring-fritzing.svg)

> 이 그림은 배터리·PIR·조도·엔코더가 있던 이전 설계입니다. 지금 전원은 아래 '전원 트리'와 케이스 배치도의 레인 기판을 따르세요. 그림은 이해를 돕기 위해 보드 모양과 핀 순서를 단순화했습니다. 실제 배선은 각 보드의 실크 인쇄와 [CLAUDE.md 핀 배정표](CLAUDE.md#핀-배정-esp32-s3-devkitc-1-기준)를 기준으로 하세요.

### 시험 배선 (USB 전원만: TFT + SCD41 + SEN68)

![bring-up 배선도](docs/wiring-bringup.svg)

보드의 네이티브 USB 포트 하나로 화면·터치·I2C를 확인합니다. 펌웨어는 `pio run -e tfttest -t upload`, 로그는 `pio device monitor -e tfttest`.

### 임시 시험 (NodeMCU v3 ESP8266: TFT + SCD41 + SEN68 + ZE07-CO)

![NodeMCU 시험 배선도](docs/wiring-nodemcu.svg)

ESP32-S3 보드가 오기 전에 NodeMCU로 센서 값과 화면을 먼저 확인합니다. TFT VCC는 VU(USB 5V)에 연결합니다(모듈 뒷면 J1 점퍼가 열려 있을 때만). 펌웨어는 `pio run -e nodemcu -t upload`, 로그는 `pio device monitor -e nodemcu`.

### 케이스 내부 배치 (3D 프린트, 초안)

![케이스 내부 배치도](docs/case-layout-v4.svg)

TFT·ESP32·SEN68을 모두 세로로 세운 초안 4(바깥 약 55 × 91 × 61 mm + 받침 12 mm, 유선 USB 전원). 앞층은 TFT(180° 돌려 달아 핀헤더가 위)와 L자 레인 기판(ESP32 세로, LM1117, 전해 캡, 커넥터), 칸막이 뒤 뒤층은 센서입니다. SEN68은 흡·배기구가 있는 큰 면을 뒷벽에 대고 개스킷으로 막고, SHT45는 오른쪽 아래 뒤 구석 막힌 칸에 둡니다. ESP32 USB는 받침 안으로 꽂아 케이블을 뒤로 뺍니다. 모듈 치수는 데이터시트 기준이고(SCD41 4핀 모듈은 약 16 × 21 × 8.1 mm 추정, SHT45는 STEMMA QT 호환 보드라 헤더 구멍에 전선 직접 납땜), 실물을 잰 뒤 `docs/gen_case_layout_v4.py`의 `PARTS` 표를 고쳐 다시 생성합니다. 이전 가로 조약돌형 초안 3은 [docs/case-layout.svg](docs/case-layout.svg).

### 전원 트리

```mermaid
flowchart LR
    USB["5V 2A 충전기"] --> ESP["ESP32-S3 보드 USB 포트"]
    ESP --> LDO["보드 LDO 3.3V"]
    LDO --> MR["MCU 3.3V 레일<br/>ESP32 · TFT"]
    ESP -- "보드 5V 핀 (출력)" --> V5["5V 레인<br/>1000µF + 100nF"]
    V5 --> AMS["LM1117-3.3 (TO-220)<br/>10µF 탄탈 + 470µF + 100nF"]
    AMS --> SR["센서 3.3V 레일<br/>SEN68 (+470µF) · SCD41 (+470µF) · SHT45"]
    V5 --> ZE["ZE07-CO 5V"]
```

- **센서 레일(LM1117)과 MCU 레일(보드 LDO)을 분리**해서 Wi-Fi 송신이나 백라이트의 전류 변동이 센서 측정에 영향을 주지 않게 합니다. GND만 공통입니다.
- 센서 레일 레귤레이터는 **LM1117-3.3 TO-220**(2026-12-02 AMS1117 모듈에서 변경, 최대 800mA)입니다. 핀은 1 GND, 2 VOUT, 3 VIN이고 **방열 탭이 VOUT**이라 다른 금속에 닿지 않게 합니다. 출력에는 10µF 이상·ESR 0.3~22Ω이 필요해 10µF 탄탈과 470µF 일반 전해를 함께 답니다. 평균 발열 약 0.14W라 방열판은 필요 없습니다.
- 캡은 레인 기판에만 답니다. 센서 보드에 100nF가 없으면 센서 쪽에 100nF를 더합니다.
- 소모 전류는 5V 기준 평균 약 0.15~0.27A, 순간 최대 약 0.72A입니다(실측 필요). 어댑터는 5V 2A를 권장합니다.
- 시험 단계는 **ESP32 보드의 USB 포트 하나로 전부 급전**합니다(SS34·AO3400 안 씀). 별도 USB-C 전원 입력은 시험 후 정하며, 그때는 보드 USB 포트와 동시에 꽂지 않습니다.
- TFT 백라이트는 LED 핀 전류가 약 10mA 이하일 때만 GPIO 13에 바로 연결하고, 더 크면 3.3V에 고정합니다.

### 핀 배정 (ESP32-S3-DevKitC-1 N8R8)

| 기능 | GPIO | | 기능 | GPIO |
|---|---|---|---|---|
| I2C SDA / SCL | 1 / 2 | | TFT SCK / MOSI | 12 / 11 |
| (비움, 엔코더였음) | 15 / 18 / 4 | | TFT CS / DC / RST | 10 / 9 / 14 |
| (비움, PIR였음) | 5 | | TFT 백라이트 PWM | 13 |
| (비움, PGOOD였음) | 6 | | UART1 RX ← ZE07 TX | 16 |
| (비움, CHG였음) | 7 | | UART1 TX → ZE07 RX | 17 |
| SPI MISO (TFT SDO · 터치 T_DO) | 8 | | 터치 CS / IRQ (XPT2046) | 21 / 39 |

사용 금지: 0, 3, 45, 46 (스트래핑), 19, 20 (USB), 35~37 (Octal PSRAM), 38·48 (보드 RGB LED)

---

## 소프트웨어 아키텍처

### 시스템 전체

```mermaid
flowchart LR
    subgraph DEV["측정기 (ESP32-S3)"]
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

```mermaid
flowchart TB
    subgraph SENS["sensors/"]
        SEN68["sen68<br/>1초 · 온도 오프셋"]
        SCD41["scd41<br/>저전력 30초 · 고도 · ASC"]
        SHT45["sht45<br/>2초"]
        VEML["veml7700<br/>1초"]
        ZE07["ze07 파서 (lib/ze07)<br/>UART 1초 · 체크섬 · 재동기화"]
    end
    subgraph PWR["power/"]
        GAUGE["max17048<br/>10초"]
        PGIO["PGOOD · CHG<br/>GPIO 6 · 7"]
        LOWBAT["저전압 정책<br/>3.3V 경고 · 3.2V 절전"]
    end
    subgraph CORE["core/"]
        STORE[("측정 저장소<br/>최신값 · 이동평균<br/>그래프 이력 (PSRAM)")]
        EVT{{"이벤트 큐<br/>motion · usb · sensor_error"}}
        SET[("설정 NVS<br/>Wi-Fi · 토큰 · 고도<br/>밝기 곡선 · 취침 모드")]
    end
    subgraph UI["display/"]
        SCREEN["화면 렌더러<br/>메인 2열 5행 · 그래프 · 메뉴"]
        BL["백라이트 제어<br/>터치 후 유지 시간 · 고정 밝기"]
        BTN["터치 입력 (XPT2046)<br/>탭 · 스와이프 · 끌기 · 반복 · 2초 누름"]
    end
    subgraph NET["net/"]
        WIFI["Wi-Fi<br/>AP 포털 → STA · 모뎀 절전"]
        MDNS["mDNS<br/>aqmon-xxxx.local"]
        API["HTTP API<br/>토큰 인증"]
        PUSH["이벤트 푸시<br/>POST /push → 허브"]
        OTA["OTA<br/>비밀번호 필수"]
    end

    SENS --> STORE
    GAUGE --> STORE
    PGIO --> STORE
    PGIO --> EVT
    GAUGE --> LOWBAT
    LOWBAT --> BL
    STORE --> SCREEN
    STORE --> API
    EVT --> PUSH
    EVT --> BL
    BTN --> SCREEN
    BTN --> SET
    SET --> SENS
    SET --> BL
    API --> SET
    WIFI --> MDNS
    WIFI --> API
```

**실행 구조 (제안):** FreeRTOS 태스크를 3개로 나눕니다. 센서 태스크는 1초 주기로 읽어 저장소에 넣고, UI 태스크는 화면·백라이트·터치 입력을 맡고, 네트워크 태스크는 HTTP 서버와 이벤트 푸시를 맡습니다. 터치는 UI 태스크가 10ms마다 읽습니다 (T_IRQ가 HIGH면 SPI를 읽지 않음).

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
        Menu --> Sub: 줄 탭 (센서 값 · Wi-Fi · 화면 · 고도 · API 토큰 · 기기 정보)
        Sub --> Menu: < 메뉴
        Menu --> Co2Set: CO2 보정 (−/+ 로 ppm)
        Co2Set --> Co2Confirm: [다음]
        Co2Confirm --> Menu: [취소] 탭 / [실행] 2초 누름
    }
```

되돌리기 어려운 동작(CO2 보정 실행, Wi-Fi 설정 모드, API 토큰 재생성)은 버튼을 2초 누르고 있어야 실행되고, 탭으로는 실행되지 않습니다. 화면이 꺼지면 메인으로 돌아가고 편집 중이던 값은 버립니다. 자세한 규칙은 [UI_DESIGN.md](UI_DESIGN.md) §5.

### 허브 연동 시퀀스

```mermaid
sequenceDiagram
    autonumber
    participant ESP as ESP32-S3 (aqmon-xxxx.local)
    participant DRV as Edge 드라이버 (허브 v3)
    participant APP as SmartThings 앱

    Note over DRV: 기기 검색
    DRV->>ESP: mDNS 질의 _aqmon._tcp
    ESP-->>DRV: IP · 포트 (실패 시 preference IP 사용)
    DRV->>DRV: cosock TCP 서버 열기 (이벤트 수신용)
    DRV->>ESP: POST /api/subscribe {host, port} + X-Auth-Token
    ESP-->>DRV: 200 (NVS 저장)

    loop 30초마다
        DRV->>ESP: GET /api/status
        ESP-->>DRV: JSON (pm25, co2_ppm, co_ppm, ...)
        DRV->>APP: capability 이벤트 (fineDustSensor, carbonDioxideMeasurement, ...)
        Note over ESP: 마지막 폴링 시각 → 화면 "허브 OK"
    end

    Note over ESP: PIR 감지
    ESP->>DRV: POST /push {"event":"motion","value":true}
    DRV->>APP: motionSensor: active (즉시)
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
        CUST["커스텀 capability<br/>VOC 지수 · NOx 지수"]
        PREF["preferences<br/>IP · 폴링 주기 · API 토큰"]
    end
    DISC --> POLL
    PREF --> POLL
    PREF --> SRV
    POLL --> MAP
    SRV --> MAP
    MAP --> CAPS["표준 capability<br/>veryFineDust · fineDust · dust<br/>carbonDioxide · carbonMonoxide<br/>formaldehyde · temperature · humidity<br/>illuminance · motion · battery · powerSource"]
    MAP --> CUST
```

---

## HTTP API 요약

🔒 표시는 `X-Auth-Token` 헤더가 필요합니다. 토큰은 처음 Wi-Fi를 설정할 때 생성되며, 설정 메뉴 화면에서 확인할 수 있습니다.

| 메서드 | 경로 | 설명 |
|---|---|---|
| GET | `/api/status` | 측정값 JSON (스키마는 CLAUDE.md 기준으로 고정) |
| GET | `/api/info` | 펌웨어 버전, 가동시간, 센서 상태, SCD41 변종 |
| GET / 🔒 POST | `/api/settings` | 화면 유지 시간, 밝기 곡선, 취침 모드, 설치 고도, SEN68 온도 오프셋 |
| 🔒 POST | `/api/calibrate/co2` | SCD41 강제 보정 (기준 ppm) |
| 🔒 POST / DELETE | `/api/subscribe` | 이벤트를 받을 허브 주소 등록·해제 |
| → 허브 | `POST /push` | 동작 감지, USB 탈착, 센서 오류 이벤트 |

---

## 저장소 구조

```
airqualitymonitor/
├── CLAUDE.md          # 설계 기준 문서
├── README.md          # 이 문서
├── firmware/          # PlatformIO 프로젝트 (esp32s3, native 테스트 환경)
│   ├── include/pins.h
│   ├── lib/ze07/      # ZE07-CO UART 파서
│   ├── lib/touch/     # 터치 제스처 판별 (탭 · 스와이프 · 끌기 · 반복 · 2초 누름)
│   ├── lib/ui/        # 메뉴 상태 머신 · 터치 영역 · 경고 기준(히스테리시스) · 화면 켜짐 타이머 · 값 표시 형식
│   ├── lib/i2c_check/ # I2C 주소 표 · Sensirion CRC · ID 응답 해석
│   ├── src/display/   # LovyanGFX 패널·터치 설정, 메인·그래프·메뉴 화면 그리기
│   ├── src/bringup/i2c_scan.cpp  # I2C 스캔·식별 (pio run -e i2cscan -t upload)
│   ├── src/bringup/tft_touch_test.cpp  # TFT·터치·I2C 화면 시험 (pio run -e tfttest -t upload)
│   ├── src/bringup/nodemcu_test.cpp  # NodeMCU 임시 시험: 측정값·I2C·터치·패널 (pio run -e nodemcu -t upload)
│   ├── src/main.cpp   # bring-up (ZE07 + 터치 UI + 화면 켜짐·밝기)
│   └── test/          # test_ze07 · test_touch · test_ui · test_menu · test_i2c_check · test_sensirion_data — pio test -e native
├── edge-driver/       # SmartThings Edge 드라이버 (예정)
└── docs/
    ├── wiring-fritzing.svg
    ├── wiring-bringup.svg   # USB 전원만 쓰는 시험 배선 (TFT + SCD41 + SEN68)
    ├── wiring-nodemcu.svg   # NodeMCU v3(ESP8266) 임시 시험 배선 (+ ZE07-CO)
    ├── case-layout-v4.svg   # 3D 프린트 케이스 내부 배치 초안 4, 세로 (gen_case_layout_v4.py)
    ├── case-layout.svg      # 이전 초안 3, 가로 조약돌형 (gen_case_layout.py)
    └── gen_wiring_bringup.py
```

## 진행 상황

설계는 끝났고 부품 주문 단계입니다. 단계별 체크리스트는 [CLAUDE.md의 진행 상황](CLAUDE.md#진행-상황)을 참고하세요.
