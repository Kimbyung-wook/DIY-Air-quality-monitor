# PCB 인쇄 (실크) 표시

- 사용자 (2026-12-16): "기판 인쇄에 극성, 핀 이름, 비움 표시 넣어줘"
- 목적: 부품을 납땜할 때 헷갈리지 않게
- 상태: **규칙과 목록까지**. 실제로 그리는 것은 레이아웃 때 (실측과 사용자 승인 뒤)
- 표는 회로도 부품의 `Silk` 칸에서 만듦 → 고칠 곳은 [silk_data.py](kicad/silk_data.py) 하나

## 공통 규칙

| 항목 | 값 | 근거 |
|---|---|---|
| 글자 높이 | 보통 1.0, **최소 0.8** | PCBWay 최소 0.8 [^cap] |
| 선 굵기 | **0.15 이상** | PCBWay 최소 0.15 [^cap] |
| 굵기 : 높이 | 약 1 : 5 | PCBWay 권장 [^cap] |
| 인쇄끼리 사이 | 0.13 이상 | PCBWay 5 mil [^silk] |
| 글자 ↔ 패드·구멍 | 0.15 이상 | PCBWay는 수치 없이 "겹치지 않게" [^silk]. 0.15는 우리 값 |
| 글자 방향 | 두 방향만 (가로, 왼쪽으로 눕힌 세로) | PCBWay 권장 [^silk] |
| 색 | 흰색 | 추가 비용 없음 [^cap] |

- **극성·방향은 몸체 밖에**: 부품을 단 뒤에도 보여야 함. 값과 비움은 몸체 밑도 됨 (달기 전에만 보면 됨)
- 패드·구멍 위에는 글자 없음 (납땜 창에서 잘려 나갈 수 있음)
- 뒷면 글자는 뒤에서 읽히게 뒤집음
- 자리가 모자라면 **극성 > 핀 이름 > 비움 > 값** 순서로 남김. 경고는 핀 이름과 같은 순위
- **한글은 안 씀**: 공식 페이지에서 되는지 못 찾음 → 영문·기호로 쓰고 아래 표로 풀이

## 인쇄 풀이

**비움·조건** — 아무 표시가 없으면 **꼭 다는 부품**

<!-- 비움 -->
| 인쇄 | 뜻 |
|---|---|
| `DNP` | **비움**. 평소 달지 않음 (Do Not Populate) |
| `HOLES` | 구멍만 둠. 핀헤더는 필요할 때 |
| `IF QT4` | 비움. QT4 (SEN6x 보드용 5V 커넥터)를 쓸 때만 |
| `IF NO QT3` | 비움. SCD41 보드 (QT3)를 못 사서 보유 모듈을 꽂을 때만 |
| `IF J11` | 비움. J11 (1×4 소켓)을 달 때만 |
| `BOARD ONLY` | 센서를 보드로 쓸 때만 (칩을 안 달 때) |
| `CHIP ONLY` | 센서 칩을 PCB에 바로 달 때만 |
| `SEN68 ONLY` | SEN68 구성만 |
| `SEN63C ONLY` | SEN63C 조합만 |
| `SEN68+BOARD` | SEN68 구성이고 SCD41을 보드로 쓸 때만 |
| `SEN63C+BOARD` | SEN63C 조합이고 SGP40을 보드로 쓸 때만 |
| `SEN68+CHIP` | SEN68 구성이고 칩을 달 때만 |
| `SEN63C+CHIP` | SEN63C 조합이고 칩을 달 때만 |
| `LINKED` | 부품 없음. 처음부터 패턴으로 이어짐 |
| `OPEN` | 부품 없음. 평소 열린 채 둠 |
<!-- /비움 -->

**극성·방향**

<!-- 극성 -->
| 기호 | 그리는 법 |
|---|---|
| `+` | + 쪽 구멍·패드 옆에 `+` |
| `K BAR` | 캐소드 쪽에 굵은 선, 몸체 밖에 `K` |
| `DOT 1` | 1번 핀 옆에 점, 몸체 밖 |
| `BODY` | 몸체 외곽선 (다리 수·꺾인 모서리로 방향이 보이게) |
| `SQ 1` | 1번 핀 구멍은 네모 패드, 옆에 `1` |
| `USB <` | USB-C 쪽에 `USB <` (왼쪽 옆벽) |
<!-- /극성 -->

**경고**

