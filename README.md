# DIY 정밀 공기질 측정기 (ESP32 NodeMCU-32S + SmartThings Edge)

CO, CO2, PM1/2.5/4/10, VOC·NOx 지수, HCHO, 온습도를 재서 집 안 LAN으로 SmartThings 허브에 보내는 DIY 측정기.

- 자체 펌웨어 (PlatformIO + Arduino, ESPHome 안 씀) + 자체 **SmartThings Edge 드라이버** (Lua, LAN)
- 클라우드·인터넷 서비스 없음. 시각도 허브에서 받음 (NTP 안 씀)
  - 예외: 직결 빌드 (0.5.0)는 허브 없이 SmartThings 서버로 직접 보낼 수 있고, 직결일 때만 인터넷 시각 (NTP)을 씀 ([직결 안내](docs/st-direct-setup.md))
- 전원은 USB 5V 유선만[^power], 화면은 2.4" 터치 TFT, 입력은 터치만[^input]
- 요구사항·설계·결정의 기준은 [docs/spec/](docs/spec/README.md). 이 문서는 입구 요약

> ⚠️ **CO 경보기를 대체하지 않음**
> - 가스기기를 쓰는 곳에는 인증된 CO 경보기를 따로 설치
> - TVOC는 농도가 아니라 상대 지수, PM10은 PM2.5보다 덜 정확
>
> 🔒 **HTTP API와 OTA는 평문 HTTP** (TLS 없음, REQ-SEC-10)
> - 토큰 (= OTA 비밀번호)이 LAN 안에서 그대로 오감 → 신뢰할 수 있는 집 안 LAN에서만

## 두 안 한눈에

