# 센서 일체형 PCB 개념 설계 (초안, 2026-12-14)

회로도·레이아웃 전 단계. 손납땜 없이 센서·전원·연결·부저를 한 장의 기판에 모으는 안과 결정할 것.

- 계기: 2026-12-14 PCBWay 무료 PCB 프로토타입 제안 수락 (대가: 사용 후기)
- 사용자 요구·결정 (원문, 2026-12-14)
  - "왠만하면 기판 하나에 온/습도, CO2, 미세먼지, CO, HCHO, TVOC 측정 센서를 모두 실장하고 싶어. ESP32는 가져다 꽂으면 되고, 터치 화면도 연결해서 쓰면 좋고"
  - "그리고 부저도 같이 넣으면 좋긴 하겠어."
  - "기본안으로 갈 때랑 가격이 비슷하다면 대안 구성도 가능하도록 PCB 를 만드는게 좋겠네." → **두 구성 겸용 PCB**
  - "PCB의 전원 입력은 USB-C 이여야해." → **보드 USB-C 전원 입력 (필수)**
  - MCU (2026-12-14): "NodeMCU 를 꽂지 않고, XIAO 같은 초소형 모듈은 안되?" / "최대한 작게 만들고 싶어." / "흠.. SuperMini 는 어때?" / "C6 도 좋아보이네." / "배터리는 빼고"
  - MCU 정정 (2026-12-14): "기판 실장은 안하고, 그냥 꽂을게.. 별 수 없지." → **꽂는 소형 개발 보드** (모듈 직접 실장 안 취소), 배터리 없음 (DEC-PWR-02 그대로)