<!-- 경고 -->
| 인쇄 | 뜻 |
|---|---|
| `CUT R1 FIRST` | 5V를 넣기 전에 R1 패턴을 자름 (안 자르고 USB도 꽂으면 두 5V가 부딪힘) |
| `CUT LDO OUT FIRST` | 불량 레귤레이터의 출력 (R2·R3·R4)을 먼저 자른 뒤 이음 |
| `NO LDO ONLY` | LDO 빼고 잇기: 그 레일의 레귤레이터가 없거나 출력을 자른 뒤에만 |
| `NOT WITH C1` | C1과 C2는 하나만 |
| `NOT WITH C2` | C1과 C2는 하나만 |
| `470u MODULE ONLY` | 모듈 HW-764와 짝. TLV1117LV33 칩에는 전해 금지 |
| `NOT WITH MODULE` | 모듈 HW-764를 달면 비움 (몸통에 걸림) |
| `MODULE+470u / TLV+10u` | 모듈은 470µF와, TLV1117LV33 칩은 세라믹 10µF와 짝. 둘 중 하나만 |
| `R ONLY` | `R만`: 선으로 바로 잇지 말 것 |
| `WIRE OK` | 두 구멍 사이에 선 `-`을 그림: 선으로 이어도 됨 |
| `CUT BOTH + SOLDER` | SDA↔SCL을 바꿀 때: 두 곳 다 자르고 두 곳 다 반대쪽을 납땜 |
| `CUT BOTH + SOLDER, BEFORE BOARD` | 위와 같음. 센서 보드를 달기 전에 (달면 손이 잘 안 닿음) |
| `CUT + SOLDER` | 자르고 반대쪽을 납땜 |
| `CHECK 1-2 POWER` | `1×4 전원 순서 확인!`: 모듈을 꽂기 전에 핀 1·2 전압을 잼 |
| `R28+R29 / R30+R31` | 나란히 둘만. R28·R30이나 R29·R31을 같이 달면 전원 단락 |
| `5V! SEN6x ONLY` | `5V · SEN6x 전용`: 레귤레이터 없는 3.3V 보드를 꽂으면 고장 |
| `CHIP OR BOARD` | 칩 또는 보드 하나만 (I2C 주소가 같음) |
| `GH OR QT4` | SEN6x는 GH와 QT4 중 하나에만 |
| `3V3 ONLY` | 3.3V 커넥터. SEN6x 보드는 QT4에 |
| `ZE08, NOT ZE08B` | ZE08B는 핀 순서가 달라 꽂으면 고장 |
| `DO NOT JOIN 5V-3V3` | 전원끼리 잇지 말 것. 점퍼선으로 5V를 3.3V에 이으면 ESP32 고장 |
| `NO CONNECTION` | 전기 연결 없음. 화면을 받치기만 함 |
| `PMOS: CUT JP1` | Q1을 달 때는 JP1을 먼저 자름 |
<!-- /경고 -->

## 부품별 표시

부품 번호 (R1, C2 …)는 모든 부품에 함께 인쇄

<!-- 부품 -->
**전원**

| 부품 | 면 | 값·이름 | 극성·방향 | 비움·조건 | 경고 |
|---|---|---|---|---|---|
| R1 | 앞 | `5V IN` |  | `LINKED` | `WIRE OK` |
| C1 | 앞 | `470u SMD` | `+` | `CHIP ONLY` | `NOT WITH C2` |
| C2 | 앞 | `1000u` | `+` | `BOARD ONLY` | `NOT WITH C1` |
| TP1 | 미정 | `5V IN` |  |  | `CUT R1 FIRST` |
| R5 | 앞 | `A-B` |  | `DNP` | `CUT LDO OUT FIRST` |
| R6 | 앞 | `B-C` |  | `DNP` | `CUT LDO OUT FIRST` |
| JP16 | 앞 | `MCU 3V3 > A` |  | `OPEN` | `NO LDO ONLY` |
| JP17 | 앞 | `MCU 3V3 > B` |  | `OPEN` | `NO LDO ONLY` |
| JP18 | 앞 | `MCU 3V3 > C` |  | `OPEN` | `NO LDO ONLY` |
| U2 | 앞 | `HW-764 A` | `BODY` |  | `MODULE+470u / TLV+10u` |
| C3~C5 | 앞 | `10u` |  | `DNP` | `NOT WITH MODULE` |
| R2 | 앞 | `A OUT` |  | `LINKED` | `WIRE OK` |
| C6~C8 | 앞 | `10u/22uT` | `+` | `DNP` | `NOT WITH MODULE` |
| C9 | 앞 | `470u A` | `+` |  | `470u MODULE ONLY` |
| U3 | 앞 | `HW-764 B` | `BODY` |  | `MODULE+470u / TLV+10u` |
| R3 | 앞 | `B OUT` |  | `LINKED` | `WIRE OK` |
| C10 | 앞 | `470u B` | `+` |  | `470u MODULE ONLY` |
| U4 | 앞 | `HW-764 C` | `BODY` | `SEN68 ONLY` | `MODULE+470u / TLV+10u` |
| R4 | 앞 | `C OUT` |  | `LINKED` | `WIRE OK` |
| C11 | 앞 | `470u C` | `+` | `SEN68 ONLY` | `470u MODULE ONLY` |

