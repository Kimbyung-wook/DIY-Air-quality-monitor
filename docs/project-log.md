# 프로젝트 기록 (부품·구매·진행 이력)

부품 목록(BOM)·구매처·구매 내역·브레드보드 조립·지난 진행 기록을 남기는 문서.
요구사항·설계·결정의 기준은 [`docs/spec/`](spec/README.md)이고, 옛 ID(HW-07, D-28, DEC-47 …)는 [id-map.md](spec/id-map.md)로 찾음.[^origin]

## 한눈에 보기

| 항목 | 지금 상태 | 자세히 |
|---|---|---|
| 1대 부품 값 | **162,040원** + 포맥스 판·CNC 가공비 (사용자가 따로) | [부품 가격](#부품-가격-2026-12-05-사용자-정리) |
| 실제 지출 (옛 계산) | 1차 합계 70,130원, 누계 147,130원 | [구매 내역](#구매-내역) |
| 남은 것 (값 미정) | 포맥스 2T 판·CNC 가공 (사용자가 따로), 황동 인서트·M3 볼트 | [부품 가격](#부품-가격-2026-12-05-사용자-정리) |
| 측정기 품목 아님 (값 안 셈) | USB-C 케이블, 5V 2A 충전기, 테이프 (양면 1T·천), 듀폰 케이블 | [부품 가격](#부품-가격-2026-12-05-사용자-정리) |
| 쓰지 않음 (2026-12-05) | USB-C 전원 브레이크아웃 → 보드 USB-C 포트만 (DEC-PWR-08) | [전원](#전원) |
| 센서 | SEN68 · SCD41 · SHT45 · ZE07-CO | [센서](#센서) |
| MCU·화면 | NodeMCU-32S (DEC-HW-14), 2.4" SPI TFT + 저항막 터치 | [MCU · 디스플레이](#mcu--디스플레이) |

진행 단계 (2026-12-04까지):

- 끝남: 부품 선정, 전원 설계 (USB 5V 유선), UI 설계, 펌웨어 코드, Edge 드라이버·허브 설치 (2026-12-03), NodeMCU-32S bring-up (TFT·터치·SHT45·SCD41·SEN68), 리팩토링·용량 다이어트 (2026-12-04)
- 남음: SCD41 진품 검증 나머지, ZE07-CO 연결, 전원 실측, 보정·비교 검증, 케이스 업체 도면, 24시간 안정성 시험
- 상세: [3. 진행 기록](#3-진행-기록-2026-12-04까지)

## 1. 부품 구성 (BOM)

센서 4종 + NodeMCU-32S + 2.4" 터치 TFT + USB 5V 전원부.

### 센서

| 측정 | 센서 | 방식 | 정확도 | 인터페이스 | 비고 |
|---|---|---|---|---|---|
| PM1/2.5/4/10, VOC 지수, NOx 지수, HCHO | Sensirion **SEN68** (SEN68-SIN-T) | 광학 / MOX / 전기화학 | PM ±(5µg/m³+5%) @0~100, HCHO ±20ppb 또는 ±20% | I2C 0x6B, 3.15~3.6V | 평균 약 75mA, 팬 내장 |
| CO2 | Sensirion **SCD41** (DFRobot SEN0536) | 광음향 NDIR | ±(50ppm+2.5%) @400~1000ppm | I2C 0x62, 3.3~5V | 평균 4mA 미만, ASC/FRC 보정 |
| 온도/습도 | Sensirion **SHT45** (Adafruit 5665) | 디지털 | ±0.1°C, ±1.0%RH | I2C 0x44 | 열원과 멀리 배치 |
| CO | Winsen **ZE07-CO** | 전기화학 | 분해능 0.1ppm, 0~500ppm | UART 9600(3V TTL), 전원 5~12V | 수명 3~5년, 대체: ZE03-CO |

제외한 센서 (2026-12-02):

| 측정 | 센서 | 방식 | 범위 | 인터페이스 | 소비 |
|---|---|---|---|---|---|
| 사람 감지 | AM312 미니 PIR | 초전형 적외선 | 약 3~5m | 디지털 출력, 2.7~12V | 수십 µA 수준 |
| 조도 | VEML7700 (Adafruit 4162) | 포토다이오드 | 0~약 12만 lux | I2C 0x10 | 수십 µA 수준 |

### MCU · 디스플레이

- **NodeMCU-32S**: 본 보드 (2026-12-04 결정, DEC-HW-14)
  - ESP-32S 모듈 = 클래식 ESP32, 4MB 플래시, PSRAM 없음, **USB-C 변형**, USB-UART CP2102/CH340 (DEC-HW-14)
  - 보유 중, bring-up 완료
  - 크기 실측 필요[^nodemcu-size]
  - OTA 켬 (2026-12-04, DEC-NET-07, 실물 확인 REQ-NET-14·SEC-04 → `docs/VERIFY_LOG.md`)[^mcu-ota]
  - 화면 8비트 색
  - 핀 `firmware/include/pins_nodemcu32s.h`
- ESP32-S3-DevKitC-1-N8R8: NodeMCU-32S로 대체, 구매하지 않아도 됨 (DEC-HW-14)[^s3]
- **2.4" SPI TFT 240×320 + 저항막 터치** (구매, 12,000원)[^tft-price]
  - 판매 표기 "ILI9341 ST7789 480*320 240*320 Drive, 터치 지원"[^tft-label]
  - 컨트롤러: 부팅 때 **RDDID(0x04)·RDDST(0x09)를 읽어 ILI9341/ST7789 자동 선택**[^tft-detect]
  - 터치: XPT2046 저항막으로 가정[^xpt]
  - 모듈 VCC는 레인 칸 4의 5V, 모듈 자체 레귤레이터 사용 (J1 열림 확인, DEC-PWR-07)[^tft-vcc-old]
  - LED(백라이트) 핀 처리는 [design.md DES-HW-05](spec/design.md) (AO3400 안 씀, 2026-12-02)
  - **터치가 유일한 입력** (2026-12-02, 엔코더 제외)
  - 터치 핀 (NodeMCU-32S): T_CS 33, T_IRQ 4, MISO 19[^touch-s3]
  - 처음 계획 (2.0" ST7789V, Waveshare)은 교체

### 전원

USB 5V 유선 전원 (2026-12-02 변경) → 레인 기판 5V → AMS1117-3.3 모듈 → 센서 3.3V 레일.

- **보드 USB-C 포트로만 급전** (DEC-PWR-08, 2026-12-05) → 보드 5V/VIN 핀 → 레인 기판 5V 레인
  - USB-C 전원 브레이크아웃은 쓰지 않음[^bo-old]
  - 충전기 **5V 2A 권장** (최소 1A)
- **AMS1117-3.3 모듈** → 센서 3.3V 레일 (SEN68, SCD41, SHT45) (DEC-PWR-06)[^ams-revert]
  - 장착: 앵글 핀헤더로 레인 칸 6에 세워 꽂음 (DEC-PWR-06)[^ams-mount-old]
  - 드롭아웃 약 1.0V → VIN 4.3V 이상 필요 (보드 5V 핀 4.7~4.9V, 실측 확인)
  - 정격 800mA, 센서 피크 약 320mA
  - 핀: 1 GND, 2 VOUT, 3 VIN, **탭 = VOUT** → 탭이 다른 금속·GND에 닿지 않게 함
  - 방열판 불필요 (평균 0.14W, θJA 약 45°C/W → 약 +6°C)
  - 출력 캡: 1000µF ×2 중 3.3V 단 1개 (일반 전해, DEC-PWR-05, 2026-12-05)로 ESR을 채워 발진 방지[^ams-cap]
  - 10µF 탄탈: 3.3V 잡음 실측에서 문제가 있을 때만 추가
- **시험 단계 (2026-12-02~)**: 별도 전원 입력 없이 **ESP32 보드의 USB 포트로 전체 급전**
  - 보드 5V 핀을 출력으로 써서 레인 기판 5V 레인 (AMS1117, ZE07)에 공급
  - 2026-12-04부터 NodeMCU-32S (USB-C 변형) → 보드 USB-C로 받고 5V/VIN 핀에서 꺼냄
  - 케이스 바닥 구멍으로 USB-C 앵글 플러그
  - USB → 5V 핀 경로 다이오드·전압 강하 실측 필요
- **전해 캡 (16V)**: **1000µF ×2** (레인 5V 단·3.3V 단, 2026-12-05, DEC-PWR-05)[^ecap]
  - 크기 Ø10.3 × 17.5 (실측)
  - 센서 보드에 100nF가 없으면 센서 쪽 VDD–GND에 100nF 추가
- 안 쓰는 부품: SS34, AO3400 (2026-12-02)
- 제외 (2026-12-02): bq24074 충전, U3V16F5 5V 승압, TPS63020 승강압, MAX17048 연료게이지, 18650 셀·홀더

### 부가 부품

- Adafruit SEN6x 브레이크아웃 (SEN68 1.25mm 6핀 변환)
- I2C 풀업 4.7kΩ ×2: 브레이크아웃에 있으면 생략[^pullup]
- 전압 측정 분압: 100kΩ 1% ×4, 100nF ×2 → 5V·센서 3.3V를 GPIO 34·35로 ([design.md DES-PWR-03](spec/design.md), 2026-12-02)[^vdiv-s3]
- 케이스: **폴드 판 초안 5** (DES-HW-01) → `docs/draft/fold-panel-top.svg`·`docs/draft/case-fold-assembly.svg` (생성기 `docs/gen_fold_case_draft.py`)[^case-v4]
- 제외 (2026-12-02)
  - PGOOD·CHG 풀업 10kΩ ×2 (배터리 회로 없음)
  - 로터리 엔코더 EC11[^ec11]

### 구매처 (2026-11 확인)

| 부품 | 구매처 | 값 | 비고 |
|---|---|---|---|
| SEN68 | DigiKey (재고 있음) | 1개 약 $56 | Mouser 약 $67. 일부 유통사는 MOQ 420개 → 피함 |
| SCD41 | **알리익스프레스 모듈로 구매 결정** | 약 1만원 | 불량·가품이면 대체[^scd41-alt] |
| SHT45 | 알리익스프레스 | 11,710원 | 사용자 가격 정리 (2026-12-05)[^sht45-shop] |
| ZE07-CO | Winsen 공식몰, Elecbee | 약 $16.5 | |
| TFT | 2.4" SPI 터치 TFT (구매) | 12,000원[^tft-price] | |
| AMS1117-3.3 모듈 (USB-C 전원 브레이크아웃은 안 씀, DEC-PWR-08) | 국내 쇼핑몰 | 각 수백~천원대 | |
| 10µF 탄탈 | | | 실측 후 필요할 때만 |

- TFT 이전 후보: Waveshare 2inch LCD Module (ST7789VW) $10.99

- SCD41 도착 후 검증 5단계
  1. I2C 0x62 확인
  2. `get_sensor_variant`(0x202F, 최신 펌웨어만 지원) 응답으로 SCD40/41/43 판별
  3. single-shot 측정 명령(0x219D, SCD41 전용, SCD40은 미지원)으로 SCD40 둔갑 여부 재확인
  4. 실외 10분 약 420ppm 안정
  5. 입김에 수천 ppm 반응
- "eCO2", ENS160, SGP30, CCS811 표기 상품: CO2를 실측하지 않음 → 제외
- 센서 절감 대안 (SEN65 + Dart WZ-S + MH-Z19C): 검토 후 보류 (부품표 시트 "대안 (센서 절감)" 탭)
- 부품 합계: 실제 지출은 '구매 내역' 누계 기준[^old-total]

### 부품 가격 (2026-12-05 사용자 정리)

측정기 **1대** 부품 값. '구매 내역'의 옛 값과 다르면 이 표가 기준.

- 사용자가 정리한 구매 가격을 1대 몫으로 나눔 (2026-12-05)
- 묶음으로 산 것: 1개 값 = 묶음 값 ÷ 개수

| 부품 | 1대 수량 | 1대 값 | 산 가격 (구매처) | 비고 |
|---|---|---|---|---|
| SEN68 | 1 | 78,348원 | 2개 156,696원 (DigiKey) | [^sen68-old] |
| SCD41 모듈 | 1 | 22,150원 | 22,150원 (알리) | |
| NodeMCU-32S | 1 | 13,880원 | 13,880원 (알리) | 본 보드 (DEC-HW-14) |
| 2.4" SPI TFT (터치) | 1 | 12,000원 | 12,000원 (알리) | [^tft-price] |
| ZE07-CO | 1 | 11,736원 | 11,736원 (알리) | |
| SHT45 | 1 | 11,710원 | 11,710원 (알리) | [^sht45-shop] |
| Adafruit SEN6x 브레이크아웃 | 1 | 8,961원 | 8,961원 (알리) | |
| AMS1117-3.3 모듈 | 1 | 1,008원 | 10개 10,080원 (쿠팡) | 센서 3.3V 레일 (DEC-PWR-06) |
| STEMMA QT 암-점퍼핀 수 200mm | 2 | 800원 | 1개 400원 (디바이스마트) | QT① → SCD41, QT② → 레인 소켓[^qt] |
| JST-GH 6핀 케이블 | 1 | 697원 | 10개 6,970원 (알리) | SEN68 ↔ 브레이크아웃 |
| 전해 콘덴서 1000µF 16V | 2 | 200원 | 각 100원 (알리) | 5V 1, 3.3V 1 (2026-12-05 결정) |
| 0.1" 암 핀헤더 1×6 | 5 | 550원 | 1개 110원 | 레인 5단 (GND·3.3V·5V·SCL·SDA) |
| 100kΩ 저항 | 4 | 0원 | 무료 | 분압 2조 (DES-PWR-03) |
| 세라믹 콘덴서 100nF | 2 | 0원 | 무료 | IO34·IO35 ADC (DES-PWR-03) |
| **합계 (값을 아는 부품)** | | **162,040원** | | 포맥스 판·CNC 가공비는 사용자가 따로 알려 줌 |
| 값 미정 | | | | 포맥스 2T 판·CNC 가공 (사용자가 따로), 황동 인서트·M3 볼트 |
| 측정기 품목 아님 (값 안 셈) | | | | USB-C 케이블, 5V 2A 충전기, 테이프 (양면 1T·천), 듀폰 케이블 (2026-12-05 사용자) |
| 1대에 안 씀 | | | | STEMMA QT 암-암 50mm 4개 7,200원 (디바이스마트), 470µF (각 100원)[^unused] |

### 구매 내역

2026-11-22 주문 기록 (옛 계산). 1대 부품 값은 위 '부품 가격' 표가 기준.

| 날짜 | 부품 | 가격 | 비고 |
|---|---|---|---|
| 2026-11-22 | ZE07-CO | 11,736원 | 도착 후 확인: 9600bps 주동 업로드 프레임 수신 |
| 2026-11-22 | SHT45 | 11,710원 | 도착 후 확인: I2C 0x44, 시리얼 넘버 읽기 |
| 2026-11-22 | SCD41 모듈 | 22,150원 | 예상(1만원)보다 비쌈. 도착 후 'SCD41 진품 검증' 5단계 |
| 2026-11-22 | Sen6x 브레이크아웃 보드 | 8,961원 | SEN68 1.25mm 6핀 변환 |
| 2026-11-22 | JST-GH 6핀 양쪽 커넥터 케이블 | 6,970원 | SEN68 ↔ 브레이크아웃 (GH = 1.25mm 피치)[^jst] |
| 2026-11-22 | 캐패시터 470µF / 1000µF (내압 16V) | 2,500원 | 레인 기판용[^cap-buy] |
| 2026-11-22 | 2.4" 터치 디스플레이 | 12,000원[^tft-price] | 표기 "ILI9341 ST7789 … 240*320", 터치 지원[^tft-log] |
| | **1차 합계** | **70,130원**[^first-sum] | |
| 2026-11-22 | SEN68 | 2개 156,696원 (1대 몫 78,348원)[^sen68-old] | 도착 후 확인: I2C 0x6B, 제품명·시리얼 읽기, 팬 소리. 핀 1·6 VDD, 2·5 GND 모두 연결 |
| 2026-11-22 | 18650 홀더 10개 | 2,000원 | 유선 전원으로 바꿔 사용 안 함 (2026-12-02) |
| 2026-11-22 | 18650 셀, 커넥터 | 보유 | 셀은 사용 안 함 (2026-12-02). 커넥터는 레인 기판 배선에 사용 |
| | **누계** | **147,130원** | 셀·커넥터 제외[^cum] |

### 선택하지 않은 대안 (참고)

| 대안 | 안 고른 이유 |
|---|---|
| SEN69C | CO2+HCHO 올인원이지만 CO2가 ±100ppm(열전도식)으로 부정확 |
| SEN66 + SFA40 | CO2 좋음 + 별도 HCHO 센서. SEN68+SCD41과 성능 유사 |
| mmWave 레이더 (LD2410 등) | 정지 상태 감지는 되지만 수십 mA 소모 → 배터리용 부적합 |
| 근접 센서 (VCNL4040, APDS-9960) | 감지 거리 10~20cm로 너무 짧음 |
| e-paper | 전력은 좋지만 갱신 느리고 흑백 → TFT 선택 |
| 택트 버튼 1개 | 누르는 시간만으로 조작하기 불편 → 로터리 엔코더로 변경[^tact] |
| 저가 Tuya N-in-1 센서, MQ 시리즈 | 추정값 위주 |
| 충전 A안 IP5310 Type-C 모듈 + 18650 2병렬 (5V 버스 방식) | USB 연결 감지 출력 없음, 셀 병렬 조건 까다로움 → B안 선택[^charge-a] |
| 배터리 B안 | 2026-11-22 확정 → 2026-12-02 유선 USB 전원으로 바꾸며 제외[^battery-b] |

## 2. 시제품 조립 (브레드보드, 기록, 옛 ESP32-S3·LM1117 기준)

지금 기준 조립은 [build-manual.md](build-manual.md). 아래는 브레드보드 2개에 MCU·센서를 나눠 꽂고 전원부만 납땜하던 옛 계획.

- 830홀 브레드보드 2개
  - 하나: ESP32-S3 DevKitC-1 (폭이 넓어 한쪽 핀만 꽂힘 → 2개에 걸치거나 한쪽은 점퍼로)
  - 다른 하나: 센서
- 점퍼만으로 되는 것
  - SHT45 (STEMMA QT 또는 2.54mm 헤더)
  - LM1117 TO-220 (2.54mm 핀이라 브레드보드에 바로 꽂힘, 출력 캡은 핀 가까이)
- 별도 커넥터 필요
  - SEN68: 1.25mm 6핀 → Adafruit SEN6x 브레이크아웃 사용
  - ZE07-CO: 핀 간격이 2.54mm보다 좁음 → 전용 소켓·브레이크아웃 또는 암 점퍼 개별 연결
  - TFT: 2.4" 모듈은 보통 2.54mm 핀헤더 (14핀: 디스플레이 9 + 터치 5) → 암 점퍼
- **전원부 (AMS1117 모듈, 캡)는 납땜** (레인 기판 단계), 신호선만 점퍼
- I2C 선은 짧게 (20cm 이내), 풀업 중복 여부 확인

## 3. 진행 기록 (2026-12-04까지)

작업 단계 순 체크리스트, 항목마다 날짜. 새 진행은 `CLAUDE.md` '진행 상황'에 요약하고 상세는 여기에 덧붙임.

- [x] 센서 조사 및 선정 (SEN68 + SCD41 + SHT45 + ZE07-CO)
- [x] 재고/구매처 확인
- [x] 전원 설계: 2026-12-02 유선 USB 전원으로 변경[^prog-battery]
  - 시험 단계는 ESP32 USB 급전 + LM1117 + 레인 기판 캡
- [x] 디스플레이 선정: 2.0" ST7789 TFT → 2.4" SPI 터치 TFT (2026-11-22)
- [x] 화면 켜기·밝기: 터치로 깨우기 (2026-12-02)[^prog-pir]
- [x] 부품 가격·성능 정리 (기타 소모품 제외)
- [x] 전원 아키텍처·장치별 전류 분석
- [x] 충전 모듈 결정 → 2026-12-02 제외[^prog-charge]
- [x] 설계 보완: PGOOD·CHG 핀(GPIO 6·7), `/api/subscribe` 이벤트 푸시, API 토큰·OTA 비밀번호, SCD41 고도·ASC, SEN68 온도 오프셋
- [x] README.md (배선도 SVG, 소프트웨어 구조 mermaid)
- [x] 부품표 시트 반영 (2026-11-22)[^prog-sheet]
- [ ] 부품 주문
  - 1차 주문 완료 (2026-11-22, '구매 내역' 참고)
  - 2차: SEN68·18650 홀더 구매, 셀·커넥터 보유 (2026-11-22)
  - AMS1117-3.3 모듈: 구매함 (쿠팡 10개 10,080원, '부품 가격' 표)
  - 남은 것 (2026-12-05 기준, '부품 가격' 표): 포맥스 2T 판·CNC 가공 (사용자가 따로), 황동 인서트·M3 볼트
  - 측정기 품목 아님 (값 안 셈): USB-C 케이블, 5V 2A 충전기, 테이프 (양면 1T·천), 듀폰 케이블[^prog-consumables]
  - ESP32-S3는 필요 없음 (2026-12-04, DEC-HW-14)[^prog-s3]
  - USB-C 전원 브레이크아웃은 안 씀 (2026-12-05 결정, DEC-PWR-08)
  - SS34·AO3400 안 씀
- [ ] SCD41(알리) 진품 검증
- [ ] 브레드보드 배선, I2C 스캔 (0x44, 0x62, 0x6B 확인)
  - [x] I2C 스캔·식별 펌웨어 `env:i2cscan` (`src/bringup/i2c_scan.cpp`) (2026-11-22)
    - 풀업·버스 붙잡힘 점검과 9펄스 복구, 주소 스캔, 5초 반복
    - 읽기 전용 ID 확인: SHT45 시리얼, SCD41 시리얼·변종, SEN68 제품명·시리얼, VEML7700 ID, MAX17048 버전·전압
    - 도우미 `lib/i2c_check` native 테스트 10개
    - 실행: `pio run -e i2cscan -t upload` → `pio device monitor -e i2cscan`
  - [x] 2026-12-01 도착: 2.4" 터치 TFT, SCD41 모듈, SEN68
  - [x] 화면 bring-up 펌웨어 `env:tfttest` (`src/bringup/tft_touch_test.cpp`) (2026-12-01)
    - I2C 탭: 스캔 결과·SCD41 변종·SEN68 제품명을 화면에
    - 터치 탭: 점 찍기, raw 값, T_IRQ, 4점 보정 → NVS 저장
    - 패널 탭: ILI9341/ST7789 판별 결과, 색 막대·계조, 백라이트 PWM 단계
    - 터치가 안 되면 BOOT 버튼으로 탭 이동, BOOT 2초 = 보정
    - 색 보정 플래그 `-DAQ_TFT_INVERT_FLIP=1`, `-DAQ_TFT_BGR=1` 추가
    - 빌드 성공, 실물 미확인
  - [x] USB 전원만 쓰는 시험 배선도 `docs/wiring-bringup.svg` (2026-12-01)
    - ESP32 3V3 → TFT·SCD41·SEN68, 5V 핀 미사용, 네이티브 USB 포트
    - 2026-12-03: SHT45(3V3)·ZE07-CO(5V 핀, TXD → IO16) 추가, AMS1117 없이 쓰는 임시 구성
  - [ ] 실물 확인: `[tft]` 판별 로그, 색, 터치 보정값 8개 기록, SCD41 변종이 SCD41인지, SEN68 제품명
  - [x] NodeMCU-32S + SEN68 (2026-12-03)
    - 처음 스캔에 안 보임 → 케이블·전원 다시 연결 뒤 동작 (사용자 확인 "이제 다 잘 되")
    - `/api/info` `sen68_product` "SEN68", 센서 상태 sen68·scd41·sht45 ok, ze07 missing (미연결)
  - [x] NodeMCU-32S 본 펌웨어 화면 (2026-12-03, 사용자 확인)
    - 상태바 Wi-Fi·허브 아이콘·시계·"4.97V(5V)" (DEC-UI-28·30)
    - 값 기준선 정렬 뒤 메인 구성 선택 모드 (DEC-UI-32) "잘 보여"
    - 업로드만 하고 화면 확인 말씀 없음: 그래프 10분·눈금 (DEC-UI-31), 상태바 아이콘 바로 가기·Wi-Fi MAC (DEC-UI-33)
  - [x] NodeMCU-32S + SHT45 + SCD41 (2026-12-03)
    - 처음엔 SDA·SCL 둘 다 LOW (센서 전원 미연결) → 전원 다시 연결 뒤 확인
    - `esp32_tfttest` I2C 스캔: 0x44 SHT45 (시리얼 14C76941), 0x62 SCD41 (시리얼 586DD9073BA9, **변종 SCD41 0x1441** → 진품 검증 1·2단계 통과)
    - 본 펌웨어 `env:esp32` 업로드: 자동 리셋으로 다운로드 모드 진입이 안 됨 → BOOT 누른 채 EN → 다운로드 대기 → esptool `--before no_reset`으로 기록
    - 부팅 로그: 8비트 화면 버퍼 사용, 패널 ILI9341 (RDDST 0x6100), LittleFS OK, Wi-Fi 설정 모드 AP `AQMON-F9D0`, SHT45·SCD41 상태 Ok
    - 화면에 CO2·온습도 표시 확인 (사용자). SEN68·ZE07 미연결
  - [x] NodeMCU-32S 실물 (2026-12-03, COM8 CP2102)
    - `esp32_tfttest` 업로드 → 배선 바로잡은 뒤 TFT 표시·XPT2046 터치 동작 확인 (사용자 확인)
    - I2C 탭은 5초마다 다시 그려 깜빡임 (정상, 센서 미연결)
    - 첫 업로드 뒤로는 자동 다운로드 모드 진입이 안 됨 → BOOT 버튼 누른 채 업로드
    - 컨트롤러 판별 결과·색은 아직 미확인
  - [x] NodeMCU-32S(ESP-32S, 클래식 ESP32) 임시 시험 (2026-12-03, DEC-HW-12)
    - 핀 `include/pins_nodemcu32s.h`: I2C 21·22, SPI 18·23·19, TFT CS 27·DC 26·RST 25·BL 32, 터치 CS 33·IRQ 4, ZE07 RX 16, ADC 34·35
    - 빌드 `env:esp32` (본 펌웨어, huge_app 3MB, OTA 없음, 화면 버퍼 8비트 색)·`esp32_i2cscan`·`esp32_tfttest`
    - 배선도 `docs/wiring-nodemcu32s.svg`
  - [x] 임시 시험 배선도 `docs/wiring-nodemcu.svg` (2026-12-01)
    - NodeMCU v3 ESP8266 + TFT + SCD41 + SEN68 + ZE07-CO, USB 전원만
    - 핀 배정 표(ESP32-S3)와 별개 (`include/pins_nodemcu.h`)
    - I2C D2/D1, SPI D5/D6/D7, TFT CS D8·DC D3, 터치 CS D0, ZE07 TXD → D4 (SoftwareSerial)
    - **TFT VCC ← VU(5V)**: 모듈 LDO 662K 있고 J1 열림일 때만, 아니면 3V
    - TFT RESET·LED → 3V, T_IRQ 미연결, ZE07 Vin ← VU(USB 5V)
  - [x] NodeMCU 시험 펌웨어 `env:nodemcu` (`src/bringup/nodemcu_test.cpp`, espressif8266 4.2.1) (2026-12-01)
    - 측정 탭: CO2·PM2.5 등급, PM1/4/10, HCHO, VOC/NOx, CO, SEN68·SCD41 온습도, 센서 상태
    - I2C 탭, 터치 탭 (보정 EEPROM 저장), 패널 탭
    - Wi-Fi 끔, SCD41 기본 5초 주기 (시험용), SEN68 시작만 (끄지 않음)
    - 5초마다 시리얼 `[val]`·`[cnt]` 로그
    - SEN68·SCD41 응답 해석 `lib/sensirion_data` native 테스트 7개
    - 빌드 성공 (플래시 86%), 실물 미확인
    - 실행: `pio run -e nodemcu -t upload` → `pio device monitor -e nodemcu`
  - [x] NodeMCU **A0 전압 기록** (2026-12-02)
    - VU(5V) → 초록 DIP LED → A0 (보드 분압 220k+100k로 전류 약 10µA, 또는 LED 대신 270kΩ)
    - 1ms 샘플, 측정 탭에 1초 평균·최저 표시
    - 5초마다 `[vbus]` 로그 (평균/최저/최고/raw, 부팅 후 최저)
    - 시리얼 `v<실측 전압>` = 오프셋 보정 (EEPROM 저장), `o` = 보정 해제
    - 빌드 성공, 실물 미확인
    - A0–GND 약 320kΩ인지 실측 필요 (`-DAQ_A0_FULL_SCALE_V`로 풀스케일 조정)
- [ ] 센서별 단독 읽기 테스트
  - [x] 센서 드라이버 `lib/sensors` (2026-12-03, **실물 미확인**)
    - I2C·UART 추상화 (`bus.h`) + 가짜 버스 (`fake_bus.h`)
    - 막지 않는 상태 머신
      - SEN68: 제품명·시리얼·온도 오프셋·연속 측정·상태 레지스터, 측정 안 끔, 팬 세정 안 함 (→ requirements HW-07)
      - SCD41: stop → 고도 → ASC 켜기 → 시리얼·변종 → 저전력 30초, FRC는 측정 3분 뒤만·보정량 반환, ASC 기간은 기본값 (→ HW-06)
      - SHT45: 고정밀·시리얼
      - ZE07: 5초 무응답·예열 3분
    - 상태 Missing/Warmup/Ok/Error, 3번 실패, 9펄스 복구 (HW-08)
    - `SensorHub`: Readings, `scanI2c()`, 상태 변화 콜백
    - Arduino 어댑터 `src/sensors/arduino_sensors.h` (`setupSensors()`), `env:nodemcu`가 SensorHub 사용
    - native 테스트 `test_sensors` 26개 통과
    - API는 `docs/dev-split.md` §2
- [x] 입력 장치 변경: 택트 버튼 → 로터리 엔코더 EC11 (GPIO 15·18·4) (2026-11-22)
- [x] `firmware/` PlatformIO 프로젝트 생성 (espressif32 7.1.3, native 테스트 환경) (2026-11-22)
- [x] ZE07-CO UART 파서 + native 단위 테스트 15개 통과 (2026-11-22). 실물 센서로는 미검증
- [x] 로터리 엔코더 디코더 + native 단위 테스트 19개 통과 (2026-11-22)
  - 상태표·PCNT 카운트 변환, 버튼 시간 분류
  - 실물 엔코더로는 미검증 (회전 방향·디텐트당 카운트 확인 필요)
- [x] 디스플레이 UI 설계 (2026-12-02, `UI_DESIGN.md` 참고)
  - 메인: 상태바 5V, CO2·PM2.5 큰 타일 + 작은 타일 8개, 메뉴 버튼
  - 타일 → 항목별 그래프: 1시간/24시간/30일, 평균선 + 최소~최대 띠, 기간 평균/최대/최소
  - 메뉴: 센서 값, I2C 스캔, Wi-Fi, 화면, CO2 보정, 고도, API 토큰, 기기 정보
  - 터치 조작 규칙, 전압 측정 (GPIO 4·5 분압), 그래프 기록 LittleFS 저장
  - 픽셀 UI 시뮬레이터 `docs/ui/simulator.html` (마우스로 터치 시험, 실물 글꼴 efontKR·FreeSansBold 비트맵 `fonts.js` ← `gen_fonts.py`)
  - PNG 생성 `docs/ui/render_ui_images.py` (이전 PC 글꼴 비교 샘플 `docs/ui/before_pc/`)
  - 메인 값 FreeSansBold18pt 확정
- [ ] UI 구현
  - [x] 엔코더 → 터치 입력 전환 (2026-12-02, **실물 미확인**)
    - 제스처 `lib/touch`: 탭·좌우 스와이프·위아래 끌기·반복·2초 누름, native 테스트 14개
    - 메뉴 상태 머신 `lib/ui/menu`: 터치 이벤트 + 터치 영역 (`touch_layout.h`, 시뮬레이터와 같은 좌표)으로 다시 작성, 테스트 25개
    - 경고·위험 판정 `lib/ui/alert`: §4.2 기본값, 히스테리시스 2%, 테스트 5개
    - 메인: 2열 5행 (FreeSansBold18pt, 경고 주황·위험 빨강)
    - 항목별 그래프: 4시간 1분 평균, 눈금·기준선, 좌우로 항목 이동
    - 메뉴: 센서 값 스크롤, Wi-Fi, 화면, CO2 보정 [실행] 2초, 설치 고도, API 토큰 [재생성] 2초, 기기 정보
    - `main.cpp`: XPT2046을 10ms마다 읽음 (T_IRQ 확인), 꺼진 화면의 첫 터치는 켜기만, 보정값은 env:tfttest가 NVS에 저장한 값 사용
    - 삭제: `lib/encoder`·`test/test_encoder`·엔코더·PIR 핀
    - native 100개 통과, esp32s3·tfttest·nodemcu·i2cscan 빌드 성공
  - [x] 통합 2차 (2026-12-03, **실물 미확인**)
    - 상세는 `UI_DESIGN.md` §8
    - 그래프 1시간/24시간/30일 3단 기록 (평균·최소·최대 띠, `lib/history`), LittleFS `/h24.bin`·`/h30.bin`
    - 경고 기준 표·편집 (조건 4종, 저장 검사)
    - I2C ID 스캔 (드라이버 `scanI2c()`), 센서 값 raw 열
    - 전압 ADC (`lib/power_monitor`, 분압기 없으면 "--", `-DAQ_HAS_VSENSE=1`로 켬)
    - 설정 NVS (`lib/settings` TLV·CRC·쓰기 지연, AES-GCM 암호화)
    - 메뉴 터치 보정 (BOOT 2초도)
    - 백라이트 고정 플래그 `AQ_BACKLIGHT_PWM=0`이면 밝기 숨김
    - Wi-Fi·토큰 재생성·FRC 실제 실행
    - 플래시 절약으로 efontKR 24·16굵게·10굵게 뺌 (UI_DESIGN D-28)
    - native 179개 통과, esp32s3 빌드 성공 (플래시 77.7%, RAM 19.2%)
- [ ] TFT 화면 표시, PIR·조도 제어
  - [x] 화면 로직 (`lib/ui`) + native 테스트 21개 통과 (2026-11-22)
    - 등급, lux→밝기 곡선, 완만한 전환, 화면 켜짐 타이머·취침 모드·USB 상시 켜기, 값 형식
  - [x] 메인 화면 그리기 (`src/display`, LovyanGFX 1.3.0, PSRAM 스프라이트, efontKR) + esp32s3 빌드 성공 (2026-11-22). 실물 화면으로는 미확인
  - [x] ILI9341/ST7789 부팅 시 자동 판별 + 판별 규칙 native 테스트 3개 (2026-11-22)
  - [ ] 2.4" 모듈 도착 후: 시리얼 `[tft]` 로그로 판별 결과 확인, 색 반전·백라이트 구동 방식 확인, 글자 배치 확인, 백라이트 전류 측정
  - [x] 화면·메뉴 상태 머신 (`lib/ui/menu`) + 그래프 이력 링 버퍼 (`lib/ui/history`, 1분 × 240점 = 4시간) + native 테스트 22개 (2026-11-22)
  - [x] 상세·그래프·센서 상태·설정 메뉴 화면 (2026-11-22, 실물 미확인)
    - 길게 누르는 중 안내 ("떼면: … / 계속 누르면 Wi-Fi 초기화 n초")
    - esp32s3 빌드 성공
  - [x] 설정값 NVS 저장, FRC·Wi-Fi 설정 모드 실제 연결 (2026-12-03, 실물 미확인)
  - [x] VEML7700 lux 확인: 조도 센서 제외로 할 일 없음 (2026-12-02)[^prog-veml]
- [ ] 전원 확인 (실측 필요)
  - 5V 레인 전압 강하 (Wi-Fi 송신·SCD41 측정 순간)
  - AMS1117 발열
  - 3.3V 잡음·발진 여부 (30mV p-p, 넘으면 10µF 탄탈 추가)
  - 5V 전류
- [ ] 통합 펌웨어 + HTTP API + mDNS
  - [x] 코드 (2026-12-03, **실물 미확인**: 폰 캡티브 포털, Edge 드라이버와 실제 연결)
    - `main.cpp`가 SensorHub 연결 (고도·오프셋, 상태 변화 → `sensor_error` 푸시)
    - Wi-Fi STA + 설정 모드 AP `AQMON-XXXX` (캡티브 포털, 자격 증명 있으면 10분 뒤 닫힘, 재연결 10→120초)
    - 설정 모드 AP: WPA2 + 무작위 숫자 8자리, 화면에 비밀번호·Wi-Fi QR 1분 표시 (탭하면 다시 1분, UI_DESIGN D-26)
    - mDNS `aqmon-xxxx` `_aqmon._tcp` TXT `id`·`fw`
    - HTTP API (`lib/api`, ArduinoJson 7.4.3, 토큰 상수 시간 비교)
    - 이벤트 푸시 1회 재시도 (센서 복구 때 `sensor_ok`도)
    - 허브 시각 (`/api/subscribe` `time`, NTP 안 씀), OTA, 워치독
    - NVS 비밀값 암호화 층 `lib/secure_store`
    - native 테스트 test_api 10·test_net 14·test_secure_store 5 (전체 188개 통과, esp32s3 플래시 77.9%)
- [ ] Edge 드라이버 (검색, 폴링, 동작 즉시 전달, capability, 커스텀 capability)
  - [x] 드라이버 코드 `edge-driver/` (2026-12-03, **허브·실물 미확인**: `st.mdns` 응답 형식, 프로필 서버 검증은 업로드 때)
    - mDNS `_aqmon._tcp` 검색[^prog-mdns]
    - `/api/status` 폴링 (preference 주기, 기본 30초), cosock TCP 직접 HTTP (`src/aq/httpwire.lua`, chunked 지원)
    - 허브 push 서버 (`POST /push`, 보낸 IP로 기기 찾고 즉시 폴링), push `sensor_error`·`sensor_ok` 모두 즉시 폴링
    - `/api/subscribe` 등록: init·토큰 변경·허브 IP/포트 변경·1시간마다, 허브 시각 `time` = `os.time()` 같이 보냄 (2024년 전이면 뺌, DEC-47)
    - 3회 연속 실패 → 오프라인, 2회 실패 → mDNS로 IP 재검색, null 값은 건너뜀
    - 커스텀 capability VOC 지수·NOx 지수·센서 상태 (`capabilities/`, 네임스페이스는 `tools/set_namespace.py`로 바꿈)
    - capability 단위 공식 정의로 확인 → `docs/edge/capabilities.md` (먼지는 정수·`μg/m^3`(U+03BC), HCHO는 ppb 없음 → ppm 변환)
    - 가짜 장치 `tools/fake_device.py`
    - 시험 `python edge-driver/tests/run_tests.py` (lupa Lua 5.3) 74개 통과 (2026-12-05 실행)[^edge-tests]
    - `edge:drivers:package --build-only` 성공
  - [x] 커스텀 capability 등록 (네임스페이스 `towerbrook05775`) → 채널 "BwHome Device Driver" → 허브 설치 (2026-12-03)
    - 드라이버 이름 `BwAQM10in1 Air Quality (LAN)`, 기기 모델 `BwAQM10in1`
- [x] 허브 설치 및 앱 연동 (2026-12-03, NodeMCU-32S 임시 보드 192.168.0.25)
  - 앱 기기 추가, 30초 폴링으로 CO2·PM·온습도 값 갱신 확인
  - 고침: 저장 IP 없으면 mDNS 재검색 (bdfe86a)
  - 고침: push 서버 `reuseaddr` 허브 거부로 구독이 안 되던 문제 → 구독·허브 시각 동기화 확인, 재부팅 44초 만에 재구독 (70b57eb)
  - [허브 연결] 2초 페어링으로 API 토큰 전달 성공 (사용자 확인)
- [x] 본 MCU 보드 결정 (2026-12-04, 사용자 결정, DEC-HW-14): ESP32-S3-DevKitC-1-N8R8 → **NodeMCU-32S** (USB-C 변형)
  - 이유: 이미 bring-up·허브 연동까지 동작, 케이스 초안 (`fold-panel-top.svg`·`case-fold-assembly.svg`)도 이 보드 기준
  - 핀 배정 기준은 `pins_nodemcu32s.h` (design.md DES-HW-03), 빌드 `env:esp32`
  - 남은 영향: OTA는 2026-12-04 켬·실물 확인 (DEC-NET-07)[^dec14-ota], PSRAM 없음 (8비트 색·내부 RAM), 남는 핀 13·14·17·36·39뿐, 전압 ADC 34·35 정확도, USB-C → 5V 핀 경로·보드 LDO·보드 크기 실측
  - 옛 S3 배선도 (`wiring-fritzing.svg`·`wiring-bringup.svg`)와 케이스 초안 3~5는 그대로 둠
  - 펌웨어 코드·주석은 아직 "임시 시험 보드" 표현 (문서만 갱신)
- [x] 펌웨어 갱신 방식 (2026-12-04, 사용자, DEC-NET-07)
  - 업로드: **BOOT 누른 채 EN → esptool `--before no_reset`** 버튼 방식 (자동 리셋 회로는 고치지 않음)[^prog-ota]
  - 이후 아래 용량 다이어트 계획에서 "4단계 OTA 켜기"가 승인되어 2026-12-04 OTA를 켬 (4a1fbda), 실물 확인 REQ-NET-14·SEC-04 (`docs/VERIFY_LOG.md`)[^ota-plan]
- [x] 펌웨어 가독성·효율화 리팩토링 + 용량 다이어트 (2026-12-04 계획 승인·완료, 기기 확인 전)
  - 나눔: A 버그 수정 · B 시험 보강 · C 구조 정리 · D 효율(용량)
  - 용량 다이어트 4단계: 파티션을 app 1.75MB × 2 + LittleFS 384KB로 바꿔 OTA를 켬
  - 1단계 (80fc630): 용량 측정 도구 `firmware/tools/size_report.py`, 기준 용량 `docs/measurements/2026-12-04-firmware-size.md`
    - env:esp32 리팩토링 전 2,657,344 B = 3MB 칸의 84.5%, efontKR 글꼴 약 1,445 KB = 55.7%
  - 결과 (2026-12-04, 커밋 80fc630 ~ 7c9bf72, push 전)
    - A 버그 7건 (8afae10)
    - B 안전망 시험 (3584807)
    - C1 `include/board.h` (0d49ebd)
    - 2단계 한글 글꼴 서브셋 405자 1.48MB → 55KB (0520019)
    - D3·D4 기록 정리·그래프 기록 uint16 (RAM 54.9KB → 27.9KB, 350757d)
    - 4단계 OTA 켜기: 파티션 app 1.75MB×2 + LittleFS 384KB, `env:esp32_ota`, 업로드 안내 `docs/firmware-upload.md` (4a1fbda)
    - C2~C9 구조 정리: screens.cpp 분할, 설정 필드 표, 메뉴 표, SEN68·SCD41 드라이버, `src/app/`
    - D1·D2·D5·D6·D7 효율: 푸시 타임아웃 1.1초, 포털 버퍼 힙, API 본문 2048B 제한
  - 숫자 (단계별 표 `docs/measurements/2026-12-04-firmware-size.md`)
    - env:esp32 bin 2,657,344 B (3MB 칸 84.5%) → 1,247,840 B (새 1.75MB 칸 68.0%)
    - 정적 RAM 63,272 → 59,696 B
    - native 시험 214 → 254개, 8개 env 빌드 성공
  - 남은 것
    - 기기 확인 (`docs/measurements/2026-12-04-device-checklist.md`, 첫 업로드는 USB + BOOT/EN, 파티션이 바뀌어 그래프 기록 지워짐)
    - D8 부분 화면 갱신은 실측 뒤 결정
    - 센서 푸시 `ts` 의미 (가동 초 vs epoch) 미결
- [ ] 보정 및 비교 검증
- [ ] 케이스 설계 (통풍, SHT45 분리)
  - [ ] 포맥스 CNC 업체 도면 (DEC-HW-13, 2026-12-04 결정)
    - 순서: 부품 실측 → 부품별 3면도 + 등각도 → Z접기 포맥스 판 도면 → 케이스 판 도면[^prog-fold]
    - 가공 최소화, 끼워맞춤·판 사이 배선 구멍만
    - [x] 초안 1~4 (2026-12-04, 실측 전)[^prog-draft]
      - `docs/draft/fold-panel-top.svg`: Z접기 판 펼친 평면도 (부품면 위)
      - `docs/draft/case-fold-assembly.svg`: 부품 뺀 케이스 끼움 (평면·정면·측면 단면, 귀·노치 상세)
      - 생성기 `docs/gen_fold_case_draft.py`
      - design.md DES-HW-01이 초안 4를 현재 기준으로 가리킴 (옛 `case-layout*.svg`는 이전 초안)
    - [x] 폴드 판 초안 5 (2026-12-04, DEC-HW-13 초안 5 보충)
      - 부품 치수를 `docs/parts` 공식·실측 값으로
      - NodeMCU-32S 가로 → 안쪽 51 × 86 × 50.3, 바깥 55 × 90 × 52.3, USB-C는 왼쪽 옆벽 구멍 12.8 × 6.9 (플러그 몸통 가정), 다리·바닥 USB 구멍 없앰
      - SEN6x 브레이크아웃 자리
      - 감압식 터치용 TFT 받침판 (귀 + 아래 혀, 핀헤더 위 유지, 앞벽은 창만)
      - 생성기가 깊이 쌓기·겹침 검사 (경고 0)
  - [x] 내부 배치도 **초안 4 (세로)** `docs/case-layout-v4.svg` (2026-12-02)[^prog-v4]
  - [x] (대안) 내부 배치도 초안 3 (가로) `docs/case-layout.svg` (2026-12-02)[^prog-v3]
  - [x] (대체됨) 초안 2 (2026-12-02, 배터리 포함)[^prog-v2]
  - [x] (대체됨) 초안 1[^prog-v1]
  - [ ] 실물 치수 재기 → 생성기 상수 수정 → CAD[^prog-measure]
- [ ] 24시간 이상 안정성 테스트, 5V 전류 측정

## 각주

[^mcu-ota]: 옛 기록: OTA 없음 (앱 3MB 한 칸) → 2026-12-04 파티션 app 1.75MB×2 + LittleFS 384KB로 OTA 켬 (DEC-NET-07).
[^dec14-ota]: 결정 당시 기록: OTA 없음 (REQ-NET-14 미결).
[^ota-plan]: 옛 기록: OTA를 켤 예정 (REQ-NET-14·SEC-04는 그때까지 미충족).
[^sht45-shop]: 옛 구매처 메모: 디바이스마트 (Adafruit 5665).
[^edge-tests]: 2026-12-03 기록은 62개 통과 (장비 2대 동시 검색, 허브 시각 포함).
[^origin]: 2026-12-03 `CLAUDE.md`에서 옮긴 이력. 새 진행은 `CLAUDE.md` '진행 상황'에 요약하고 상세는 여기에 날짜별로 덧붙임.
[^nodemcu-size]: Ai-Thinker 데이터시트 25.4 × 48.26 mm는 Micro USB 원판 기준.
[^s3]: USB-C. N8R8은 Octal PSRAM이라 GPIO 35~37 사용 불가. 2026-12-04 NodeMCU-32S로 대체 (DEC-HW-14).
[^tft-price]: 옛 값 6,103원 → 12,000원 (2026-12-05 정리).
[^tft-label]: 여러 모델 묶음 표기. 2.4"는 240×320.
[^tft-detect]: MISO 필요. 판별 실패 시 ILI9341. `-DAQ_TFT_FORCE_*`로 강제.
[^xpt]: 핀헤더에 T_CLK·T_CS·T_DIN·T_DO·T_IRQ가 있으면 맞음.
[^touch-s3]: 옛 S3 기준은 T_CS 21, T_IRQ 39, MISO 8.
[^ams-revert]: 2026-12-03 LM1117 TO-220에서 AMS1117-3.3 모듈로 되돌림 (DEC-PWR-06).
[^ams-cap]: 모듈에는 0805 세라믹 캡만 있음. 저ESR 고분자 캡은 안 됨. 옛 값: OUT 패드 옆 470µF 일반 전해 → 1000µF ×2 중 3.3V 단 1개 (2026-12-05, DEC-PWR-05).
[^ecap]: 옛 값: 470µF Ø8 ×5 (16V) — 5V 입력 2개 (2026-12-03 1000µF에서 변경, DEC-PWR-05), AMS1117 출력 1개, SEN68 쪽 1개, SCD41 옆 1개, 각 지점 100nF 세라믹 → 2026-12-05 1000µF ×2 (DEC-PWR-05).
[^pullup]: 중복 시 총 저항 확인 → [design.md DES-HW-04](spec/design.md) 풀업 계산 참고.
[^vdiv-s3]: 옛 S3 기준은 GPIO 4·5.
[^case-v4]: 옛 기준: **세로 배치 초안 4** `docs/case-layout-v4.svg`, 바깥 약 55×91×61mm + 받침 12mm, TFT·ESP32·SEN68 모두 세로. 이전 가로 조약돌형 초안 3 (85×95×49)은 `docs/case-layout.svg`.
[^ec11]: 택트 버튼 대체로 넣었다가 케이스 소형화로 뺌. 입력은 터치.
[^scd41-alt]: element14 코리아 (DFRobot SEN0536, $58.90). SparkFun SCD41 보드는 단종.
[^old-total]: 예전 계산 (약 25만 6천원)은 배터리·충전·PIR·조도 부품 포함.
[^sen68-old]: 옛 기록 1개 75,000원 → 2개 156,696원, 1대 몫 78,348원 (2026-12-05 정리).
[^qt]: QT① 브레이크아웃 → SCD41 (점퍼 끝 잘라 납땜, 경로 약 83), QT② 브레이크아웃 → 레인 소켓 (경로 약 151).
[^unused]: QT 암-암: 브레이크아웃·SHT45는 QT-QT로 잇지 않음 (SHT45는 핀헤더 납땜 스택). 470µF: 1000µF로 바꿈.
[^jst]: 핀 순서가 1:1인지 확인. 뒤집힌 케이블이면 VDD·GND가 바뀜.
[^cap-buy]: 1000µF는 5V 입력, 470µF는 LM1117 출력·SEN68·SCD41 쪽. 16V라 여유 충분. 전해 캐패시터 극성 (흰 띠 = −) 주의.
[^first-sum]: 옛 계산 (TFT 6,103원 기준).
[^tft-log]: 컨트롤러는 펌웨어가 부팅 때 자동 판별 (시리얼 로그 `[tft]` 확인).
[^cum]: 옛 계산 (SEN68 75,000원 기준). 1대 부품 값은 위 '부품 가격' 표, 162,040원 + 포맥스·가공비.
[^tact]: 누르는 시간 (짧게·3초·10초)만으로 화면 전환·메뉴 이동·값 조절이 불편 → 로터리 엔코더 (돌려서 이동·조절, 눌러서 선택)로 변경.
[^charge-a]: 사용 시간 약 2배지만 USB 연결 감지 출력이 없음 (VBUS 분압 필요). 보호회로 없는 셀을 병렬로 쓰려면 같은 로트·전압 맞춘 셀 필요. IP5306 모듈은 구하기 어려움.
[^battery-b]: bq24074 파워패스 + U3V16F5 5V 승압 + TPS63020 센서 레일 + MAX17048 + 18650 보호회로 셀 1개, 충전 0.5A, PGOOD·CHG → GPIO 6·7, 사용 시간 약 9~18시간 추정. 제외 이유: 부품이 늘고 케이스가 커지며, 상시 설치라 배터리 이점이 작음.
[^prog-battery]: 처음 설계: 배터리 전원 (TPS63020 + MAX17048 + bq24074 B안).
[^prog-pir]: 처음 선정: 화면 켜기·밝기 센서 AM312 + VEML7700 → 2026-12-02 제외.
[^prog-charge]: 처음 결정: B안 bq24074 + U3V16F5, 보호회로 내장 셀 1개, 0.5A (2026-11-22).
[^prog-sheet]: bq24074, U3V16F5 추가, 보호회로 셀 교체, IP5306 제거, 전류·사용시간 갱신.
[^prog-consumables]: 옛 남은 것 (2026-12-03 기준): AMS1117-3.3 모듈 (보유 여부 확인), USB-C 앵글 플러그 케이블, 5V 2A 충전기, 소모품 (100nF 세라믹, 만능기판 7×9cm (초안 4 L자 레인 기판), 암 핀헤더, 2.0mm 암 점퍼, 전선).
[^prog-s3]: 옛 남은 것: ESP32-S3 (PSRAM 있는 N8R8 등, 보유 여부 확인) → 2026-12-04 본 보드를 보유한 NodeMCU-32S로 바꿔 필요 없음 (DEC-HW-14).
[^prog-veml]: 옛 할 일: VEML7700 연결 후 실제 lux로 밝기·취침 모드 확인.
[^prog-mdns]: 장비 ID 기준 DNI `aqmon-<id>` (TXT `id` → 인스턴스 이름 순). 주소가 바뀌면 `/api/info` `device_id`로 확인, 수동 IP 기기 중복 방지, 못 찾으면 'IP 입력 필요' 수동 기기 (2026-12-08 없앰: 검색마다 빈 기기가 생김, DEC-ST-06).
[^prog-ota]: OTA는 처음부터 요청한 기능이 아니고 USB-C로 올리면 된다고 함 (사용자).
[^prog-fold]: Z접기 포맥스 판: 바닥·벽 홈으로 위에서 아래로 슬라이드, TFT 외 부품 모두 부착. TFT는 판을 끼운 뒤 케이스 앞면에 볼트 고정.
[^prog-draft]: 초안 2 (같은 날): 포크 = 옆벽 위 끝 노치 확정, 귀 10·끝은 바깥면, 판↔벽 틈 0.25, 짧은 슬롯 (판 폭 절반 이하), 뒷벽 없이 판 3이 뒷면, 선 홈 (세로로 길고 얇게), 포맥스 2T → 케이스 바깥 ≈54×90×48.1. 초안 3: 혀 0.2 안쪽, 틈 0.25, 바닥 아래 양 다리 15 + USB-C 앵글 플러그 구멍, 선 홈 3×22 (핀헤더 통과) → 다리 포함 높이 ≈105. 초안 4: MCU를 NodeMCU-32S USB-C 변형으로 (≈26×52 추정, 판1 왼쪽 아래 세로, 레인 기판·AMS1117은 위로), 선 홈은 가장자리 3 띄워 한 곳 (3×26), 바닥 구멍 약 13×8은 USB-C 앵글 플러그용.
[^prog-v4]: 안쪽 50×86×56mm (바깥 약 55×91×61, 앞 모서리 R10) + 받침 12mm (ESP32 USB 플러그 칸, 뒤로 빠지는 케이블 홈, ㄱ자 USB-C 케이블 권장). TFT·ESP32·SEN68 모두 세로. 앞층 (z 0~25): TFT (180° 돌려 장착, 헤더 위) + L자 레인 기판 46×75 (왼쪽 ESP32 세로, USB 아래, 안테나 위 비움 / 오른쪽 열 1000µF·J_TFT·LM1117·470µF×3+10µF 탄탈·커넥터). 칸막이 z 27~28.5. 뒤층: SEN68 (왼쪽 아래, 흡·배기 면을 뒷벽에 개스킷), 브레이크아웃 (왼쪽 위), SCD41 (오른쪽 위), ZE07 (오른쪽 가운데, 캔을 뒷벽으로), SHT45 막힌 칸 (오른쪽 아래). 모듈 치수는 데이터시트 기준으로 반영 (SCD41 알리 모듈만 미확인).
[^prog-v3]: **유선 USB 전원**, 안쪽 80×90×44mm (바깥 약 85×95×49, 앞 모서리 R14, 고무발 3mm). 앞층: TFT + 레인 기판 5×7cm 가로 (ESP32 소켓, USB-C 전원 브레이크아웃, AMS1117, 1000µF·470µF×3, 커넥터 J_TFT·J_SEN68·J_SCD41·J_SHT45·J_ZE07, 레인 5V/3V3_MCU/3V3_SEN/GND/SDA/SCL). 뒤층: SEN68 (아래, 뒷벽 흡·배기), ZE07·SCD41 (가운데), SEN6x 브레이크아웃, SHT45 막힌 구석 칸, 위쪽은 배기 통로. 바닥 흡기 → 윗면 배기. 업로드 USB 왼쪽, 전원 USB-C 오른쪽.
[^prog-v2]: **화면 뒤에 모두 넣는 조약돌형**, 안쪽 80×92×50mm (바깥 약 85×97×55, 앞 모서리 R14). PIR·조도·엔코더 제외. 앞층: TFT + 메인 만능기판 1장 (7×9cm를 70×76으로, ESP32 소켓·bq24074·TPS63020·U3V16F5·MAX17048, 레인 VLOAD/5V/3V3_MCU/3V3_SEN/GND/SDA/SCL). 뒤층: 18650 가로 (위), SEN68 (뒷벽 흡·배기), ZE07·SCD41 (아래), SHT45 막힌 구석 칸. 바닥 흡기 → 윗면 배기. 업로드 USB 왼쪽, 충전 USB-C 오른쪽.
[^prog-v1]: 세로 타워 안쪽 80×182×52mm, 벽 2.4mm. 칸 1 (위) 화면·PIR·조도·엔코더·ESP32 (기판 A 5×7cm) / 칸막이 1 (통풍) / 칸 2 전원 (기판 B 3×7cm, 18650 가로, 충전 USB-C 오른쪽 옆) / 칸막이 2 (막음) / 칸 3 (아래) SEN68 (뒷벽 흡배기)·SCD41·ZE07 (앞 흡기)·SHT45 별도 칸·기판 C 3×4cm. 아래 흡기 → 위 배기. 기판 레인과 전선 묶음 W1~W8 표 포함.
[^prog-measure]: 잴 것: SCD41 알리 모듈, USB-C 브레이크아웃, LM1117 다리 꺾은 길이, ESP32 핀 줄 간격 22.86·USB 위치, TFT 화면 창 위치. 처음엔 `gen_case_layout_v4.py`의 `PARTS` 표 수정 → CAD. 2026-12-04부터는 폴드 판 생성기 `gen_fold_case_draft.py` 상수를 고침 (NodeMCU-32S USB-C 변형 판·USB-C 앵글 플러그 몸통 포함).
[^tft-vcc-old]: 옛 값: 모듈 VCC는 MCU 3.3V 레일 → 레인 5V (2026-12-05, DEC-PWR-07).
[^ams-mount-old]: 옛 값: 핀헤더 떼고 패드에 직접 납땜, 레인 기판 옆에 눕힘 → 앵글 핀헤더로 세워 꽂음 (2026-12-05, DEC-PWR-06).
[^bo-old]: 옛 계획 (2026-12-05까지 '시험 후 결정'): USB-C 전원 브레이크아웃 (VBUS·GND, CC1/CC2 5.1kΩ 내장, 없으면 풀다운 추가 — 풀다운이 없으면 C-to-C 어댑터가 5V를 내보내지 않음) → 레인 5V 직결, 전선 납땜 (브레드보드 접점은 0.7A 피크에 접촉 저항 우려).