- 목적: 손납땜 0, 싸고 편하게, **최대한 작게**
- 상태: **개념안**. 위 사용자 결정 말고는 [6. 결정할 것](#6-결정할-것-사용자-확인-필요)에 모음. 요구사항 후보는 [부록](#부록-요구사항-후보-확인-대기)에 "확인 대기"로만 (ID는 PM이 배정)
- 기준 문서: 핀 DES-HW-03, I2C DES-HW-04, 전원 DES-PWR-01~04, 케이스 DES-HW-01 ([design.md](../spec/design.md)). 케이스는 v2 고정 → PCB를 쓰면 `docs/draft/v3/`
- 그림: [concept-section.svg](concept-section.svg) (옆 단면) · [concept-faces.svg](concept-faces.svg) (앞·뒷면 배치), 생성기 [gen_concept.py](gen_concept.py). 모든 치수는 어림 (ZE08은 크기 가정)

## 한눈에 보기

- **두 구성 겸용 PCB**: 칩·소켓 자리는 모두 그리고, 구성에 따라 실장 여부만 바꿈 (DNP)

| 측정 | 기본안 | 대안 (지금 구성) | PCB 자리 |
|---|---|---|---|
| PM1·2.5·4·10 | **SEN63C** | SEN68 | 같은 GH 6핀 커넥터·같은 판3 자리 |
| 온습도 (대표) | SHT45 칩 | SHT45 칩 | 꼬리판, 두 구성 모두 실장 |
| CO2 | SEN63C 안 (광음향) | **SCD41 칩** | SCD41 자리 + LDO C: 대안만 실장 |
| VOC 지수 | **SGP40 칩** | SEN68 안 | SGP40 자리 (꼬리판): 기본안만 실장 |
| NOx 지수 | 없음 | SEN68 안 | — |
| HCHO | **ZE08-CH2O** (UART) | SEN68 안 | ZE08 소켓: 기본안만 꽂음 |
| CO | ZE07-CO | ZE07-CO | 2.0 소켓, 두 구성 모두 |

- **PCB가 판1 자리에 들어가 케이스 안을 두 칸으로 나눔**
  - 앞 칸 (열 칸): TFT (PCB 암 소켓에 바로 꽂음) · **ESP32-S3 SuperMini (낮은 소켓에 꽂음)** · LDO · 부저 · **SuperMini USB-C (전원 + 업로드 + 로그)**
  - 뒤 칸 (센서 칸): ZE07 · ZE08 · SCD41 자리 · SEN6x (판3에 붙이고 케이블) · SHT45+SGP40 꼬리판 (판3 개구부)
- 판1·판2 Z접기, 레인, AMS1117 모듈, 1000µF 손납땜, 점퍼 묶음이 모두 빠짐
- 부품은 SMT + THT 업체 조립 → PCB 손납땜 0. MCU 보드에 핀헤더가 안 달려 오면 그 납땜만 남음 ([4.3](#43-손납땜-0이-되는지))
- **MCU 추천: ESP32-S3 SuperMini** (꽂는 보드, [1.7](#17-mcu-꽂는-소형-개발-보드))
  - 헤더 15핀 + TFT RST를 RC 리셋으로 → 필요한 16개를 맞춤
  - 지금 펌웨어 길 (Arduino 2.x, S3 빌드 설정 있음), 내장 USB, 2MB PSRAM
  - C6 SuperMini는 Thread·Matter를 원할 때의 안, XIAO는 핀 11개라 확장 칩 필요
- 깊이: 낮은 소켓이면 PCB 앞면 Z 23.0 → 17.9 → **판3이 약 10.5 앞으로** (판3 안쪽 53.25 → 42.8, 어림). 가로·세로는 TFT(77 × 43)와 SEN6x가 정해서 MCU로는 안 줄어듦
- 전원 입력: **SuperMini USB-C 하나로 전원·업로드·로그 (A안)** 추천, PCB에 USB-C를 따로 두는 B안과 비교 ([1.11](#111-전원-usb-c-입력-a-보드-usb-c-vs-b-pcb-usb-c--33v-레일))
- 핀: 신호 이름은 DES-HW-03 그대로, SuperMini 핀 표 제안 ([1.8](#18-핀-배정-esp32-s3-supermini-제안)). ZE08 수신 **GPIO 6**, 부저 **GPIO 7**
- 펌웨어가 부팅 때 구성을 자동 판별 ([1.12](#112-구성-자동-판별-펌웨어-나중))
- 센서값만 보면 새로 살 때는 기본안이 싸고, 지금 가진 부품을 쓰면 대안이 쌈 ([4.1](#41-부품표-초안과-구성별-소계))

![옆 단면](concept-section.svg)

## 1. 보드에 올릴 것과 방식

| 부품 | 방식 | 기본안 | 대안 | 근거 |
|---|---|---|---|---|
| SHT45 | 칩 (DFN-4 1.5 × 1.5), 꼬리판 | ✅ | ✅ | [1.1](#11-sht45-칩) |
| SGP40 | 칩 (DFN-6 2.44 × 2.44), 꼬리판 | ✅ | DNP | [1.2](#12-sgp40-칩) |
| SEN63C / SEN68 | JST GH 6핀 + 짧은 케이블, 몸체는 판3에 테이프 | SEN63C | SEN68 | [1.3](#13-sen6x-커넥터--고정-sen63c--sen68-공용) |
| ZE07-CO | 2.0mm 암 헤더 소켓 (1×5 + 1×10) | ✅ | ✅ | [1.4](#14-ze07-co-20mm-소켓) |
| ZE08-CH2O | 암 헤더 소켓 (핀 간격 실측 후) | ✅ | 비움 | [1.5](#15-ze08-ch2o) |
| SCD41 | 칩 (LGA 10.1 × 10.1) + LDO C | DNP | ✅ | [1.6](#16-scd41-칩) |
| MCU | **ESP32-S3 SuperMini** + 2.54 낮은 암 소켓 1×9 ×2 (헤더 순서 실측) | ✅ | ✅ | [1.7](#17-mcu-꽂는-소형-개발-보드) |
| TFT·터치 | 1×14 2.54 **암 소켓** (TFT를 바로 꽂음) | ✅ | ✅ | [1.9](#19-tft터치) |
| 부저 | SMD 패시브 MLT-8530 + NPN 구동 | ✅ | ✅ | [1.10](#110-부저) |
| 5V 입력 | A안: SuperMini USB-C → 5V 핀 / B안: PCB USB-C + 퓨즈 + TVS + 이상적 다이오드 | ✅ | ✅ | [1.11](#111-전원-usb-c-입력-a-보드-usb-c-vs-b-pcb-usb-c--33v-레일) |
| 3.3V | 센서 LDO A·B (+ C는 대안만). MCU는 보드 레귤레이터 | A·B | A·B·C | 〃 |
| 전압 측정 | 100kΩ/100kΩ ×2 + 100nF ×2 | ✅ | ✅ | DES-PWR-03 그대로 |
| I2C 풀업 | 보드에 한 벌 (10kΩ, 4.7kΩ 자리) | ✅ | ✅ | DES-HW-04 |

I2C 주소 (DES-HW-04에 더할 것): 0x44 SHT45 · **0x59 SGP40** (기본안) · **0x62 SCD41** (대안) · 0x6B SEN63C / SEN68. 겹침 없음. 100kHz 고정 그대로 (SEN6x 한계).

### 1.1 SHT45 칩

데이터시트 SHT4x v7.3 §5·6 기준.

- 패키지: 열린 구멍 DFN, **MSL1** (받은 뒤 1년 안 조립 권장)
- 풋프린트: Figure 17 랜드 패턴
  - **가운데 다이 패드는 납땜하지 않고, 그 아래 구리도 두지 않음** (히터 열이 빠짐). "핀 패드 말고는 센서 아래 구리 없음"
- 리플로·세척: Handling Instructions SHT를 따름 → 업체에 **세척 공정 없음(no-clean)** 요청
- 주문 품번: 지금 모듈과 같은 주소 0x44 = **SHT45-AD1B** (기본). 막 달린 SHT45-AD1F도 0x44 (데이터시트 표 12)
  - 품번 두 번째 글자 A가 0x44 (B·C는 다른 주소) → 주문 때 확인
- 자리: 꼬리판 ([2.1](#21-shtsgp-꼬리판과-열-분리)), 결정 D2
- 역할: 두 구성 모두 대표 온습도. 기본안에서는 **SGP40 습도 보정 입력**도 됨

### 1.2 SGP40 칩

데이터시트 SGP40 v1.2 (2022-02) §2·5 기준 (Sensirion 사이트에서 받아 읽음, 로컬 사본은 아직 없음).

- 패키지 DFN-6 2.44 × 2.44 × 0.85, **MSL1**
- 풋프린트: Figure 14, NSMD 패드, 스텐실 125~150µm
  - **다이 패드는 GND이고 납땜 권장** (기계 강도) — SHT45와 반대라 헷갈리지 않게
- 리플로: no-clean 페이스트, 최고 245°C 30초 이하, **기상·손납땜 금지**, 여러 번 지나가면 **마지막 회차에** 올림, **보드 세척·초음파 세척 금지**
- 전기: 1.7~3.6V, 평균 2.6mA (최대 3.0mA, 3.3V 연속). VDD는 RC 디커플링, VDDH 1µF 권장, VDD·VDDH 같은 전원
- I2C 0x59, 외부 풀업 필요 (10kΩ 예시)
- 동작 중 **햇빛·강한 빛 금지** (§2.6) → 판3 개구부 바로 앞에 두지 않고 비켜서
- 값: 원시 값 → Sensirion **VOC Gas Index 알고리즘** (펌웨어). 측정 명령에 SHT45 습도·온도를 넣어 보정
- 대안 구성에서는 실장 안 함 (VOC는 SEN68이 줌). 자리·캡만 남음

### 1.3 SEN6x 커넥터 + 고정 (SEN63C / SEN68 공용)

- **같은 자리를 쓸 수 있음** (SEN6x v1.0)
  - 외형: 그림 8 "SEN6x 플랫폼" 한 장이 전 변종 공통 (변종별 외형 그림 없음). 무게만 18~22g 범위
  - 커넥터·핀·주소: 표 16·17·0x6B 모두 전 변종 공통 ("Applies to: SEN62, SEN63C, SEN65, SEN66, SEN68, SEN69C")
  - 흡입·배기: 플랫폼 그림 하나라 같은 자리로 봄. 변종별 차이 표기 없음. 지금 SEN68 실물로 흐름 방향 확인 대기 ([sen68 부품 도면](../parts/sen68/README.md))
- 커넥터: SEN6x 쪽 ACES 51468-0064N-001, 케이블 쪽 **JST GHR-06V-S** 호환
- 보드 쪽: JST GH 6핀 (SM06B-GHS-TB 옆 입구 또는 BM06B-GHS-TBT 위 입구, SMT). 지금 GH-GH 케이블 그대로
  - **핀 1:1 확인**: 1 VDD, 2 GND, 3 SDA, 4 SCL, 5 GND, 6 VDD. VDD 2개·GND 2개 모두 연결 (DES-PWR-02)
- 케이블: **10cm 이하** (데이터시트: I2C를 케이블로 뺄 때 짧게)
- 고정: 구멍 없음 → 지금처럼 **면 A를 판3 개구부에 테이프**, PCB와는 케이블만
- 전원: 3.15~3.6V, 리플 제한 있음 (§2.1). 측정 모드 평균 약 75~110mA, 2ms 펄스 피크 약 130~200mA (변종별 값은 표 레이아웃이 깨져 원문 표로 확인)
- **SEN63C CO2 정확도는 SCD41보다 낮음** (데이터시트 값)
  - SEN63C: 400~5000ppm에서 ±(100ppm + 10%), 처음 12시간 동작 + 약 400ppm 바깥 공기 뒤 (SEN6x 표 6)
  - SCD41: 400~1000ppm에서 ±(50ppm + 2.5%) (SCD4x 표 1)
- SEN63C는 VOC·NOx 알고리즘이 없음 → "측정 끄지 않음"(DEC-SEN-04) 이유가 줄어듦 (PM·CO2 ASC는 여전히 연속 측정 전제) → 기본안에서 다시 볼 것

### 1.4 ZE07-CO 2.0mm 소켓

- 핀 간격 **2.0** (2.54 아님), 1~5번 한 줄 · 6~15번 한 줄, 줄 간격 **22.8**, 6번만 아래 변에서 1.8 (매뉴얼 v1.7 Fig2, [docs/parts/ze07co](../parts/ze07co/README.md))
- 소켓: 2.0mm 암 헤더 1×5 + 1×10 (THT). 높이는 **전극 돌출 3.45보다 높게** (예: 4.3 이상)
- 쓰는 핀: 15 Vin (5V), 5·14 GND, 8 TXD → GPIO 16 (S3에서도 16). **7 RXD는 연결 안 함** (DEC-HW-09), 10 DAC는 선택
- 나머지 핀(NC·예약)은 기계 고정용으로 소켓만
- ⚠ 확인 필요: 지금 ZE07 핀을 케이스용으로 **잘랐는지** (계획은 2.8로 자름). 잘랐으면 소켓 물림이 약함 → 새 모듈 또는 직접 납땜(THT 조립)
- 풋프린트는 매뉴얼 그림 기준, 가능하면 실물 핀 위치를 재서 확정
- 유기 용제·코팅 금지 (매뉴얼 Cautions) → 업체 코팅·세척 안 함

### 1.5 ZE08-CH2O

매뉴얼 ZE08-CH2O v1.0 (2014-12-12) 기준. 이 사본에는 **외형 치수·핀 간격 글자가 없음** → 실물 실측 필수.

- 전원 3.7~9V (역접속 보호 있음) → **5V**. 전류는 매뉴얼에 없음 (실측)
- UART 9600 8N1, 3V급 레벨, **능동 송신 1초마다** (기본)
  - 프레임 9바이트: `0xFF 0x17(CH2O) 0x04(ppb) 0x00 농도H 농도L 풀스케일H 풀스케일L 체크섬`, 농도 = H×256 + L (ppb)
  - 체크섬은 ZE07과 같은 방식 → `lib/ze07` 파서를 가스 코드·단위만 바꿔 다시 씀
- 범위 0~5ppm, 분해능 0.01ppm, 예열 3분 (처음 5분 이상), **수명 2년** → 소켓
- 핀 (7핀, 매뉴얼 표와 검색 결과를 맞춰 본 값, **실물 실크로 확인**): 1 HD (영점, 공장용), 2 DAC, 3 GND, 4 Vin, 5 RXD, 6 TXD, 7 PWM
  - ⚠ 비슷한 ZE08B-CH2O는 핀 배열이 다름 (1 Vin, 2 TXD, 3 RXD, 4 GND, 5 예약, 3.7~5.5V) → **사는 모델 이름 확인**
- 연결: 4 Vin, 3 GND, 6 TXD → **GPIO 6** (UART2 수신, S3 SuperMini). 5 RXD는 연결 안 함 (DEC-HW-09와 같은 원칙), 1 HD는 절대 연결 안 함
- 주의 (Cautions): 유기 용제·코팅 금지, 충격 금지, **강한 공기 흐름 속에 두지 말 것** → SEN6x 팬 출구·통기구 바로 앞을 피함
- 대안 구성: 소켓만 두고 비움 (소켓은 싸서 두 구성 모두 실장해도 됨). 비어 있으면 GPIO 6에 신호 없음 → 펌웨어가 "없음"으로 판별
- 자리: PCB 뒷면 위쪽 (SEN6x 위), 확산면이 판3 개구부를 봄. 크기는 그림에서 24 × 30 × 20 **가정**

### 1.6 SCD41 칩

대안 구성에서만 실장. 데이터시트 SCD4x v1.7 §2.3·4 기준.

- 패키지 LGA, **MSL1**. 풋프린트 Figure 4 (패드·페이스트·마스크), **열 배출 구멍 둘레 금지 영역**을 지킴
- VDD·VDDH는 센서 가까이에서 연결, DNC 패드는 떠 있는 패드에 납땜
- 리플로: IR/대류만, 최고 245°C 30초 이하, **리플로 1번만**, 추가 플럭스 금지, **보드 세척 금지**, 흰 막 손대지 않음. 리플로 뒤 최대 5일 값이 틀릴 수 있음 → FRC는 5일 뒤
- 전원: 무부하 리플 30mV p-p 이하, 피크 175~205mA, **따로 LDO 권장** → **LDO C** (기본안에서는 DNP)
- 자리: PCB 뒷면 아래쪽, 섬 없이 (자체 온도 보정, 자기 발열 작음). 판3 개구부와 약 17 떨어짐 → 응답이 느리면 v3에서 판3 개구부를 SCD41 바로 뒤로
- 보유 SCD41 모듈 (알리, 22,150원)을 쓰는 길: 칩 자리 옆에 **1×4 2.54 구멍 자리** (부품 없음, 값 0)를 두면 모듈을 꽂을 수 있음 (결정 D1)
- 가격: LCSC SCD41-D-R2 재고 0, $37~65 (스냅숏)

### 1.7 MCU: 꽂는 소형 개발 보드

- 사용자 정정 (2026-12-14): "기판 실장은 안하고, 그냥 꽂을게.. 별 수 없지."
  - 모듈 직접 실장 안 (3f48489)은 취소하고 **개발 보드를 소켓에 꽂음**
  - 목표는 그대로: 최대한 작게, 배터리 없음, 전원 USB-C
- 필요한 신호 **16개** (PM 집계): I2C 2, SPI 3, TFT CS·DC·RST·BL 4, 터치 CS·IRQ 2, ZE07·ZE08 RX 2, 부저 1, ADC 5V·3.3V 2
- 꽂을 수 있는 핀 = **보드 옆 2.54 헤더 핀만**. 뒷면 패드·캐스털레이션은 납땜해야 하므로 셈에 넣지 않음

#### 1.7.1 후보 비교

| | NodeMCU-32S (지금, 기준) | **ESP32-S3 SuperMini** (추천) | ESP32-C6 SuperMini | XIAO ESP32-S3 | XIAO ESP32-C6 |
|---|---|---|---|---|---|
| 크기 | 약 48 × 26 (실측 필요) | 22.5~23.5 × 18 | 25.56 × 18 | 21 × 17.8 | 21 × 17.8 |
| 칩·메모리 | ESP32, 4MB, PSRAM 없음 | S3FH4R2: 4MB + **2MB PSRAM** (판매처마다 다를 수 있어 칩 표기 확인) | C6, 4MB | S3R8: 8MB + 8MB PSRAM | C6, 4MB |
| 헤더 GPIO (2.54) | 약 25 (지금 16개 쓰고 남음) | **15**: 1~13, 43, 44 | **17**: 0~9, 14~20 (그중 8 LED·9 BOOT·15 스트래핑+LED) | **11**: 1~9, 43, 44 | **11**: 0~2, 16~23 |
| 뒷면 패드 (납땜) | — | 20개 (14~18, 21, 33~42, 45~48) | 판매처마다 다름 | JTAG 39~42 (Plus는 9개 더) | JTAG 4~7 |
| 16개까지 | 그대로 | **1개 모자람** → 줄이기 1 | 깨끗한 핀 14 → 줄이기 2 (또는 LED·스트래핑 핀 씀) | **5개 모자람** → 줄이기 3 + 확장 칩 2 | 5개 모자람 (같음) |
| ADC1 (Wi-Fi 중) | 34·35 (지금) | 1~10 → 넉넉 | 0~6 | 1~9 중 | 0·1·2 (+ 패드 4~6) |
| USB | USB-UART 칩, BOOT+EN 눌러 업로드 | **내장 USB** (업로드·로그) | 내장 USB | 내장 USB | 내장 USB |
| Arduino (지금 PlatformIO 7.1.3, 코어 2.0.17) | ✅ 지금 | ✅ (`env:esp32s3` 길) | ✗ 코어 3.x (pioarduino) | ✅ | ✗ 코어 3.x |
| Matter | Wi-Fi (큰 작업) | Wi-Fi (큰 작업) | **Wi-Fi + Thread** | Wi-Fi | **Wi-Fi + Thread** |
| 헤더 | 보유 보드는 핀헤더 뺌 | 보통 헤더가 따로 옴 (확인 필요) | 〃 | **헤더 없이 옴** | **헤더 없이 옴** |
| 출처 | [parts/nodemcu32s](../parts/nodemcu32s/README.md) | espboards·esp32.co.uk 핀 표 | espboards·esp32.co.uk | Seeed wiki | Seeed wiki |

- SuperMini는 여러 업체가 만드는 형식이라 **핀 순서·5V 경로가 보드마다 다를 수 있음** → 산 보드의 실크·회로를 보고 PCB를 그림
- 헤더가 따로 오면 **보드에 핀헤더 납땜**이 남음 (보드 쪽, 쉬움) → 헤더가 달린 판매품을 사면 0 (결정 D9)

#### 1.7.2 핀 줄이기와 잃는 것

| 방법 | 줄어드는 핀 | 잃는 것 | 판단 |
|---|---|---|---|
| TFT RST → RC 리셋 (10kΩ + 1µF, 3.3V) 또는 EN에 묶음 | 1 | 펌웨어가 TFT를 하드 리셋 못 함. 소프트 리셋 명령(0x01)은 됨 | **거의 없음** |
| 터치 IRQ → SPI로 압력 폴링 (30~50ms) | 1 | 터치로 슬립에서 깨우기 인터럽트. 폴링하는 동안 SPI 시간 조금 | 작음 (화면 깨우기는 폴링으로도 됨) |
| 3.3V 센서 레일 ADC 생략 | 1 | 센서 레일 전압 기록 (DES-PWR-03, 전원 진단) | 중간 |
| TFT 백라이트 → 항상 켬 | 1 | 밝기·화면 끄기·취침 모드 | **큼**, 안 씀 |
| 부저 빼기 | 1 | 부저 (REQ-HW-20 후보) | 안 씀 |

**I2C GPIO 확장 칩으로 느린 신호 옮기기** (XIAO처럼 5개 모자랄 때)

- TCA9534 (8비트, I2C 0x20~0x27 → 지금 주소와 안 겹침, 약 $0.3~0.5) 또는 PCA9554·PCF8574
- 옮길 수 있는 것: TFT RST, 터치 IRQ (확장 칩 INT 없이 폴링), 백라이트 켬·끔, **액티브** 부저 켬·끔
- 잃는 것
  - 백라이트 밝기 (PWM 안 됨 → 켬·끔만)
  - 패시브 부저 음 높이 (PWM 안 됨 → 액티브 부저 한 소리만)
  - I2C 버스가 100kHz (SEN6x 한계)라 확장 칩 신호는 수 ms 단위로 느림
  - I2C 버스가 멈추면 화면 리셋·부저도 같이 멈춤

#### 1.7.3 추천: ESP32-S3 SuperMini (결정 D14)

- 헤더 15핀 + **TFT RST를 RC 리셋**으로 → 16개 다 맞음, 잃는 것이 거의 없음
  - 핀이 남지 않음 → 여유가 필요하면 터치 IRQ도 폴링 (1개 남김)
- 지금 펌웨어 길 그대로: Arduino 코어 2.x, 저장소에 `env:esp32s3`·`pins_esp32s3.h`가 있음
- ADC1 10채널이라 전압 두 개 측정 그대로
- 내장 USB → 보드 USB-C 하나로 전원·업로드·로그 ([1.11](#111-전원-usb-c-입력-a-보드-usb-c-vs-b-pcb-usb-c--33v-레일))
- 2MB PSRAM (FH4R2) → 16비트 화면 버퍼도 가능. 4MB 플래시라 OTA 칸은 지금과 같음 (1.75MB × 2)
- 싸고 흔함 (가격은 어림, 확인 안 함)
- 다른 후보
  - C6 SuperMini: Thread·Matter 장점은 있음. 그러나 Arduino 코어 3.x로 옮기는 일이 크고, 깨끗한 핀 14개라 2개를 줄여야 하며, LovyanGFX 지원 확인 필요 → **Matter-over-Thread를 원할 때의 안** (D15와 같이 정함)
  - XIAO S3·C6: 가장 작지만 핀 11개 → 확장 칩이 필요하고 밝기·부저 음·레일 진단을 잃음. 헤더 없이 옴. 크기 차이(약 2 × 0.2)는 케이스를 줄이지 못함
  - NodeMCU-32S: 핀이 남지만 쌓기가 길고 커서 깊이가 줄지 않음

#### 1.7.4 Matter로 바꾸면 SmartThings에 보이는 것

기준: SmartThings 공식 `matter-sensor` 드라이버의 `air_quality_sensor` 하위 드라이버 (2026-08-26 커밋 8f2511c).

- Matter 장치 형식: Air Quality Sensor (0x002C)
- 클러스터 → capability
  - Air Quality → `airQualityHealthConcern` (좋음~나쁨 단계)
  - CO2 → `carbonDioxideMeasurement` (ppm) · CO → `carbonMonoxideMeasurement` · HCHO → `formaldehydeMeasurement` (ppm)
  - PM1 → `veryFineDustSensor` · PM2.5 → `fineDustSensor` · PM10 → `dustSensor`
  - TVOC → `tvocMeasurement` (ppb) · 그 밖 NO2·오존·라돈·기압
  - 기능 비트에 따라 값(NUMERIC_MEASUREMENT)·단계(LEVEL_INDICATION) capability가 붙음. 프로필은 모듈식 `aqs-modular`
  - 온습도는 따로 온도·습도 엔드포인트로
- **Matter로는 안 되는 것**
  - VOC 지수·NOx 지수: 상대값이라 TVOC(ppb)·NO2 수치에 맞지 않음 → 단계만 보내거나 어림 환산
  - 커스텀 capability (센서 상태·전압·팬 세정), 설정·FRC API
  - 펌웨어: Arduino Matter 라이브러리는 코어 3.x 전용이고 공기질 예제가 없음 → ESP-IDF esp-matter로 새로 짜야 함
- → **지금은 Edge LAN 드라이버 유지** (결정 D15). C6는 Thread로, S3는 Wi-Fi로 나중에 Matter 가능

#### 1.7.5 보드 자리·안테나

- 자리: **PCB 앞면 왼쪽 위**, 보드를 눕혀 **USB-C가 왼쪽 옆벽**, 안테나는 오른쪽 끝 (그림 [concept-faces.svg](concept-faces.svg))
  - 위쪽 = 열 나가는 쪽 (열원 위, [2.1](#21-shtsgp-꼬리판과-열-분리))
  - TFT 헤더 소켓(Y 78~82)과 안 겹침
- 보드 안테나가 걸치는 PCB 부분은 **구리 붓기 없음**
- 보드 윗면에서 앞쪽 약 3 거리에 TFT (기판 GND) → 안테나 성능이 조금 줄 수 있음. 지금 NodeMCU도 TFT 뒤에서 Wi-Fi가 됨 → 1차 PCB에서 RSSI 비교 (검증)
- 케이스 (v3): 왼쪽 옆벽에 보드 USB-C 구멍. 안테나 근처에 인서트·나사 같은 금속을 두지 않음

### 1.8 핀 배정 (ESP32-S3 SuperMini, 제안)

- 신호 이름은 DES-HW-03 그대로
- 옛 S3 핀 파일 `firmware/include/pins_esp32s3.h`를 따르되, 헤더에 없는 핀(14·16·21·39)만 옮김
- 보드 헤더의 실제 핀 순서는 산 보드의 실크로 확인 (자료에 순서가 없음)
- 확정되면 design.md DES-HW-03과 핀 파일을 함께 고침

| 신호 | GPIO | 비고 |
|---|---|---|
| I2C_SDA · I2C_SCL | 1 · 2 | 옛 S3 그대로 |
| ADC_5V · ADC_3V3_SENSOR | 4 · 5 | ADC1_CH3·CH4, 옛 S3 그대로 |
| SPI_MISO · TFT_DC · TFT_CS | 8 · 9 · 10 | 옛 S3 그대로 |
| TFT_MOSI · TFT_SCK · TFT_BL | 11 · 12 · 13 | 옛 S3 그대로, BL은 LEDC PWM |
| **TFT_RST** | **없음** | RC 리셋 (10kΩ + 1µF) 또는 0Ω으로 EN에 (DNP 선택) |
| **TOUCH_IRQ** | **3** | 바뀜 (옛 39는 헤더에 없음). GPIO 3은 JTAG 소스 스트래핑이지만 eFuse 기본값에서는 무시됨 → XPT2046이 HIGH로 잡아도 괜찮음 (확인) |
| **ZE08_RX (UART2)** | **6** | 새 핀 |
| **BUZZER (LEDC)** | **7** | 새 핀. 부팅 때 조용한 일반 핀 |
| **ZE07_RX (UART1)** | **44** | 바뀜 (옛 16은 헤더에 없음). U0RXD 자리지만 로그는 USB CDC라 비어 있음. 부팅 때 입력이라 ZE07 TX와 안 부딪힘 |
| **TOUCH_CS** | **43** | 바뀜 (옛 21은 헤더에 없음). U0TXD 자리라 부팅 때 ROM 로그가 잠깐 나옴 → CS가 흔들려도 터치 칩은 무시. **부저·센서 TX를 여기 두지 않음** |

- 헤더 15핀을 모두 씀 → 남는 핀 없음. 여유가 필요하면 터치 IRQ를 폴링으로 바꿔 GPIO 3을 비움
- 부저 핀이 부팅 때 떠 있어도 구동 회로가 꺼지는 쪽으로 잡아 줌 ([1.10](#110-부저))

### 1.9 TFT·터치

- TFT 핀: 14핀 2.54 한 줄 (VCC·GND·CS·RST·DC·MOSI·SCK·LED·MISO·T_CLK·T_CS·T_DIN·T_DO·T_IRQ, 순서는 실측 확인)
- 안 A (추천): PCB 앞면 위쪽에 1×14 **암 소켓**, TFT를 바로 꽂음 (결정 D4)
  - PCB 앞면 Z는 MCU 쌓기가 정함 (약 17.9, [3](#3-보드-크기모양-후보와-케이스-영향)) → TFT 헤더 플라스틱 끝 Z 약 8.1에서 **약 9.8 높이의 암 소켓** (일반 8.5 + 핀 길이로 맞춤, 실측 뒤)
  - TFT와 PCB가 한 덩어리 → 상자에 함께 넣음. 조립 경로 검사(DEC-HW-24)는 이 덩어리로 다시
  - ⚠ 실측: TFT 핀이 플라스틱 밖으로 몇 mm 나오는지 (어림 2.8이면 소켓 물림이 약함 → 긴 핀 TFT 또는 낮은 소켓 조합)
- 안 B: 1×14 수 헤더 + 리본 (지금 점퍼 방식, DEC-HW-23). 듀폰 몸통 길이(약 14)만큼 PCB가 뒤로 가거나 PCB에 따냄이 필요 → 깊이 이득이 줄어듦
- RST: 핀 없음 → RC 리셋 ([1.7.2](#172-핀-줄이기와-잃는-것))
- 백라이트: TFT_BL (S3 GPIO 13) PWM. 전류를 재 보고 크면 **N-MOSFET 스위치 자리**(DNP) (DES-HW-05)
- TFT VCC는 5V (모듈 자체 레귤레이터, DEC-PWR-07) 그대로

### 1.10 부저

**패시브 vs 액티브** (결정 D12)

| | 패시브 (추천) | 액티브 |
|---|---|---|
| 구동 | ESP32가 주파수를 만듦 (LEDC PWM) | DC만 주면 정해진 소리 |
| 음 높이 | 바꿀 수 있음 (경고·확인·멜로디 구분) | 하나 (약 2.7kHz) |
| 소리 크기 | LEDC 듀티로 조절 (공진 근처가 가장 큼) | 조절 어려움 |
| 부팅 때 | 핀이 잠깐 HIGH여도 **딸깍 한 번** (주파수가 없으면 울리지 않음) | 핀이 HIGH면 **바로 삑** |
| 예시 | MLT-8530 (LCSC C94599) | GSD9605YB-3V2800 (LCSC C255327) |
| 크기 | 8.5 × 8.5 × 3.3 | 9.6 × 9.6 × 5.2 |
| 전압 | 정격 3.6V, 2.5~4.5V | 정격 3.3V, 2~5V |
| 전류 | 95mA | 30mA |
| 소리 | 80dB, 공진 2.7kHz (거리 표기 없음, 보통 10cm) | 80dB, 2.7kHz |
| 가격 (스냅숏) | 약 $0.2 | 약 $0.7 |

- 더 작은 패시브: MLT-5020 (5 × 5, 정격 3V, 4kHz, 75dB, 약 $0.4). 소리가 작고 높음
- 사양은 LCSC 제품 페이지 값 (일부는 요약 추출). 코일 저항·측정 거리는 데이터시트로 확인

**구동 회로 (패시브 MLT-8530 기준)**

```
5V ─ R_s (직렬, 값은 코일 저항 보고) ─┬─ 부저 + ─┐
          47~100µF ─ GND (국부 캡)   │          │ 1N4148W (역기전력, 캐소드 쪽이 +)
                                    └─ 부저 − ─┴─ NPN 컬렉터 (MMBT3904 / S8050 급, SOT-23)
GPIO 7 ─ 1kΩ ─ NPN 베이스 ─ 4.7kΩ ─ GND (베이스-이미터)        NPN 이미터 ─ GND
```

- 전원: MLT-8530은 4.5V까지라 5V 직접은 넘음 → **5V + 직렬 저항** (센서 레일·MCU 3.3V와 떨어짐). 대안: 3.3V에 바로 (0Ω 자리, DNP)
- 끄는 쪽으로 기움: 베이스-이미터 4.7kΩ → 약한 풀업이 켜져 있어도 베이스 약 0.35V → 꺼짐 (클래식 ESP32 약 75µA 기준. S3 값은 회로도 때 S3 데이터시트로 다시 확인)
  - 켬: (3.3 − 0.7) / 1k ≈ 2.5mA → hFE 100이면 95mA 넉넉히 포화
- 펌웨어: `setup()` 맨 앞에서 부저 핀(GPIO 7)을 LOW 출력, LEDC 듀티 0으로 시작. OTA·워치독 재시작도 같은 길
- 자리: **앞 칸**(열 칸) 아래쪽, 소리 구멍은 앞 칸 통기구 쪽. 전류 펄스가 센서 레일로 안 가게 USB-C 입력 가까이, 국부 캡
- 쓰임 (요구사항 후보, 확인 대기): 경고 기준을 넘을 때 알림, 터치 확인음, 2초 누름 확인. **취침 모드에서는 소리 끔**, 음량·끄기 설정
- ⚠ 이 장치는 CO 경보기를 대체하지 않음 (CLAUDE.md 한계) → 부저가 있어도 "경보기"라고 부르지 않음

### 1.11 전원: USB-C 입력 (A 보드 USB-C vs B PCB USB-C) · 3.3V 레일

사용자 결정 (2026-12-14): "PCB의 전원 입력은 USB-C 이여야해." 꽂는 보드로 돌아오면서 두 방법이 생김 (결정 D3).

| | **A. 보드 USB-C가 기기 전원 입력** (추천) | B. PCB USB-C → 보드 5V 핀 |
|---|---|---|
| 경로 | 충전기 → S3 SuperMini USB-C → 보드 5V 핀 → PCB 5V | 충전기 → PCB USB-C → 퓨즈·TVS·이상적 다이오드 → PCB 5V → 보드 5V 핀 |
| 업로드·로그 | 같은 USB-C (내장 USB) | 보드 USB-C를 따로 꽂아야 함 → 케이스 구멍이 두 개거나 뚜껑을 열어야 함. 평소는 OTA |
| 역류 | 5V 입력이 하나라 필요 없음 | **필요**: 두 USB를 같이 꽂으면 PCB 5V가 보드 VBUS로 → PC로 흐를 수 있음. 보드 안 VBUS↔5V 다이오드 유무를 실측 |
| 보드 자리 | **PCB 가장자리에 묶임** (USB-C가 옆벽 구멍에 맞아야 함) | 자유 |
| 전류 | 5V 피크 어림 0.72A가 보드 USB-C·VBUS 길을 지남 → 보드에 다이오드가 있으면 약 0.3V 강하. 실측 필요 | PCB 커넥터로 받음 |
| 부품 | PCB USB-C·퓨즈·TVS·다이오드 없음 | 약 $0.5 + 면적 |
| 지금 경험 | 지금도 NodeMCU USB-C 하나로 전체 급전 중 (DEC-PWR-06) | — |

- A를 추천. 다만 사용자 말 "PCB의 전원 입력은 USB-C"가 **PCB에 커넥터가 따로 있어야 한다는 뜻**이면 B → 사용자 확인 (D3)
- A의 확인 항목: S3 SuperMini의 VBUS → 5V 핀 경로 (다이오드·퓨즈 유무, 강하), 0.72A에서 5V 핀 전압
  - 다이오드로 5V가 약 4.6~4.7V가 되면 ZE07·ZE08·TFT 레귤레이터·부저가 괜찮은지 확인
- 보드 3.3V 레귤레이터는 MCU만 씀 (부품·전류 자료 없음). 센서는 PCB의 LDO A·B·C (DES-PWR-02 원칙 그대로)

```
A안
5V 2A 충전기 ─USB-C─> S3 SuperMini (내장 USB, 업로드·로그) ─ 5V 핀 (소켓) ─> PCB 5V
PCB 5V ── 벌크 캡 (SMD 전해 220~470µF)
   ├─> LDO A 3.3V ─> SEN63C / SEN68                         (센서 레일 A)
   ├─> LDO B 3.3V ─> SHT45 · SGP40 (꼬리판)                 (센서 레일 B)
   ├─> LDO C 3.3V ─> SCD41                                  (대안만, 기본안 DNP)
   ├─> ZE07 Vin · ZE08 Vin · TFT VCC
   └─> 부저 (직렬 저항 + 국부 캡)
MCU 3.3V = 보드 레귤레이터 (센서 레일과 안 이음). GND 공통

B안 (앞에 더함)
충전기 ─USB-C─> PCB USB-C (CC 5.1kΩ ×2) ─ PPTC ─┬─ TVS ─ GND
                                               └─ 이상적 다이오드 (LM66100 급) ─> PCB 5V ─> 보드 5V 핀
```

**보호** (결정 D3b, B안일 때)

- PPTC 퓨즈 (유지 전류 = 피크 0.72A + 여유), TVS (SMF5.0A 급) 커넥터 옆, CC 5.1kΩ ×2 (각각)
- A안이면 보드 USB-C 쪽 보호는 보드에 달림 (자료 없음) → PCB 5V에 TVS 자리만 (DNP)

**LDO** (결정 D5)

- AMS1117은 드롭아웃 약 1V라 여유가 적음 (DES-PWR-02) → **저드롭아웃 LDO** (예: AP2112K-3.3 600mA, 드롭아웃 약 0.25V, SOT-23-5. 같은 급 대체 가능)
- 센서용 3개로 나눔 (MCU는 보드 레귤레이터): A = SEN6x (펄스 피크 약 200mA, 리플 제한), B = 꼬리판 SHT45 + SGP40 (약 4mA), C = SCD41 (피크 205mA, 데이터시트가 별도 LDO 권장, **대안만 실장**)
- 출력 세라믹 1~10µF (LDO 데이터시트 값). 지금 1000µF 전해는 AMS1117 발진 방지용 → 세라믹 안정 LDO면 필요 없음, 출력 벌크는 잡음 실측(VER-PWR-03) 뒤 자리만

**그 밖**

- 전류 예산 (어림): 센서 레일 A 평균 약 0.1A·피크 약 0.2A, B 수 mA, C (대안) 피크 0.2A, ZE07·ZE08 수 mA (ZE08 미표기), 부저 울릴 때 + 약 0.1A → 5V 피크는 지금 0.72A 안팎 → 5V 2A 어댑터 그대로
- 전압 측정 (DES-PWR-03 그대로, 핀만 S3): PCB 5V → ADC_5V (GPIO 4), 센서 레일 A → ADC_3V3_SENSOR (GPIO 5). 레일 B는 헤더 핀이 없어 생략
- 캡: 센서마다 VDD–GND 100nF (칩 가까이), SGP40 VDDH 1µF
- 테스트 포인트: 5V, MCU 3V3, 3V3_A, 3V3_B, 3V3_C, GND, SDA, SCL, ZE07 TX, ZE08 TX, 부저 구동 (B안이면 VBUS)
- 케이스: A안이면 SuperMini USB-C 구멍 하나 (왼쪽 옆벽, Z 약 6~9 = 보드 윗면, 실측 뒤). 업로드·로그도 이 구멍으로

### 1.12 구성 자동 판별 (펌웨어, 나중)

부팅 때 아래로 구성을 정함 → 빌드 하나로 두 구성 모두 동작 (펌웨어 작업은 나중).

- SEN6x **Get Product Name (0xD014)** → "SEN63C" / "SEN68" (SEN6x §4.8.17). 읽기 명령도 이것으로 고름 (SEN63C는 §4.8.5)
- I2C 0x62 응답 → SCD41 있음, 0x59 응답 → SGP40 있음
- ZE08_RX (GPIO 6)에 몇 초 안에 ZE08 프레임 (0xFF 0x17) → ZE08 있음
- 판별 결과를 `/api/info`·화면 정보에 표시, 없는 값은 "--"

## 2. 열·공기 흐름

케이스 안 열원: ESP32-S3 (평균 0.1~0.3W, 송신 순간 더), TFT 백라이트, LDO·보드 레귤레이터 (작음), **SEN6x 자체 (약 0.25~0.35W)**, SGP40 핫플레이트 (약 9mW). 온습도는 이 열에서 떼야 함.

### 2.1 SHT·SGP 꼬리판과 열 분리

- **PCB를 칸막이로** 씀: 열원(TFT·MCU 보드·LDO·부저)은 앞면, 센서는 뒷면 → 그림 [concept-faces.svg](concept-faces.svg)
- **위아래**: 공기는 아래(바닥 통기구) → 위(뚜껑 통기구). 센서는 아래쪽, 열원은 위쪽
  - MCU 보드는 **위쪽 (Y 약 58~76)**, USB-C는 왼쪽 옆벽 ([1.7.5](#175-보드-자리안테나))
- SHT45·SGP40 자리 (결정 D2)
  - 안 A: 주기판 아래 모서리 **섬** + U자 슬롯 (폭 1, 목은 4선만), 섬 둘레 구리 붓기 없음
  - 안 B (추천): 같은 주문으로 만드는 **꼬리판** (V-cut으로 떼어 냄, 약 14 × 12)
    - SHT45 + SGP40 (대안은 DNP) + 100nF·1µF + JST SH 4핀. 주기판과 4선 케이블 (3.3V_B·GND·SDA·SCL)
    - 판3 개구부(지금 SHT45 □7 자리)에 붙임 → **바깥 공기에 바로**. 케이스 안이 수 °C 오르면 섬(안 A)은 화면 켜짐·꺼짐에 따라 오프셋이 바뀜
    - SHT45는 개구부 바로 뒤, SGP40은 개구부에서 비켜서 (빛 금지), 둘은 몇 mm 떨어뜨림
    - 꼬리판도 SMT 조립이라 손납땜 0 (케이블만 꽂음)
- SCD41 (대안): PCB 뒷면 아래쪽 ([1.6](#16-scd41-칩))

### 2.2 SEN6x 흡입·배기

- 면 A (팬 Ø20.5·Ø6·□7)를 판3 개구부에 붙임 = 지금과 같음, 두 변종 같은 자리
- 흡입·배기 방향은 아직 확인 필요. 데이터시트는 커넥터가 "공기 출구 옆"이라고만 함
  - 출구가 센서 칸 안으로 나오면 꼬리판·ZE08 쪽으로 가지 않게 (ZE08은 강한 공기 흐름 금지)
- 면 B (커넥터 쪽)는 PCB를 봄, 케이블 굽힘 여유 약 5
- 측정을 계속하면 열이 늘 센서 칸에 있음 → 센서 칸 통기구가 빼냄

### 2.3 ZE07·ZE08 확산면

- 두 캔 윗면(가스 구멍)이 판3을 봄 → 판3 개구부와 맞춤 (ZE07 Ø12 지금처럼, ZE08 새 개구부, 대안 구성이면 막지 않고 둬도 됨)
- 캔 끝 ↔ 판3 안쪽 약 0.7 (ZE07, 어림). ZE08은 높이 실측 뒤
- LDO·MCU 보드와는 PCB 반대면이라 멂

## 3. 보드 크기·모양 후보와 케이스 영향

지금 케이스 안쪽 **51 × 86 × 59.6** (v2). PCB를 쓰면 케이스는 v3.

| 안 | 모양 | 장점 | 단점 |
|---|---|---|---|
| **P1 (추천)** 판1 자리 | 51 × 86 (테두리 탭은 v3), 앞면 열·뒷면 센서, + SHT45·SGP40 꼬리판 | 판1+판2 Z접기·테이프 힌지·레인·점퍼가 다 빠짐. 깊이가 지금과 비슷 | 옆벽 노치가 6.0 (판1+판2) → 1.6 PCB용으로 v3 수정 |
| P2 판3 자리 (뒷면 = PCB) | 51 × 86, 센서가 바깥면 | 센서가 바깥 공기에 바로 | MCU 열이 센서 판에, TFT까지 리본 약 50, 부품이 바깥에 드러남 |
| P3 판1 + 판3 두 장 | 주기판 + 센서 뒷판, 커넥터로 이음 | 열 분리 가장 좋음 | 두 장, 케이블 늘어남, "한 장" 요구와 멂 |

P1 깊이 쌓기 (어림, [concept-section.svg](concept-section.svg)):

| Z (앞벽 안쪽부터) | 항목 |
|---|---|
| 5.6 / 8.1 | TFT 뒷면 / 헤더 플라스틱 끝 |
| 5.6~17.9 | S3 SuperMini 쌓기 약 12.3 (USB-C 3.2 + 보드 1.6 + 헤더 플라스틱 2.5 + 낮은 소켓 5.0, 모두 가정) |
| 8.1~17.9 | TFT 1×14 암 소켓 (약 9.8) |
| 16.6~17.9 | 부저 (3.3), 벌크 캡 등 앞면 부품 |
| 17.9~19.5 | PCB 1.6 |
| 19.5~42.1 | ZE07 (소켓 4.3 + PCB 1.6 + 캔 16.7) |
| 19.5~39.5 | ZE08 (높이 20 **가정**) |
| 20.5~41.8 | SEN63C / SEN68 (다른 X 칸, 같은 외형) |
| 42.8~45.8 | 판3 (지금 53.25~55.95) |

| MCU·소켓 | PCB 앞면 Z | 판3 안쪽 | 지금(53.25)보다 |
|---|---|---|---|
| NodeMCU-32S + 일반 소켓 (ad96e53 안) | 23.0 | 47.9 | 약 5.4 앞 |
| 소형 보드 + 일반 소켓 8.5 | 21.4 | 46.3 | 약 7 앞 |
| **소형 보드 + 낮은 소켓 5.0** (추천) | 17.9 | 42.8 | **약 10.5 앞** |
| (참고) 모듈 직접 실장 (3f48489, 취소) | 16.6 | 41.5 | 약 11.8 앞 |

- 소형 보드는 앞면 왼쪽 위에 놓여 TFT 뒤와 겹침 → 보드 쌓기가 PCB 깊이를 정함. 낮은 소켓 + 짧은 핀 조합은 실물로 확인 (물림·높이)
- 보드를 뒷면 (센서 칸 왼쪽 위)에 두면 PCB 앞면은 16.6까지 오지만, MCU 열이 센서 칸에 들어가고 안테나가 ZE08 캔 옆이 됨 → 안 함
- 어림 → 부품 실측 뒤 case-cad 세션이 v3에서 계산
- 가로·세로 51 × 86은 TFT 기판 77 × 43과 SEN6x가 정함 → 보드 크기(SuperMini·XIAO)로는 안 줄어듦
- 뒷면 자리: SEN6x 26 × 55 오른쪽 칸, ZE07 왼쪽 가운데, ZE08 오른쪽 위, SCD41 왼쪽 아래, 꼬리판 커넥터 왼쪽 아래 끝 → ZE08 크기에 따라 다시 배치
- v3에서 바뀌는 것 (case-cad·case-fold 몫, 여기서는 목록만)
  - 판1+판2 → PCB 한 장, 판2·테이프 힌지·지그 없어짐 (판3은 따로 끼움)
  - 옆벽 노치·바닥 슬롯을 PCB 두께 1.6에 맞춤 (또는 PCB를 포맥스 틀에 나사로)
  - USB-C 구멍: NodeMCU 것 대신 **SuperMini USB-C** 하나 (A안, 왼쪽 옆벽, 높이·위치 다시 정함). 깊이가 줄어 옆벽·바닥·뚜껑 모두 짧아짐
  - 보드 안테나 근처 금속 인서트·나사 없음
  - 판3 개구부: SHT45 □7 → 꼬리판 개구부, SCD41 □10 (대안), ZE08 새 개구부 (기본안). 두 구성 다 뚫어 둘지 정함
  - 부저 소리 구멍 (앞 칸 통기구로 충분한지)
  - 앞 칸 통기구 = 열 칸, 판2~판3 통기구 = 센서 칸
  - **조립 경로 전 구간 간섭 검사** (DEC-HW-24), TFT + PCB 한 덩어리 기준
- PCB 외곽·두께는 업체 기본 1.6, 2층. 100 × 100 안이라 무료 프로토타입 범위일 가능성 큼 (질문 Q4)

## 4. PCBA 부품표 초안

### 4.1 부품표 초안과 구성별 소계

가격은 2026-12-14 웹 검색 스냅숏·어림 (USD, 1개 기준, 세금·배송 별도). 원 환산은 **1,400원/$ 가정**. 재고·가격은 견적 때 다시 봄.

**공통 (두 구성 모두 실장)**

| # | 부품 | 예시 품번 | 수량 | 조립 | 조달 | 대략 가격 |
|---|---|---|---|---|---|---|
| 1 | SHT45 (꼬리판) | SHT45-AD1B (0x44) | 1 | SMT | LCSC C5221601 (재고 0 스냅숏), DigiKey·Mouser | $3.4~5.7 |
| 2 | JST GH 6핀 | SM06B-GHS-TB | 1 | SMT | LCSC | $0.2~0.5 |
| 0 | **MCU 보드** (PCB 밖, 꽂음) | ESP32-S3 SuperMini (S3FH4R2, 헤더 달린 것) | 1 | 꽂기 | 알리 등 | 몇 달러 (어림, 확인 안 함) |
| 0b | MCU 소켓 | 2.54 낮은 암 소켓 1×9 ×2 (헤더 순서 실측) | 2 | THT | LCSC | $0.2~0.6 |
| 3 | LDO A·B | AP2112K-3.3 급 | 2 | SMT | LCSC | $0.2~0.6 |
| 4 | 저항·세라믹 캡 | 100k ×4, 10k ×3, 4.7k, 1k, 100nF ×7, 1~10µF ×7 (B안: 5.1k ×2 더) | 약 25 | SMT | LCSC 기본 부품 | 합 $0.4 |
| 5 | 5V 벌크 캡 + 부저 국부 캡 | SMD 전해 220~470µF, 47~100µF | 2 | SMT | LCSC | $0.2~0.5 |
| 6 | (B안만) USB-C 16핀 리셉터클 | (예: HRO TYPE-C-31-M-12) | 1 | SMT+THT 다리 | LCSC 흔함 | $0.1~0.3 |
| 7 | (B안만) 이상적 다이오드 | LM66100DCKR (C2869734) | 1 | SMT | LCSC | 약 $0.2 |
| 8 | (B안만) PPTC 퓨즈 · TVS | 1206~1812 · SMF5.0A 급 | 각 1 | SMT | LCSC | $0.1~0.3 |
| 9 | 부저 + 구동 | MLT-8530 (C94599) + MMBT3904 + 1N4148W + 직렬 R | 4 | SMT | LCSC | 약 $0.3 |
| 11 | 2.0 암 헤더 1×5 · 1×10 (ZE07) | 높이 ≥ 4.3 | 각 1 | THT | LCSC | $0.3~0.8 |
| 12 | 2.54 암 소켓 1×14 (TFT) | 높이 8.5 또는 낮은 것 | 1 | THT | LCSC | $0.1~0.3 |
| 13 | 꼬리판 JST SH 4핀 ×2 + 케이블 | SM04B-SRSS-TB | 2 | SMT | LCSC | $0.3 |
| 14 | (DNP) 백라이트 MOSFET | AO3400 급 | | SMT | LCSC | $0.05 |
| | **공통 소계** (PCB 위) | | | | | **약 $5~10 (약 0.7~1.4만원)** + MCU 보드 |

**구성별**

| 구성 | PCB 위 (실장) | PCB 밖 모듈 | 새로 살 때 센서값 | 보유품을 쓸 때 |
|---|---|---|---|---|
| **기본안** | SGP40-D-R4 (DigiKey 약 $6.95) + ZE08 소켓 ($0.1~0.3) | SEN63C ($26~34: Farnell €23.89 부가세 별도 ~ Mouser 캐나다 46.94) + ZE08-CH2O ($8~31, 판매처마다 차이 큼) | **약 $41~72 (약 5.7~10만원)** | 같음 (셋 다 새로 삼) |
| **대안** | SCD41-D-R2 ($37~65, LCSC 재고 0) + LDO C ($0.1~0.3) | SEN68 (78,348원 ≈ $56, DigiKey) | **약 $93~121 (약 13~17만원)** | SEN68 2개 보유 → **SCD41 칩값만 $37~65 (약 5~9만원)**, 보유 SCD41 모듈을 4핀 자리에 꽂으면 **약 0원** |

- 두 구성 공통 (ZE07, TFT, 케이블)은 보유. MCU 보드는 새로 삼 (보유 NodeMCU는 안 씀)
- 정리: **새로 사면 기본안이 쌈** (SCD41 칩값이 없음). **지금 부품으로는 대안이 쌈** (SEN68 2개 보유). 두 자리를 다 두는 데 드는 값은 칩 자리·LDO C·소켓 정도라 거의 0 → 겸용 PCB가 맞음
- 1차 2대: 1대 대안 (보유 SEN68) + 1대 기본안으로 두 구성을 다 검증하는 안 (결정 D0)

### 4.2 PCBWay 조달 방식

- PCBWay 조립 견적 선택지: Turnkey (PCBWay가 부품 구매) · Kitted/Consigned (고객이 부품 보냄) · Combo
- Consigned는 여분을 요구하고 남은 부품은 기본으로 돌려주지 않음
- THT·SMT·혼합 조립 가능 (PCBWay 조립 페이지)
- 무료 제안 범위가 PCB만인지, 조립·부품까지인지가 가장 큰 변수 (질문 Q1~Q3)
- 한 디자인에 **실장 목록 두 벌** (기본안 BOM / 대안 BOM)을 같은 주문에서 나눠 조립할 수 있는지 (Q5)

### 4.3 손납땜 0이 되는지

| 작업 | 업체 조립 | 남는 손 작업 |
|---|---|---|
| SMT (칩·LDO·수동 부품·부저·GH·SH, B안이면 USB-C) | ✅ | 없음 |
| THT (MCU·ZE07·ZE08·TFT 소켓) | ✅ THT 조립을 맡기면 | 맡기지 않으면 소켓 6~7개 납땜 (쉬움) |
| MCU 보드 핀헤더 | ✗ (보드 쪽) | 헤더 없이 오면 납땜 2줄 → 헤더 달린 판매품이면 0 (결정 D9) |
| ZE07 · ZE08 | ✗ | 핀이 멀쩡하면 꽂기만. ZE07 핀을 잘랐으면 새 모듈 |
| TFT · 케이블 | | 꽂기만 (TFT는 소켓에, GH 6핀, SH 4핀) |

→ **SMT+THT 조립 + 헤더 달린 MCU 보드면 손납땜 0**. 첫 펌웨어는 보드에 꽂기 전에 SuperMini USB-C로 올려 둘 수 있음

## 5. PCBWay에 물어볼 것

1. 무료 범위: **PCB만**인가, **SMT/THT 조립**·**부품 구매(turnkey)**까지인가? 조립 셋업비·스텐실 포함?
2. 부품: SGP40-D-R4·SHT45-AD1B·SCD41-D-R2를 PCBWay가 구해 줄 수 있나 (재고·리드 타임·가격)? 일부만 고객 공급(combo) 가능?
3. 고객 공급이면: 부품 여분 몇 개, 남은 것 돌려주나?
4. 사양: 2층·1.6mm·HASL 또는 ENIG, 약 51 × 86 + 꼬리판 약 14 × 12, **몇 장**까지 무료? 서로 다른 두 디자인을 한 판(패널, V-cut)에 넣어도 되나, 추가 요금?
5. 조립 수량·변형: 2대 중 **1대는 기본안 BOM, 1대는 대안 BOM**으로 나눠 조립 가능한가 (같은 PCB, DNP만 다름)?
6. 조립 공정 조건 — 데이터시트 때문에 꼭 필요
   - **세척 없음 (no-clean)**, 초음파 세척 없음, 컨포멀 코팅 없음 (SHT45·SGP40·SCD41·ZE07·ZE08)
   - SGP40은 **마지막 리플로 회차**, SCD41은 **리플로 1회**, 245°C 30초 이하, 기상 리플로·손납땜 안 됨 → 센서 칩은 한 면에 모아 마지막에
   - THT는 선택 납땜·손납땜 중 무엇인지, 센서 칩 근처 플럭스
7. 배송: 한국까지 배송비·특송사, 관세·부가세는 누가, 무료에 배송비 포함?
8. 대가 조건: 후기 형식(블로그·포럼·영상), 분량, 마감, **PCB에 PCBWay 로고 실크** 넣어야 하나, 저장소(GitHub)에 링크
9. 파일: KiCad 그대로 받나, Gerber + BOM + CPL(좌표) 양식 (PCBWay KiCad 플러그인 결과물로 되나)
10. 일정: 주문 → 받기 대략 며칠

## 6. 결정할 것 (사용자 확인 필요)

**이미 정함 (사용자 2026-12-14)**: 두 구성 겸용 PCB · 전원 입력은 USB-C · MCU는 **꽂는 개발 보드** (모듈 직접 실장은 취소), 최대한 작게 · 배터리 없음.

**닫힘·바뀜**: D3a·D3c·D3d → **D3** (전원 입력 A/B)로 합침 · ~~D7 NodeMCU 자리~~ (보드는 앞면 왼쪽 위) · ~~D16 BOOT·EN~~·~~D17 모듈 안테나~~ (보드에 달림)

| # | 결정 | A | B | 추천 |
|---|---|---|---|---|
| D0 | 1차 2대에 무엇을 실장 | 1대 대안 (보유 SEN68) + 1대 기본안 | 2대 모두 한 구성 | **A** (두 구성 검증, 보유품 활용) |
| D1 | SCD41 (대안) | 칩 자리 + **보유 모듈 1×4 구멍 자리**도 둠 (값 0) | 칩 자리만 | **A**. 1차 대안 보드에 칩을 실장할지는 PCBWay 조달(Q2) 보고 |
| D2 | SHT45·SGP40 위치 | 주기판 섬 + 슬롯 | 꼬리판 (V-cut, 판3 개구부, 4선) | **B** |
| D3 | 전원 입력 | **A. SuperMini USB-C → 5V 핀** (전원·업로드·로그 하나) | B. PCB USB-C → 보드 5V 핀 (+ 역류 방지) | **A**. 단 "PCB의 전원 입력은 USB-C"가 PCB 커넥터를 뜻하면 B (사용자 확인) |
| D3b | 입력 보호 (B안일 때) | PPTC 퓨즈 + TVS | 없음 | **A** (값 $0.3). A안이면 TVS 자리만 |
| D4 | TFT 연결 | PCB 암 소켓에 직접 꽂기 | 수 헤더 + 리본 | **A** (깊이 이득, TFT 핀 길이 실측 뒤 소켓 높이) |
| D5 | 센서 LDO | A·B·C 3개 (C는 대안만) | 1개 | **A** |
| D6 | ZE07·ZE08 | 소켓 | 직접 납땜 | **A** (수명 2~5년 교체) |
| D8 | 보드 위치 | P1 판1 자리 | P2 판3 자리 | **P1** |
| D9 | MCU 보드 헤더 | 헤더 달린 판매품을 삼 | 헤더를 직접 납땜 | **A** (손납땜 0) |
| D10 | 조립 범위 | PCB만 받고 직접 조립 | SMT+THT 조립 맡김 | **B** (무료 범위에 따라, Q1) |
| D11 | 층수 | 2층 | 4층 | **2층** |
| D12 | 부저 종류 | 패시브 MLT-8530 | 액티브 9.6 × 9.6 | **A** (부팅 때 삑 없음, 소리 구분) |
| D13 | 핀 표·줄이기 | [1.8](#18-핀-배정-esp32-s3-supermini-제안) SuperMini 표 (TFT RST → RC, ZE08 6·부저 7·터치 IRQ 3·터치 CS 43·ZE07 44) | 터치 IRQ도 폴링해 1핀 남김 | **A** (잃는 것 거의 없음), 여유가 필요하면 B |
| D13b | 소켓 높이 | 낮은 암 소켓 (약 5.0) | 일반 8.5 | **A** (깊이 약 3.5 더 줄어듦, 실물 물림 확인) |
| D14 | MCU 보드 | **ESP32-S3 SuperMini** | ESP32-C6 SuperMini (Thread·Matter) / XIAO S3·C6 (+ 확장 칩) | **A** (지금 펌웨어 길, 줄이기 1핀으로 16개) |
| D15 | SmartThings 연동 | Edge LAN 드라이버 유지 | Matter (S3는 Wi-Fi, C6는 Thread) | **A** (VOC·NOx 지수·센서 상태·설정이 Matter에 없음). Matter는 나중에 따로 |

- 요구사항·결정 ID는 사용자가 고른 뒤 `docs/spec/`에 (PM이 배정)
- 이 문서 밖에서 바뀔 것 (목록만): 펌웨어 **S3 SuperMini env** (QIO 4MB + QSPI PSRAM 2MB, 지금 OTA 파티션, USB CDC)·`pins_esp32s3.h` (SuperMini 표, TFT RST 없음)·ADC 분압 다시 검증, 구성 자동 판별·SEN63C 읽기·SGP40 드라이버 + VOC Gas Index·ZE08 파서·부저(LEDC), Edge 드라이버 (구성에 따라 NOx·HCHO 출처), UI 항목, DES-HW-03·04·DES-PWR-01~04·DEC-HW-14 (NodeMCU-32S → S3 SuperMini), `docs/firmware-upload.md` (USB 업로드 방법), 데이터시트 README (SGP40·ZE08)

## 7. 설계 도구와 다음 단계

- 도구: **KiCad** (무료, 추천)
  - PCBWay KiCad 플러그인으로 Gerber·BOM·좌표 파일 한 번에. **DNP 필드로 BOM 두 벌** (기본안 / 대안)
  - 3D STEP 내보내기 → `docs/cad/` build123d 케이스 모델에 넣어 간섭 검사
  - SHT4x·SGP40·SCD4x 풋프린트: KiCad 라이브러리에 있으면 쓰되 데이터시트 그림(SHT4x Fig 17, SGP40 Fig 14, SCD4x Fig 4)과 대조. ZE07·ZE08·SuperMini 소켓은 실측으로 새로
  - 대안: EasyEDA (LCSC 부품 연동 쉬움, JLC 쪽에 맞춰짐)
- 다음 단계
  1. 결정 D0~D15 + PCBWay 답 (Q1~Q10)
  2. 실측: **S3 SuperMini 핀 순서·줄 간격·VBUS↔5V 경로·쌓기 높이**, **TFT 핀 길이·순서**, ZE07 핀 상태·위치, **ZE08 외형·핀 간격·높이·전류**, 백라이트 전류 (DES-HW-05), MLT-8530 코일 저항 (데이터시트)
  3. 펌웨어 먼저 (PCB 기다리는 동안): S3 SuperMini를 사서 env 빌드·브레드보드 bring-up (TFT RC 리셋, UART0 핀 43·44 사용 확인)
  4. 데이터시트 받기: SGP40 v1.2, ZE08-CH2O (사는 모델 판), MLT-8530, SuperMini 회로도 (판매처) → `docs/datasheets/`
  5. 회로도 (KiCad): 위 블록 그대로, ERC
  6. 레이아웃: 외곽은 case-cad와 같이 (v3), 앞·뒷면 배치는 [concept-faces.svg](concept-faces.svg) 출발, DRC
  7. 3D 연동: KiCad STEP → `docs/cad/` 조립·간섭 검사 → 케이스 v3 도면
  8. 주문 → 받아서 bring-up (RSSI를 NodeMCU와 비교, I2C 스캔으로 기본안 0x44·0x59·0x6B, 대안 0x44·0x62·0x6B)

## 부록: 요구사항 후보 (확인 대기)

사용자 확인 전이라 `docs/spec/requirements.md`에 넣지 않음. 사용자가 이미 말한 것은 "사용자 결정"으로 표시.

- (사용자 결정 2026-12-14) 두 센서 구성 (기본안 / 대안)을 같은 PCB에서 실장만 바꿔 지원
- (사용자 결정 2026-12-14) 전원 입력은 PCB의 USB-C
- (확인 대기) 센서·전원·연결을 한 장의 PCB에 모아 손납땜 없이 조립
- (사용자 결정 2026-12-14) MCU는 꽂는 개발 보드 (모듈 직접 실장 안 함), 최대한 작게, 배터리 없음
- (확인 대기) MCU는 ESP32-S3 SuperMini (DEC-HW-14 대체 후보)
- (확인 대기) SuperMini USB-C 하나로 전원·업로드·로그 (A안)
- (확인 대기) MCU 보드·TFT·ZE07·ZE08은 소켓·케이블로 교체 가능
- (확인 대기) PCB 조립은 업체 SMT/THT, 세척·코팅 없음
- (확인 대기) 펌웨어가 부팅 때 센서 구성을 자동 판별
- (확인 대기, REQ-HW-20 부저 후보와 묶음) 부저: 경고·확인음, 부팅 때 소리 없음, 취침 모드에서 끔, 음량·끄기 설정, 부저 GPIO 7 · ZE08 수신 GPIO 6 (S3 SuperMini)

## 참고

- 데이터시트 (로컬 `docs/datasheets/`, [README](../datasheets/README.md)): SHT4x v7.3 §5.1~5.3·6.1·10, SCD4x v1.7 표 1·§2.1·2.3·4.1~4.5, SEN6x v1.0 개요·표 6·§2.1·3 표 16·17·§4.8.17·§5.1, ZE07-CO v1.7 Fig1·Fig2·Cautions
- 로컬에 없는 자료 (2026-12-14 웹에서 읽음)
  - SGP40 데이터시트 v1.2: [sensirion.com/file/datasheet_sgp40](https://sensirion.com/file/datasheet_sgp40)
  - ZE08-CH2O 매뉴얼 v1.0 사본: [static.chipdip.ru DOC036395650](https://static.chipdip.ru/lib/395/DOC036395650.pdf) (치수 없음), ZE08B 비교 [winsen ze08b-ch2o](https://www.winsen-sensor.com/d/files/manual/ze08b-ch2o.pdf) (검색 요약만)
  - 소형 보드 핀 표 (2026-12-14 읽음): [espboards ESP32-S3 Super Mini](https://espboards.dev/esp32/esp32-s3-super-mini/) · [esp32.co.uk S3 SuperMini](https://esp32.co.uk/esp32-s3-supermini-pinout-safe-gpios-usb-psram/) · [espboards ESP32-C6 Super Mini](https://www.espboards.dev/esp32/esp32-c6-super-mini/) · [esp32.co.uk C6 SuperMini](https://esp32.co.uk/esp32-c6-supermini-pinout-safe-gpios/) · [Seeed XIAO ESP32C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started) · [Seeed XIAO ESP32S3](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started)
  - (취소된 모듈 실장 안 자료) ESP32-S3-MINI-1/1U 데이터시트 v1.7: [espressif.com](https://www.espressif.com/sites/default/files/documentation/esp32-s3-mini-1_mini-1u_datasheet_en.pdf) · ESP32-C6-MINI-1/1U v1.5: [espressif.com](https://www.espressif.com/sites/default/files/documentation/esp32-c6-mini-1_mini-1u_datasheet_en.pdf)
  - SmartThings Matter 공기질 하위 드라이버: [SmartThingsEdgeDrivers matter-sensor/air_quality_sensor](https://github.com/SmartThingsCommunity/SmartThingsEdgeDrivers/tree/main/drivers/SmartThings/matter-sensor/src/sub_drivers/air_quality_sensor) (2026-08-26 커밋 8f2511c)
  - ESP32 데이터시트 v5.3: [documentation.espressif.com](https://documentation.espressif.com/esp32_datasheet_en.pdf) (약한 풀업 약 75µA. 핀별 리셋 상태 표는 글자가 깨져 확인 못 함)
- 가격·재고 스냅숏 (2026-12-14 검색, 날짜 불명 포함)
  - SCD41: [LCSC C3659294 datasheet](https://datasheet.lcsc.com/lcsc/2312280726_Sensirion-SCD41-D-R2_C3659294.pdf) · [JLCPCB C3659294](https://jlcpcb.com/partdetail/Sensirion-SCD41_DR2/C3659294) · [ichome](https://ichome.com/product-detail/sensirion/scd41-d-r2)
  - SHT45: [LCSC C5221601 datasheet](https://datasheet.lcsc.com/lcsc/2304140030_Sensirion-SHT45-AD1B-R2_C5221601.pdf) · [Octopart](https://octopart.com/part/sensirion/SHT45-AD1B-R2) · [FindChips](https://www.findchips.com/search/SHT45-AD1B-R2)
  - SGP40: [DigiKey SGP40-D-R4](https://www.digikey.com.br/en/products/detail/sensirion-ag/SGP40-D-R4/12820419)
  - SEN63C: [Farnell IT](https://it.farnell.com/en-IT/sensirion/sen63c-sin-t/environmental-sensor-mod-0-to/dp/4785273) · [DigiKey KR](https://www.digikey.kr/en/products/detail/sensirion-ag/SEN63C-SIN-T/28376966) · [JLCPCB C52088895](https://jlcpcb.com/partdetail/Sensirion-SEN63C_SINT/C52088895)
  - ZE08-CH2O: [xonelec](https://xonelec.com/mpn/winsen/ze08ch2o) · [Electropeak](https://electropeak.com/ze08-ch2o-formaldehyde-concentration-measurement-module)
  - (취소된 안) MCU 모듈: [LCSC ESP32-S3-MINI-1 C2913206](https://www.lcsc.com/product-detail/C2913206.html) · [LCSC ESP32-C6-MINI-1 C5736265](https://www.lcsc.com/product-detail/C5736265.html)
  - 부저: [LCSC MLT-8530 C94599](https://www.lcsc.com/product-detail/C94599.html) · [MLT-5020 C94598](https://www.lcsc.com/product-detail/C94598.html) · [GSD9605YB C255327](https://www.lcsc.com/product-detail/C255327.html)
- PCBWay: [조립 견적](https://www.pcbway.com/quotesmt.aspx) · [조립 능력](https://www.pcbway.com/assembly-capabilities.html) · [조립 FAQ](https://pcbway.com/assembly-faq.html)