**MCU·시험 핀**

| 부품 | 면 | 값·이름 | 극성·방향 | 비움·조건 | 경고 |
|---|---|---|---|---|---|
| U1 | 앞 | `NodeMCU-32S` | `USB <` |  |  |
| J1·J2 | 앞 |  |  | `HOLES` |  |
| J3·J4 | 앞 |  |  | `HOLES` | `DO NOT JOIN 5V-3V3` |

**전압 측정**

| 부품 | 면 | 값·이름 | 극성·방향 | 비움·조건 | 경고 |
|---|---|---|---|---|---|
| R9~R11 | 앞 | `100k 5V` |  |  | `R ONLY` |
| C12~C15 | 앞 | `100n` |  |  |  |
| R12·R13 | 앞 | `100k A` |  |  | `R ONLY` |
| R14·R15 | 앞 | `100k B` |  |  | `R ONLY` |
| R16·R17 | 앞 | `100k C` |  |  | `R ONLY` |

**화면·부저**

| 부품 | 면 | 값·이름 | 극성·방향 | 비움·조건 | 경고 |
|---|---|---|---|---|---|
| J5 | 앞 | `TFT` | `SQ 1` |  |  |
| R7 | 앞 | `SCK` |  | `LINKED` | `WIRE OK` |
| R8 | 앞 | `MOSI` |  | `LINKED` | `WIRE OK` |
| JP1 | 미정 | `BL` |  | `LINKED` |  |
| Q1 | 미정 | `AO3401A` | `BODY` | `DNP` | `PMOS: CUT JP1` |
| R25 | 미정 | `10k` |  | `DNP` |  |
| J6 | 앞 | `TFT SD` |  |  | `NO CONNECTION` |
| R22 | 앞 | `15R` |  |  | `R ONLY` |
| C16 | 앞 | `47u` | `+` | `DNP` |  |
| D1 | 앞 | `1N4148W` | `K BAR` |  |  |
| BZ1 | 앞 | `BUZZER` | `+` |  |  |
| Q2 | 앞 | `MMBT3904` | `BODY` |  |  |
| R23 | 앞 | `1k` |  |  |  |
| R24 | 앞 | `4k7` |  | `DNP` |  |
| TP2 | 뒤 | `SCK` |  |  |  |
| TP3 | 뒤 | `MOSI` |  |  |  |
| TP4 | 뒤 | `MISO` |  |  |  |
| TP5 | 뒤 | `CS` |  |  |  |
| TP6 | 뒤 | `DC` |  |  |  |
| TP7 | 뒤 | `RST` |  |  |  |
| TP8 | 뒤 | `BL` |  |  |  |
| TP9 | 뒤 | `TCS` |  |  |  |
| TP10 | 뒤 | `TIRQ` |  |  |  |
| TP11 | 뒤 | `BUZ` |  |  |  |
| TP12 | 뒤 | `CO` |  |  |  |
| TP13 | 뒤 | `HCHO` |  |  |  |

**I2C 커넥터**