| | **수작업 안 (v2)** | **PCB 보드 안** (문서 표기: PCB판) |
|---|---|---|
| 상태 | 부품 보유, 케이스 가공 주문 (2026-12-14), **조립 전** | 회로도·2층 시험 배선 끝 (안 B3 b600f21, 센서 배치 안 A2 e196625), **주문 전** |
| 모양 | Z접기 판 3장에 모듈을 붙이고 선으로 이음 | PCB 한 장 (50.6 × 86): 앞면 화면·MCU·전원, 뒷면 센서 |
| 케이스 | 포맥스 3T, 바깥 57 × 100 × 62.6 ([주문 도면 v2](docs/draft/v2/) · [지금 도면 v3](docs/draft/v3/)) | 따로 새로 설계 (도면 전), 더 얇음 |
| 센서 전원 | AMS1117 모듈 1개 | 레귤레이터 3개 (레일 A·B·C) |
| 센서 | SEN68 · SCD41 · SHT45 · ZE07-CO | 같은 구성, 또는 SEN63C + SGP40 + ZE08 조합 |
| 연결 | 점퍼·케이블을 전원 레인에 꽂거나 납땜 | 커넥터 (QT·GH)와 소켓에 꽂음 |
| 직접 납땜하는 선 | 약 25가닥 | 0가닥 (부품만 PCB에 붙임) |
| **1대분 금액**[^cost] | **약 200,713원** (~~198,913원~~) | **약 219,242원** (~~218,453원~~ ~~219,043원~~ ~~207,284원~~) |
| 기준 문서 | [제작 매뉴얼](docs/build-manual.md) · [배선 하네스](docs/wiring-harness.md) · [제작 규칙](docs/spec/fabrication.md) | [PCB 개념 설계](docs/pcb/concept.md) · [BOM](docs/pcb/bom.md) · [PCB판 요구](docs/spec/requirements.md#11-pcb판-전용-pcb) |

- 공통: NodeMCU-32S, 펌웨어, 화면 설계, Edge 드라이버, spec의 공통 요구·설계
- PCB 보드 안은 v2를 대신하지 않음 ([적용 범위](docs/spec/requirements.md#적용-범위-v2--pcb판))

## 측정 항목과 센서

| 측정 | 센서 | 방식 | 연결 |
|---|---|---|---|
| PM1/2.5/4/10, VOC 지수, NOx 지수, HCHO | Sensirion **SEN68** | 광학 / MOX / 전기화학 | I2C |
| CO2 | Sensirion **SCD41** | 광음향 NDIR | I2C |
| 온도·습도 (대표값) | Sensirion **SHT45** | 디지털 | I2C |
| CO | Winsen **ZE07-CO** | 전기화학 | UART 수신 전용 |

- I2C 주소·핀은 [design.md DES-HW-03·04](docs/spec/design.md#des-hw-03-핀-배정-nodemcu-32s--구현)가 기준
- 연결·예열·보정·한계: [docs/sensors.md](docs/sensors.md). 제외한 센서는 각주[^excluded]

## 시스템 구성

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

- 허브가 30초마다 값을 읽고, 센서 오류·복구는 측정기가 바로 푸시
- 허브가 `/api/subscribe`로 주소와 시각을 넘김
- 전원 트리·펌웨어 모듈·화면 상태 머신·허브 시퀀스·Edge 구조 그림: [docs/architecture.md](docs/architecture.md)

## 빠른 시작

**펌웨어** (`firmware/`, 본 보드 NodeMCU-32S, COM8)

| 빌드 환경 | 용도 |
|---|---|
| `esp32` | 본 펌웨어, USB로 올림 (처음 한 번). 이전 화면 (ILI9341) |
| `esp32_ota` | 본 펌웨어, Wi-Fi로 올림 (`AQ_OTA_TOKEN` 필요) |
| `esp32_sensortest` | 화면 없이 센서 배선 점검 ([안내](docs/bringup-sensor-test.md)) |
| `esp32_i2cscan` | I2C 주소 확인 |
| `esp32_tfttest` | 화면 판별·터치 확인 |
| `esp32_st7789` · `esp32_st7789_ota` · `esp32_st7789_tfttest` | 위 셋의 이번 화면 (ST7789) 판: 칩 고정 + 색 반전 뒤집기, 기기 `aqmon-2d70`[^st7789] |
| `esp32_st24_nobt_ota` · `esp32_st24_nobt_st7789_ota` | 스마트싱스 직결 판 (허브 없이 SmartThings 서버로, 블루투스 없는 SDK 2.4.2), 이전 화면·이번 화면. 2026-12-31부터 두 기기 모두 `esp32_st24_nobt_ota` 하나 (화면 자동 판별), `_st7789_ota`는 예비. 연결 방식은 개발자 메뉴 (자동·허브·직결), 등록은 PC 도구 ([안내](docs/st-direct-setup.md)) |
| `native` | 하드웨어 없는 단위 테스트 (`pio test -e native`) |
| `render` | 실제 화면 코드(`src/display`)를 PC에서 그려 색·모양 검사 + PNG 저장 (`pio test -e render` → `firmware/.pio/render/`, 모음 `all.png`) |

- USB로 올리기: **BOOT를 누른 채 EN을 눌렀다 뗌** → `pio run -e esp32 -t upload` (esptool `--before no_reset`)
- 처음 한 번은 USB, 그 뒤는 OTA. 처음 보는 사람용 안내: [docs/firmware-upload.md](docs/firmware-upload.md)

**SmartThings**

- Edge 드라이버 시험·등록·허브 설치·앱 추가: [docs/edge/install.md](docs/edge/install.md)
- capability 단위: [docs/edge/capabilities.md](docs/edge/capabilities.md)
- 허브 없이 직결 (직결 빌드만): [docs/st-direct-setup.md](docs/st-direct-setup.md)

## 진행 상황 (2026-12-25)

- **확인함**: NodeMCU-32S에서 센서 3종 (SEN68·SCD41·SHT45)·화면·터치, Hub v3 연동·허브 시각·페어링, OTA
- **시험**: 펌웨어 native 391개 + render 5개 ([릴리스 기록](docs/releases.md)), Edge 드라이버 109개 통과
- **v2**: 케이스 가공 주문 (2026-12-14) → 받으면 조립
- **PCB 보드 안**: 시험 배선 끝, 거버·주문 전
- **남음**: ZE07-CO 연결, 전원 실측, 보정·비교 검증, 24시간 안정성 시험
- 요구사항별 상태: [traceability.md](docs/spec/traceability.md), 이력: [project-log.md](docs/project-log.md)

## 문서 지도

| 알고 싶은 것 | 문서 |
|---|---|
| 요구사항·설계·결정 (기준) | [docs/spec/](docs/spec/README.md): [requirements](docs/spec/requirements.md) · [design](docs/spec/design.md) · [decisions](docs/spec/decisions.md) · [traceability](docs/spec/traceability.md) |
| 핀 배정·I2C 주소·HTTP API | [design.md](docs/spec/design.md) DES-HW-03 · DES-HW-04 · DES-NET-03 |
| 구조 그림 (전원·배선·케이스·소프트웨어), 저장소 구조 | [docs/architecture.md](docs/architecture.md) |
| 화면 배치·터치 조작·경고 기준 | [UI_DESIGN.md](UI_DESIGN.md) |
| 센서 연결·예열·보정·한계 | [docs/sensors.md](docs/sensors.md), 데이터시트 [docs/datasheets/](docs/datasheets/README.md) |
| v2 만들기 (준비물·조립·시험) | [build-manual.md](docs/build-manual.md) · [wiring-harness.md](docs/wiring-harness.md) · [case-views.md](docs/case-views.md) |
| PCB 보드 안 | [concept.md](docs/pcb/concept.md) · [bom.md](docs/pcb/bom.md) · [solder.md](docs/pcb/solder.md) · [silk.md](docs/pcb/silk.md) |
| 1대분 금액·재고 | [cost.md](docs/cost.md) · [재고관리 페이지](docs/inventory/README.md) |
| 펌웨어 버전별 변경 | [releases.md](docs/releases.md) |
| 부품·구매·진행 이력 | [project-log.md](docs/project-log.md) |
| 실물 확인 기록·측정 | [VERIFY_LOG.md](docs/VERIFY_LOG.md) · [measurements/](docs/measurements/) |
| 교훈 정리 (목표·시행착오·오래 걸린 일·개선 제안) | [lessons-learned.md](docs/lessons-learned.md) |

## 각주

[^power]: 5V 2A 충전기 권장, 보드 USB-C 포트로 급전. 배터리·충전·승압 회로는 2026-12-02 제외.
[^input]: PIR·조도·엔코더·배터리는 2026-12-02 제외. 화면은 첫 터치로 켜지고 유지 시간 뒤 꺼짐.
[^cost]: 보유품 없이 전부 새로 산다고 보고, 묶음은 쓰는 만큼만 나눈 값. 충전기·케이블·배송비 제외. PCB 보드 안은 SEN68 + 보유 SCD41 모듈, PCB만 받아 직접 납땜. 자세히 [docs/cost.md](docs/cost.md).
[^st7789]: 같은 판매 모듈인데 칩이 달라 칩 ID를 못 읽음 (2026-12-23, DEC-HW-26). 어느 쪽인지는 [firmware-upload.md](docs/firmware-upload.md#한눈에-보기).
[^excluded]: 2026-12-02 제외. 조도 VEML7700 (포토다이오드, I2C 0x10), 사람 감지 AM312 (PIR, GPIO), 배터리 MAX17048 (연료게이지, I2C 0x36).
