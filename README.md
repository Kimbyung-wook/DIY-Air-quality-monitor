# DIY 정밀 공기질 측정기 (ESP32 NodeMCU-32S + SmartThings Edge)

CO, CO2, PM1/2.5/4/10, VOC·NOx 지수, HCHO, 온습도를 재서 SmartThings 허브로 보내는 DIY 측정기.
처음 보는 사람용 요약과 그림 모음 — 요구사항·설계의 기준은 [docs/spec/](docs/spec/README.md)[^spec].

## 한눈에 보기

| 항목 | 내용 | 자세히 |
|---|---|---|
| 센서 | SEN68 · SCD41 · SHT45 · ZE07-CO | [측정 항목과 센서](#측정-항목과-센서) |
| MCU 보드 | **NodeMCU-32S** (DEC-HW-14)[^mcu] — 클래식 ESP32, 4MB 플래시, PSRAM 없음, USB-C 변형 | [본 보드 배선](#본-보드-배선-nodemcu-32s) |
| 펌웨어 | 자체 펌웨어 (PlatformIO + Arduino), ESPHome 안 씀, OTA 켜짐 (DEC-NET-07)[^ota] | [소프트웨어 아키텍처](#소프트웨어-아키텍처) |
| 연동 | 자체 **SmartThings Edge 드라이버**로 허브 v3에 연결, 클라우드 없이 집 안 LAN만 | [허브 연동 시퀀스](#허브-연동-시퀀스) |
| 전원 | USB 5V 유선 전원만[^power] | [전원 트리](#전원-트리) |
| 화면·입력 | 2.4" 240×320 SPI TFT (기본 ILI9341 + XPT2046), 256색, 입력은 터치만[^input] | [화면·터치 상태 머신](#화면터치-상태-머신) |
| 케이스 | 포맥스 3T Z접기 판 3장 + 포맥스 케이스, 바깥 57 × 100 × 62.6 mm (도면 v2, 시험 조각 실측 반영) | [케이스](#케이스-포맥스-cnc-폴드-판-초안-5) |
| 진행 | 센서 3종·화면·허브 연동 실물 확인, v2 케이스 가공 주문함 (2026-12-14), ZE07-CO·전원 실측·조립 남음. PCB 보드 안은 회로도 단계 | [진행 상황](#진행-상황) |

위 표와 아래 전원·배선·케이스 절은 **수작업 안 (v2)** 기준.

## 두 안 한눈에

| | **수작업 안 (v2)** | **PCB 보드 안** (문서 표기: PCB판) |
|---|---|---|
| 상태 | 부품 보유, 케이스 본 가공 주문함 (2026-12-14), **조립 전** | 개념 설계 끝, **회로도 단계** (2026-12-15 시작). 레이아웃·주문은 아직 |
| 모양 | Z접기 판 3장에 모듈을 붙이고 선으로 이음 | PCB 한 장 (50.6 × 86): 앞면 화면·MCU·전원, 뒷면 센서 |
| 케이스 | 포맥스 3T, 바깥 57 × 100 × 62.6. 도면 `docs/draft/v2/` | 따로 새로 설계 (도면 전), 안쪽 깊이 48.3으로 더 얇음. 도면 자리 `docs/draft/pcb-v1/` |
| 전원 | 보드 USB-C → 5V 핀 → AMS1117 모듈 1개 (센서 3.3V) | 보드 USB-C → 5V 핀 → 센서용 3.3V 레귤레이터 3개 (A·B·C) |
| 센서 | SEN68 · SCD41 · SHT45 · ZE07-CO | 같은 구성, 또는 SEN63C + SGP40 + ZE08 + SHT45 + ZE07-CO |
| 센서 연결 | 점퍼·케이블을 전원 레인에 꽂거나 납땜 | 커넥터 (QT·GH)와 소켓에 꽂음 |
| 손납땜 | 선을 직접 납땜 약 25가닥 + 레인·캡 등 | 선 0가닥. PCB에 부품만 인두·열풍기로 붙임 (업체 조립은 선택) |
| 1대분 금액 | [cost.md](docs/cost.md) | [cost.md](docs/cost.md) |
| 기준 문서 | [제작 매뉴얼](docs/build-manual.md) · [배선 하네스](docs/wiring-harness.md) · [제작 규칙](docs/spec/fabrication.md) | [PCB 개념 설계](docs/pcb/concept.md) · [PCB판 요구](docs/spec/requirements.md#11-pcb판-전용-pcb) |

- 두 안이 함께 쓰는 것: NodeMCU-32S, 펌웨어, 화면 설계, Edge 드라이버, [docs/spec](docs/spec/README.md)의 공통 요구·설계
- PCB 보드 안은 v2를 대신하지 않음. 나눈 기준은 [적용 범위](docs/spec/requirements.md#적용-범위-v2--pcb판)

관련 문서:

- 화면 설계: [UI_DESIGN.md](UI_DESIGN.md)
- 센서 정리: [docs/sensors.md](docs/sensors.md)
- 1대분 금액 (두 안): [docs/cost.md](docs/cost.md)
- 부품 재고관리 페이지: [docs/inventory/README.md](docs/inventory/README.md)
- 부품·구매 이력: [docs/project-log.md](docs/project-log.md)
- 요구사항별 구현·검증 상태: [docs/spec/traceability.md](docs/spec/traceability.md)

> ⚠️ **CO 경보기를 대체하지 않음.**
> - 가스기기를 쓰는 곳에는 인증된 CO 경보기를 따로 설치
> - TVOC는 농도가 아니라 상대 지수
>
> 🔒 **HTTP API와 OTA는 평문 HTTP** (TLS 없음, REQ-SEC-10)
> - API 토큰(= OTA 비밀번호)이 LAN 안에서 그대로 오감
> - 신뢰할 수 있는 집 안 LAN에서만 사용
> - OTA 업로드도 같은 LAN 안에서만

---

## 측정 항목과 센서

Sensirion 3종은 I2C, ZE07-CO는 UART 수신 전용으로 붙음.

| 측정 | 센서 | 방식 | 인터페이스 |
|---|---|---|---|
| PM1/2.5/4/10, VOC 지수, NOx 지수, HCHO | Sensirion **SEN68** | 광학 / MOX / 전기화학 | I2C 0x6B |
| CO2 | Sensirion **SCD41** | 광음향 NDIR | I2C 0x62 |
| 온도·습도 | Sensirion **SHT45** | 디지털 | I2C 0x44 |
| CO | Winsen **ZE07-CO** | 전기화학 | UART 9600 (수신 전용) |

- 제외한 센서는 각주 참고[^excluded]

---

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
    V5 --> TFT["TFT 모듈 VCC 5V<br/>모듈 자체 3.3V 레귤레이터 (J1 열림)"]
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
- 배선도: [docs/draft/v2/fold-panel-wiring.svg](docs/draft/v2/fold-panel-wiring.svg)
- TFT 모듈: 레인 5V에서 받아 모듈의 3.3V 레귤레이터 사용 (DEC-PWR-07)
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

### 핀 배정 (NodeMCU-32S)

요약만 둠 — 기준은 [design.md DES-HW-03](docs/spec/design.md#des-hw-03-핀-배정-nodemcu-32s--구현), 코드는 `firmware/include/pins_nodemcu32s.h`.

| 기능 | GPIO | | 기능 | GPIO |
|---|---|---|---|---|
| I2C SDA / SCL | 21 / 22 | | TFT SCK / MOSI (VSPI) | 18 / 23 |
| 5V 전압 ADC (분압) | 34 | | TFT CS / DC / RST | 27 / 26 / 25 |
| 센서 3.3V 전압 ADC (분압) | 35 | | TFT 백라이트 PWM | 32 |
| (비움) | 13 / 14 / 17 / 36 / 39 | | UART1 RX ← ZE07 TX[^ze07-rx] | 16 |
| SPI MISO (TFT SDO · 터치 T_DO) | 19 | | 터치 CS / IRQ (XPT2046) | 33 / 4 |

사용 금지 핀:

| 핀 | 이유 |
|---|---|
| 6~11 | 내장 플래시 |
| 0·2·5·12·15 | 스트래핑 |
| 1·3 | UART0 = USB 로그·업로드 |

- 34~39: 입력 전용, 풀업 없음
- 옛 ESP32-S3 핀 표: design.md DES-HW-03 아래 '옛 표'에 기록

### 본 보드 배선 (NodeMCU-32S)

> 수작업 안 (v2)

ESP-32S + TFT + SCD41 + SHT45 + SEN68 + ZE07-CO.

**본 구성 (케이스에 넣는 배선)**: USB-C → 보드 5V 핀 → 5V 레인 → AMS1117 센서 3.3V 레일, TFT VCC·ZE07은 5V 레인, 1000µF ×2, 전압 분압 GPIO 34·35 (DES-PWR-01~03).

![전체 배선도 (본 구성, NodeMCU-32S)](docs/wiring-fritzing.svg)

- 다시 그리기: `python docs/gen_wiring_full.py` (2026-12-12 NodeMCU-32S로 새로 그림)
- 판 위 실제 배치·레인 칸: [Z접기 판 배선 그림](docs/draft/v2/fold-panel-wiring.svg), 선 길이·색: [배선 하네스](docs/wiring-harness.md)

**브레드보드 시험 (bring-up)**: 센서도 보드 3.3V에서 받는 간단한 구성.

![NodeMCU-32S bring-up 배선도](docs/wiring-nodemcu32s.svg)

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
- 자세한 방법 (처음 보는 사람용 안내서, PowerShell 기준): [docs/firmware-upload.md](docs/firmware-upload.md)

### 케이스 (포맥스 CNC, 폴드 판 초안 5)

> 수작업 안 (v2)

포맥스 3T 판 세 장을 Z자로 접어 포맥스 케이스에 위에서 밀어 넣는 구조 (DEC-HW-13, DES-HW-01). 도면 v2 = 시험 조각 실측으로 가공 보정 (2026-12-12), 제작 순서는 [build-manual](docs/build-manual.md).

![Z접기 판 펼친 평면도](docs/draft/v2/fold-panel-top.svg)

![Z접기 판 배선 그림 (Fritzing 스타일, 같은 좌표)](docs/draft/v2/fold-panel-wiring.svg)

![케이스 배치 한눈에 보기 (바깥 크기·정면·옆 단면·평면·깊이 쌓기·부품 위치·공기 흐름, gen_case_layout.py)](docs/case-layout.svg)

![케이스 끼움 (부품 뺌)](docs/draft/v2/case-fold-assembly.svg)

![포맥스 한 장 200 × 300 배치](docs/draft/v2/case-sheet-layout.svg)

![케이스 제작 그림 (바깥 6면·아이소메트릭·뚜껑 뗀 조립 상태, 설명 docs/case-views.md)](docs/draft/v2/case-views.svg)

![케이스 등각도 (총조립 · 끼움 부품)](docs/draft/v2/case-isometric.svg)

크기[^case-old] (폭 × 높이 × 깊이, 2026-12-12 생성기 값):

| 항목 | 값 |
|---|---|
| 안쪽 | 51 × 86 × 59.6 mm (~~57.5~~) |
| 바깥 | 57 × 100 × 62.6 mm (~~55 × 97 × 59.5~~) |
| 높이 나눔 | 몸통 92 + 스탠드 (옛 발) 8[^stand8] |

구조:

용어는 [용어집](docs/spec/glossary.md) (2026-12-12, 옛 이름 병기).

- Z접기 판 3장 = 패널 어셈블리 (옛 판 묶음). tesa 천 테이프 힌지 (옛 경첩, 힌지마다 위·아래, 판 옆면 0.5 릴리프)로 이어 접음
- 판 걸림 탭 (옛 귀, 길이 10)을 옆벽 위 노치에 걸고 뚜껑이 걸림 탭을 누름
- 판 아래 탭 (옛 혀)을 바닥 슬롯에 끼워 좌우를 잡음. 판1+판2 위는 TFT 점퍼 자리 컷아웃 (옛 따냄)이라 위 탭 없음 (DEC-HW-23)
- 판 ↔ 옆벽 클리어런스 0, 홈은 공구 한 번 폭에 마찰 끼움 (가공 보정 DEC-HW-21, [제작 규칙](docs/spec/fabrication.md))
- 뒷벽 없음: 판 3이 장치 뒷면이라 센서 개구부 (옛 창)가 바로 바깥을 봄. 옆벽·바닥·뚜껑이 판 3 뒤로 3.5 연장 (빠짐 방지)
- 스탠드: 앞벽·옆벽을 바닥 아래로 8 연장, 앞벽 가운데 사다리꼴 컷아웃 (바닥 통기구 공기 입구)
- 케이스 판끼리는 핑거 조인트
- 뚜껑·바닥 통기구 두 줄 × 7개 (2.7 × 15 · 2.7 × 7.6) (~~11개 × 2, 2 × 15~~)

판별 부품:

| 판 | 부품 |
|---|---|
| 판 1 (부품 → 앞) | NodeMCU-32S 가로 (USB-C는 왼쪽 옆벽, 안테나는 오른쪽 끝), 1000µF ×2, 레인 5단, AMS1117 (세움), 분압 2조 |
| 판 2 (부품 → 뒤) | ZE07-CO, SCD41 세로 (포맥스 받침 위) |
| 판 3 (= 뒷면, 부품 → 앞) | SEN68, SHT45 + SEN6x 브레이크아웃 스택 |
| TFT 지지판 (옛 받침판) | 감압식 터치를 누를 때 휘지 않게 TFT 뒤 SD 슬롯을 받침, 걸림 탭을 옆벽 위 끝에 걸쳐 앞으로 당긴 뒤 내려 끼움[^tft-plate] |

- 전원·업로드 플러그: 왼쪽 옆벽 USB-C 구멍 12.8 × 6.9 (플러그 몸통 가정, 자를 선 12.9 × 7.0)
- BOOT/EN 구멍 없음: 판을 빼서 누름
- 앞벽은 TFT 개구부만 (= 화면 유리 60.5 × 43 + 0.2/쪽, 유리 앞면이 앞벽과 평평, 네 모서리는 칼로 직각). TFT는 유리 밖 PCB 양 끝 띠를 앞벽 안쪽에 양면 테이프 1T (볼트 없음)
- 조립 순서 (DEC-HW-15, DES-HW-15): 상자 (앞벽·옆벽·바닥 접착) → TFT (유리를 앞벽 개구부에, 테이프) → TFT 지지판 (걸침 → 앞으로 → 내림) → 패널 어셈블리 → TFT 점퍼 (듀폰, 위에서 꽂음, DEC-HW-23) → 뚜껑. 끼움 부품은 접착하지 않아 거꾸로 빼서 수리
- 세부 치수·미결 값: [design.md DES-HW-01](docs/spec/design.md)

한 장 배치도 (1:1 mm):

| 항목 | 값 |
|---|---|
| 재료 | 포맥스 3T 한 장 (200 × 300) |
| 판 | 9장[^panels] + 판1 격벽 2 (여분 1) + TFT 지지판 보강판 (옛 덧판) 4 + SCD41 받침 조각 13 + 테이프 힌지 지그 4 = 32조각 (업체가 자투리를 안 줘서 모두 배치, 원판 끝까지 296) |
| 배치 | 판2 180° 반전, 조각 끌어올림, 조각을 원판 끝까지 배치 (길이 296, ~~작은 조각은 큰 판 길이 안에만~~) (DES-HW-14) |
| 간격 | 3.5 (실제 공구 Ø3.0 + 여유 0.5, 가장자리도, 2026-12-13, ~~2.7 = 엔드밀 명목~~) |
| 사용률 | 66% (d9d49f7, ~~68% 3df69bc~~, ~~63% a663856~~)[^sheet-old] |
| DXF | [case-sheet-layout.dxf](docs/draft/v2/case-sheet-layout.dxf) (R12, 한글 ANSI_949) + [미리보기](docs/draft/v2/case-sheet-layout-preview.png). 검토용 가공 보정 표시 (업체에 안 보냄): [case-sheet-compensation.svg](docs/draft/v2/case-sheet-compensation.svg) |

다음 단계:

1. ~~시험 조각으로 클리어런스 확정~~ (2026-12-12 끝, 가공 보정 규칙)
2. ~~점퍼 B안 나머지 (판1 배치·격벽·ZE07 내림) 반영 → 3D 검증~~ (끝, 3D 모델 `docs/cad/`)
3. ~~v2 본 가공 주문~~ (2026-12-14 주문, d9d49f7, 32조각)
4. v2를 받으면 조립하고 Ø2 시험 구멍 실측 (실제 공구 지름 확인). 고칠 것이 있으면 다음 도면은 `docs/draft/v3/`
5. 남은 가정 실측 (레인 기판·USB-C 플러그·SEN68 커넥터 등) → `docs/gen_fold_case_draft.py` 상수 고쳐 다시 그림

이전 초안 (옛 ESP32-S3, 3D 프린트 기준, 기록용, 2026-12-12 `docs/old/case-layout/`로 옮김, 그림 위 "이전 초안" 띠):

| 초안 | 그림 | 특징 |
|---|---|---|
| 5 | [docs/old/case-layout/case-layout-v5.svg](docs/old/case-layout/case-layout-v5.svg) | TFT 앞뚜껑 + 3면 Z접기 (판 구성은 지금도 같음) |
| 4 | [docs/old/case-layout/case-layout-v4.svg](docs/old/case-layout/case-layout-v4.svg) | 세로, L자 레인 기판 |
| 3 | [docs/old/case-layout/case-layout.svg](docs/old/case-layout/case-layout.svg) | 가로 |

### 지난 배선도 (이전 버전, 기록용)

본 보드를 정하기 전 그림. 2026-12-12 `docs/old/wiring/`으로 백업하고 그림 위에 "이전 버전 — 현재 기준 아님" 띠를 넣음. 지금 배선은 [본 보드 배선](#본-보드-배선-nodemcu-32s).

| 그림 | 보드 | 내용 |
|---|---|---|
| [wiring-fritzing-esp32s3.svg](docs/old/wiring/wiring-fritzing-esp32s3.svg) | 옛 ESP32-S3 | 전체 배선 (전원 구성은 지금과 같고 GPIO·캡 값이 옛것) |
| [wiring-bringup-esp32s3.svg](docs/old/wiring/wiring-bringup-esp32s3.svg) | 옛 ESP32-S3 | USB 전원만 시험 (`env:tfttest`) |
| [wiring-nodemcu-esp8266.svg](docs/old/wiring/wiring-nodemcu-esp8266.svg) | NodeMCU v3 (ESP8266) | ESP32 보드 오기 전 시험 (`env:nodemcu`) |

- 다시 그리기: `python docs/old/wiring/gen_wiring_*.py`

---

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

`lib/`는 하드웨어 무관 로직 (native 테스트), `src/`는 하드웨어 어댑터 — 모듈 표는 [design.md DES-SYS-02](docs/spec/design.md#des-sys-02-펌웨어-모듈-구성--구현).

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

- 전압 ADC 핀은 NodeMCU-32S 기준[^adc-old]

실행 구조 (`main.cpp`의 `loop`가 차례로 돌림):

| 순서 | 작업 | 주기·조건 |
|---|---|---|
| 1 | 센서 상태 머신 | 막지 않음 |
| 2 | 터치 | 10ms, T_IRQ가 HIGH면 SPI를 읽지 않음 |
| 3 | 화면 갱신 | 1초 |
| 4 | HTTP 서버 | |
| 5 | 푸시 | |

- 워치독 5초

### 화면·터치 상태 머신

화면은 첫 터치로 켜지고 유지 시간 뒤 꺼짐 — 자세한 규칙은 [UI_DESIGN.md](UI_DESIGN.md) §5.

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
        Note over ESP: 마지막 폴링 시각 → 화면 "허브 OK"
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

---

## HTTP API 요약

GET 외는 토큰 필요 — 스키마 기준은 [design.md DES-NET-03](docs/spec/design.md#des-net-03-http-api--구현--스키마-단일-기준).

- 🔒 표시: `X-Auth-Token` 헤더 필요
- 토큰 생성: 처음 설정할 때
- 토큰 확인: 메뉴 › API 토큰
- 허브에 건네기: 메뉴 › API 토큰 **[허브 연결] 2초** (DEC-SEC-06)[^pair]

| 메서드 | 경로 | 설명 |
|---|---|---|
| GET | `/api/status` | 측정값 JSON (스키마 고정) |
| GET | `/api/info` | 기기 정보[^api-info] |
| GET / 🔒 POST | `/api/settings` | 설정 읽기·쓰기[^api-settings] |
| 🔒 POST | `/api/calibrate/co2` | SCD41 강제 보정 (400~2000ppm)[^api-frc] |
| 🔒 POST / DELETE | `/api/subscribe` | 이벤트 받을 허브 주소 등록·해제, 허브 시각 `time` |
| POST | `/api/pair` | 허브 연결 창이 열려 있을 때만 `{"token"}` 한 번, 아니면 403[^api-pair] |
| → 허브 | `POST /push` | 센서 오류·복구 이벤트 (`sensor_error`, `sensor_ok`) |

---

## 저장소 구조

펌웨어(`firmware/`), Edge 드라이버(`edge-driver/`), 문서(`docs/`) 세 덩어리.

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
    ├── cost.md        # 1대분 금액: 수작업 안 (v2) / PCB 보드 안
    ├── inventory/     # 부품 재고관리 페이지 (두 안의 BOM과 보유 수량)
    ├── project-log.md # 부품·구매·진행 이력
    ├── build-manual.md, wiring-harness.md  # v2 제작 매뉴얼·선 목록
    ├── pcb/           # PCB 보드 안 개념 설계
    ├── edge/          # capability 단위, 설치 방법
    ├── ui/            # 화면 그림, 시뮬레이터
    ├── wiring-*.svg   # 배선도: fritzing = 본 구성 전체 (gen_wiring_full.py) · nodemcu32s = bring-up. 옛 S3·ESP8266 그림은 old/wiring/
    ├── draft/         # 케이스 도면 출력 (폴드 판 초안 5, 포맥스 3T, NodeMCU-32S, v2/ = 현재 · v1/ = 보정 전): fold-panel-top·fold-panel-wiring·case-fold-assembly·case-sheet-layout(.svg/.dxf) ← gen_fold_case_draft.py, fit-coupon(.svg/.dxf) ← gen_fit_coupon.py, case-isometric.svg ← gen_case_isometric, case-views.svg ← gen_case_views.py. DWG는 ODA File Converter가 있을 때만
    ├── case-layout.svg  # 케이스 배치 한눈에 보기 (폴드 v2, gen_case_layout.py)
    └── old/case-layout/  # 이전 케이스 초안 3~5 (옛 S3, gen_case_layout*.py, 현재 기준 아님)
```

---

## 진행 상황

센서 3종·화면·허브 연동은 실물 확인, ZE07-CO·전원 실측·케이스·보정이 남음 — 요구사항별 상태는 [docs/spec/traceability.md](docs/spec/traceability.md), 이력은 [docs/project-log.md](docs/project-log.md).

확인한 것 (2026-12-04):

- NodeMCU-32S(클래식 ESP32)에서 센서 3종(SEN68·SCD41·SHT45)·화면·터치 동작
- SmartThings Hub v3에 Edge 드라이버 설치
- 앱으로 값 갱신·허브 시각 동기화·[허브 연결] 페어링
- 이 보드를 본 MCU 보드로 정함 (DEC-HW-14, ESP32-S3에서 변경)
- USB 업로드: BOOT 누른 채 EN → esptool `--before no_reset`
- OTA(`env:esp32_ota`): 2026-12-04 실물 확인 (두 번 성공, 틀린 토큰 거부)
- 시험: native 254개 (2026-12-04, 최신은 [릴리스 기록](docs/releases.md)), 드라이버 74개 통과[^tests-old]

- 펌웨어 리팩토링·용량 다이어트 완료 (2026-12-04)
  - 글꼴 서브셋으로 앱 약 1.2MB (bin 1.25MB, 새 앱 칸 68%)
  - 파티션 app 1.75MB × 2 + LittleFS 384KB로 바꿔 OTA 켬 (DEC-NET-07)

진행 중:

- 제작 매뉴얼 [docs/build-manual.md](docs/build-manual.md), 케이스 v2 본 가공은 2026-12-14 주문
- PCB 보드 안: 회로도 단계 ([개념 설계](docs/pcb/concept.md))

남은 것:

- ZE07-CO 연결
- 전원 실측 (보드 USB-C → 5V 핀 경로 포함)
- 케이스: 포맥스 CNC 폴드 판 초안 5 → ~~시험 조각~~ (끝) → v2 본 가공 (주문함) → 조립 (DEC-HW-13)
- 보정·24시간 시험

---

## 각주

[^spec]: 요구사항 REQ, 설계 DES(핀 배정·전류 분석·API 스키마), 결정 DEC, 추적표.
[^mcu]: 2026-12-04에 ESP32-S3-DevKitC-1-N8R8 → NodeMCU-32S로 바꿈 (DEC-HW-14).
[^ota]: 2026-12-04 리팩토링 4단계부터. 파티션 app 1.75MB × 2 + LittleFS 384KB. 올리는 법은 [docs/firmware-upload.md](docs/firmware-upload.md).
[^power]: 5V 2A 충전기 권장. 시험 단계는 보드 USB-C 포트로 급전. 배터리·충전·승압 회로는 2026-12-02 제외.
[^input]: PIR·조도·엔코더·배터리는 2026-12-02 제외.
[^excluded]: 2026-12-02 제외. 조도 VEML7700 (포토다이오드, I2C 0x10), 사람 감지 AM312 (PIR, GPIO), 배터리 MAX17048 (연료게이지, I2C 0x36).
[^ams-change]: 2026-12-03 LM1117 TO-220 → AMS1117-3.3 모듈로 변경.
[^ams-cap]: 모듈에는 세라믹 캡만 있음. 세라믹만이면 ESR이 너무 낮아 발진할 수 있음.
[^ze07-rx]: 수신 전용, ZE07 RXD 미연결.
[^nodemcu-history]: 처음엔 S3를 구하기 전 임시 시험 보드였음 (DEC-HW-12).
[^first-upload]: 설정은 유지, 그래프 기록은 지워짐.
[^case-old]: 옛 값 → 새 값 (2026-12-05, DES-HW-01). 폴드 판 초안 4 (2026-12-04): 판 1 왼쪽 아래에 보드를 세로로 붙이고 USB-C는 바닥 쪽, 그림의 보드 크기 약 26 × 52, USB-C 앵글 플러그를 바닥 구멍(약 13 × 8)으로 꽂고 케이블은 바닥 아래 양 다리 사이로 뺌, TFT는 판을 넣은 뒤 케이스 앞면에 볼트로 닮, 바깥 약 54 × 90 × 48.1 mm, 다리 포함 높이 약 105 mm. 당시 예정(보드 실측 후 판 1에 가로로 눕힘, 케이스 안쪽 폭 = 보드 길이 + 1 mm, USB-C는 옆벽 쪽 구멍, 다리 다시 검토)은 초안 5에서 반영. 2026-12-05 레인 5단으로 판 1 앞 공간이 늘어 깊이가 커짐.
[^stand8]: 2026-12-12 사용자 "높이 를 99가 아닌 100으로" → 스탠드 7 → 8 (옛 바깥 57 × 99 × 62.6). 높이 100은 보기 좋게 고른 설계 값 (DES-HW-11, 요구사항 상한 아님).
[^tft-plate]: 포맥스 3T. 양 옆벽 노치에 걸림 탭으로 위, 바닥 슬롯에 탭으로 아래를 잡음. 핀헤더 홈이 위로 열림 (깊이 18.5): TFT를 앞벽에 붙인 뒤 지지판을 핀 끝 뒤에서 걸림 탭을 옆벽 위 끝에 걸침 → 앞으로 당김 → 10 내림 (2026-12-12, ~~위에서 수직으로~~: 내려오며 핀과 부딪힘). ~~TFT는 M3 볼트 4 + 받침판 황동 인서트 (스페이서), 받침판째 밀어 넣음~~. 핀헤더 방향은 생성기 상수 `TFT_HEADER_UP`.
[^panels]: 앞벽·옆벽 ×2·바닥·뚜껑, Z판 ×3, TFT 지지판 (옛 받침판).
[^sheet-old]: 옛 값 → 새 값: 2T 약 58% → 60% (2026-12-05), 3T 64% (2026-12-09, 덧판 4), e954ac1 64% (28조각), v2 70% (2026-12-12, 덧판 8·받침 16) → 67% (깊이 줄고 받침 19) → 67% (받침판 홈 깊게, 덧판 4·받침 22). → 64% (판2 반전·조각 끌어올림, 보강판 4·받침 15 = 28조각, 2026-12-12 dad5157·e954ac1).
[^adc-old]: 옛 값 GPIO 4·5 (옛 ESP32-S3) → GPIO 34·35 (NodeMCU-32S, DEC-HW-14).
[^tests-old]: 옛 값 native 237개 → 254개 (2026-12-04 리팩토링 후).
[^hold]: CO2 보정 실행, Wi-Fi 설정 모드, API 토큰 재생성·허브 연결.
[^pair]: 2분 동안 `POST /api/pair`를 열어 토큰을 한 번 건넴. 앱에 직접 입력도 가능.
[^api-info]: 펌웨어 버전, 가동시간, 장비 ID, 센서 상태, SCD41 변종, 전압, 재부팅 원인, FRC 결과, 허브 연결, 마지막 팬 세정, 센서 통신 통계.
[^api-settings]: 화면 유지 시간·밝기·상시 켜기, 취침 모드(시간대·밝기), 시간대, 설치 고도, SEN68 온도 오프셋, 팬 세정 주기, 전압 보정, 경고 기준.
[^api-frc]: 202 응답 후 `/api/info`에서 결과 확인.
[^api-pair]: 허브 연결 창은 측정기 [허브 연결] 2초로 열리고 2분 유지.