| 부품 | 면 | 값·이름 | 극성·방향 | 비움·조건 | 경고 |
|---|---|---|---|---|---|
| J7 | 뒤 | `QT1 SGP40` | `DOT 1` | `SEN63C+BOARD` | `3V3 ONLY` |
| JP2·JP3 | 뒤 | `QT1 SDA/SCL` |  | `LINKED` | `CUT BOTH + SOLDER` |
| J8 | 뒤 | `QT2 SHT45` | `DOT 1` | `BOARD ONLY` | `3V3 ONLY` |
| JP4·JP5 | 뒤 | `QT2 SDA/SCL` |  | `LINKED` | `CUT BOTH + SOLDER` |
| J9 | 뒤 | `QT3 SCD41` | `DOT 1` | `SEN68+BOARD` | `3V3 ONLY` |
| JP6·JP7 | 뒤 | `QT3 SDA/SCL` |  | `LINKED` | `CUT BOTH + SOLDER, BEFORE BOARD` |
| J10 | 뒤 | `GH SEN68/63C` | `DOT 1` |  | `GH OR QT4` |
| JP8·JP9 | 뒤 | `GH SDA/SCL` |  | `LINKED` | `CUT BOTH + SOLDER, BEFORE BOARD` |
| C17 | 미정 | `100n` |  | `DNP` |  |
| J11 | 뒤 | `SCD41 MODULE` | `SQ 1` | `IF NO QT3` | `CHECK 1-2 POWER` |
| JP10·JP11 | 뒤 | `J11 SDA/SCL` |  | `LINKED` | `CUT BOTH + SOLDER` |
| R30·R28·R29·R31 | 뒤 | `0R` |  | `IF J11` | `R28+R29 / R30+R31` |
| R18·R20 | 앞 | `10k SDA` |  | `CHIP ONLY` | `R ONLY` |
| R19·R21 | 앞 | `10k SCL` |  | `CHIP ONLY` | `R ONLY` |

**QT4·센서 칩**

| 부품 | 면 | 값·이름 | 극성·방향 | 비움·조건 | 경고 |
|---|---|---|---|---|---|
| Q3·Q4 | 앞 | `BSS138` | `BODY` | `IF QT4` |  |
| R26·R27 | 앞 | `22k` |  | `IF QT4` |  |
| JP12·JP13 | 뒤 | `QT4 SDA/SCL` |  | `LINKED` | `CUT BOTH + SOLDER, BEFORE BOARD` |
| J12 | 뒤 | `QT4 SEN6x` | `DOT 1` | `IF QT4` | `5V! SEN6x ONLY` |
| U5 | 뒤 | `SHT45` | `DOT 1` | `CHIP ONLY` | `CHIP OR BOARD` |
| R32~R34 | 뒤 | `0R` |  | `CHIP ONLY` |  |
| C18 | 뒤 | `100n` |  | `CHIP ONLY` |  |
| U6 | 뒤 | `SCD41` | `DOT 1` | `SEN68+CHIP` | `CHIP OR BOARD` |
| R35~R37 | 뒤 | `0R` |  | `SEN68+CHIP` |  |
| C19 | 뒤 | `100n` |  | `SEN68+CHIP` |  |
| C20 | 뒤 | `10u` |  | `SEN68+CHIP` |  |
| U7 | 뒤 | `SGP40` | `DOT 1` | `SEN63C+CHIP` | `CHIP OR BOARD` |
| R38 | 뒤 | `4R7` |  | `SEN63C+CHIP` |  |
| C21·C22 | 뒤 | `1u` |  | `SEN63C+CHIP` |  |

**가스 센서**

| 부품 | 면 | 값·이름 | 극성·방향 | 비움·조건 | 경고 |
|---|---|---|---|---|---|
| J13 | 뒤 | `ZE07-CO` | `BODY` |  |  |
| JP14 | 뒤 | `ZE07 TX/RX` |  | `LINKED` | `CUT + SOLDER` |
| J14 | 뒤 | `ZE08-CH2O` | `DOT 1` | `SEN63C ONLY` | `ZE08, NOT ZE08B` |
| JP15 | 뒤 | `ZE08 TX/RX` |  | `LINKED` | `CUT + SOLDER` |
<!-- /부품 -->

## 핀 이름

<!-- 핀 -->
| 자리 | 핀 이름 (번호=인쇄) |
|---|---|
| U2 HW-764 A | `1=GND 2=OUT 3=VIN` |
| U3 HW-764 B | `1=GND 2=OUT 3=VIN` |
| U4 HW-764 C | `1=GND 2=OUT 3=VIN` |
| U1 NodeMCU-32S | `1=3V3 2=EN 3=36 4=39 5=34 6=35 7=32 8=33 9=25 10=26 11=27 12=14 13=12 14=GND 15=13 16=SD2 17=SD3 18=CMD 19=5V 20=CLK 21=SD0 22=SD1 23=15 24=2 25=0 26=4 27=16 28=17 29=5 30=18 31=19 32=GND 33=21 34=RX 35=TX 36=22 37=23 38=GND` |
| J1 시험 핀 | `1=EN 2=GND 3=BOOT 4=IO14 5=SDA 6=SCL` |
| J2 시험 핀 | `1=GND` |
| J3 시험 핀 | `1=3V3_C 2=3V3_B 3=3V3_A 4=3V3_MCU` |
| J4 시험 핀 | `1=5V` |
| J5 TFT | `1=VCC 2=GND 3=CS 4=RST 5=DC 6=MOSI 7=SCK 8=LED 9=MISO 10=TCLK 11=TCS 12=TDIN 13=TDO 14=TIRQ` |
| J7 QT1 SGP40 | `1=GND 2=3V3 3=SDA 4=SCL` |
| J8 QT2 SHT45 | `1=GND 2=3V3 3=SDA 4=SCL` |
| J9 QT3 SCD41 | `1=GND 2=3V3 3=SDA 4=SCL` |
| J10 GH SEN68/63C | `1=3V3 2=GND 3=SDA 4=SCL 5=GND 6=3V3` |
| J11 SCD41 MODULE | `1=GND 2=3V3 3=SCL 4=SDA` |
| J12 QT4 SEN6x | `1=GND 2=5V 3=SDA 4=SCL` |
| J13 ZE07-CO | `5=GND 7=RXD 8=TXD 14=GND 15=5V` |
| J14 ZE08-CH2O | `3=GND 4=5V 5=RXD 6=TXD` |
<!-- /핀 -->

- `3V3`은 센서 레일, NodeMCU의 `3V3`만 보드 자체 3.3V
- NodeMCU 이름은 보드에 인쇄된 글자 그대로. 소켓 안쪽 (NodeMCU를 빼면 보임)에 전부, 뒷면 납땜 끝에는 `5V`·`3V3`·`GND`·`EN`만
- ZE07은 쓰는 다섯 핀만 이름을 적고, 두 줄의 양 끝에 번호 (1·5·6·15)
- ⚠ 실물로 맞춰 본 뒤 확정할 이름: NodeMCU, 화면 14핀, HW-764, SCD41 모듈, ZE08 ([핀 대조](kicad/README.md#핀-대조))

## 부품이 아닌 표시

<!-- 판 -->
| 면 | 인쇄 | 뜻 | 자리 |
|---|---|---|---|
| 앞 뒤 | `AQMON PCB v0.1 2026-__` | 판 이름·버전·날짜 | 빈 곳 |
| 앞 뒤 | `FRONT / BACK` | 화면 쪽 / 센서 쪽 | 위 변 가까이 |
| 앞 뒤 | `DNP = LEAVE EMPTY` | 약어 풀이 한 줄 | 앞: NodeMCU 밑 / 뒤: SEN68 자리 |
| 앞 | `USB <` | NodeMCU의 USB-C 쪽 | 왼쪽 변 |
| 앞 | `ANTENNA - NO METAL` | 안테나 자리 | 오른쪽 변, NodeMCU 밑 |
| 앞 | `외곽선 + TIE x2` | 1000µF를 눕히는 자리와 케이블 타이 구멍 | C2 둘레 |
| 뒤 | `외곽선 + SHT45 (+SGP40) M2.5` | 보드 자리와 볼트 | 왼쪽 아래 |
| 뒤 | `외곽선 + SCD41 M2.5` | 보드 자리와 볼트 | 오른쪽 위 |
| 뒤 | `외곽선 + SEN6x BOARD M2.5 (IF QT4)` | 보드 자리와 볼트, 평소 비움 | 왼쪽 위 |
| 뒤 | `외곽선 + ZE08 M2 (SEN63C ONLY)` | 모듈 자리와 볼트 | 오른쪽 위, SCD41과 겹침 |
| 뒤 | `외곽선 + ZE07` | 센서 몸통이 놓이는 방향 | 왼쪽 가운데 |
| 뒤 | `SEN68/63C ON REAR WALL` | 센서가 뒷벽에 붙는 자리 | 오른쪽 아래 |
| 앞 | `5V 4.7 MIN / 3V3 3.20-3.40` | 시험 핀에서 나와야 하는 전압 | 오른쪽 시험 핀 옆, 자리가 되면 |
<!-- /판 -->

- PCBWay 로고: 넣어야 하는지 답을 받은 뒤 결정 ([물어볼 것](concept.md#5-pcbway에-물어볼-것))

## 좁은 자리 (레이아웃 때 확인)

지금 자리 그림 (`gen_concept.py`)과 글자 높이 0.8로 어림. 부품 번호 세 글자는 약 2.3 × 0.8

| 자리 | 남는 곳 | 안 들어가는 것 | 대신 |
|---|---|---|---|
| **오른쪽 시험 핀** (J2~J4) | 저항 자리와 0.73 | `3V3_MCU`·`3V3_A` 같은 긴 이름 | 저항 자리를 왼쪽으로 0.8 옮기고 **한 글자** `5V M A B C G`, 풀이 `M=MCU 3V3, A/B/C=3V3 RAIL, G=GND`는 빈칸 옆. 긴 이름은 뒷면에 |
| **저항 22곳** | 한 자리 (5.4 × 4.2)에서 위아래 0.7, 옆 1.3 | 번호와 값을 둘 다 | 번호는 옆에 세로로, 값과 `R ONLY`는 같은 값끼리 묶은 테두리에 한 번 (100k 9개, 10k 4개) |
| **470µF 3개** (C9~C11) | 몸체 사이 0.2 | 몸체 밖 글자 | `+`는 원과 원 사이 모서리 틈 (약 2.4 × 1.2)에. 값은 몸체 밑 |
| **HW-764 3개** (U2~U4) | 모듈 위쪽 1.0, 사이 0.3 | 경고 문구, 모듈을 단 뒤의 핀 이름 | 핀 이름은 모듈 위쪽 1.0 띠에 0.8로. 짝 안내 (`MODULE+470u …`)는 빈 곳에 한 번 |
| **화면 14핀** (J5) | 아래 NodeMCU 소켓과 1.1, 위는 격벽 자리 | 14개 이름 전부 | `1`·`VCC`·`GND`·`TIRQ`만 앞면, 전체는 뒷면 납땜 끝 옆 |
| 왼쪽 시험 핀 (J1) 아래 세 개 | 1000µF 몸체까지 3.5, 다리 구멍 두 개가 끼어 있음 | – | `EN`·`GND`·`BOOT`를 다리 구멍을 피해 놓으면 들어감. 캡을 단 뒤에도 보이는지 확인 |
| QT2 (J8) | 위 ZE07 소켓과 0.9, 아래 볼트와 0.6 | 핀 이름 네 개를 한 줄로 | 1번 점과 `GND`만 바로 옆, 네 이름은 SHT45 보드가 놓일 자리에 (보드를 달기 전에 보임) |
| 분압 캡 (C12~C15), 부저 구동 (Q2·D1) | 칸이 거의 참 | 값 | 캡은 `100n x4` 한 번. Q2·D1은 번호와 `K`만, 값은 이 문서에서 |
| 바꿈 자리 (JP2~JP13) | 서로 0.1~0.2 | 자리마다 긴 경고 | 이름은 자리마다, `CUT BOTH + SOLDER`는 묶음마다 한 번 |

- 자리가 아직 안 정해진 것 (표의 "미정"): TP1 (5V IN), JP1·Q1·R25 (백라이트), C17
- TP1 옆의 `CUT R1 FIRST`는 줄이거나 빼지 않음

## 다시 만들기

```powershell
python docs/pcb/kicad/gen_schematic.py
```

```powershell
python docs/pcb/gen_silk.py
```

```powershell
python docs/pcb/kicad/check_schematic.py
```

- 검사하는 것: 안 다는 부품의 비움·조건이 변형 4개의 실장 목록과 같은지 · 극성 부품 31개에 표시가 있는지 · **인쇄할 핀 이름이 실제 연결과 같은지** · `R ONLY` 자리 · 영문만 썼는지
- 못 하는 것: 글자가 실제로 들어가는지, 풋프린트의 1번 핀 방향 (레이아웃 때)

[^cap]: [PCBWay 제작 능력](https://www.pcbway.com/capabilities.html)의 Standard PCB 표 (2026-12-16 확인). 구리를 깎아 만드는 글자 (etched)는 더 크게 잡는 다른 표가 있고, 여기서는 안 씀
[^silk]: [PCBWay 실크 안내](https://www.pcbway.com/pcb_prototype/PCB_Silkscreen.html) (2026-12-16 확인)
