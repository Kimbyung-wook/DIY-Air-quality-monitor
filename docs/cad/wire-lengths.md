# 선 길이 (3D 뷰어 경로 근사)

- 생성기 0dd6a2a, `export_viewer.py`가 만듦. 하네스 [`docs/wiring-harness.md`](../wiring-harness.md) 길이 칸 **확인용** (확정 값 아님)
- 경로 = 판 정면 2D 경로(fold-panel-wiring.svg와 같음)를 판 높이에 올린 꺾은선 + 판 사이 건너기. 휘는 반지름·여유 고리·납땜 꼬리 없음 → 실제 자를 길이는 + 여유
- TFT 점퍼 T01~T14 (사용자 2026-12-12 "격벽 안쪽으로 정리"): 하우징 뒤 끝 → 판1+판2 위 컷아웃 → 격벽 왼쪽 선 통로 (다발 4열 × 4층) → 통로 아래 끝에서 갈라져 NodeMCU 패드, T01 VCC·T02 GND도 NodeMCU 5V·GND 핀에 직접 (생성기 55c5886, ~~레인 칸 4~~). 하우징 안 길이·핀 순서(▲ 핀 1 = 왼쪽 가정) 미반영

| 번호 | 연결 | 신호 | 길이 (mm, 근사) |
|---|---|---|---|
| W01 | NodeMCU 5V → 레인 칸 1 5V | 5V | 62 |
| W02 | NodeMCU GND → 레인 칸 1 GND | GND | 50 |
| W03 | NodeMCU IO22 → 레인 칸 1 SCL | I2C SCL | 68 |
| W04 | NodeMCU IO21 → 레인 칸 1 SDA | I2C SDA | 62 |
| W11 | 분압 ② 탭 → IO35 | ADC 분압 | 58 |
| W09 | 분압 ① 탭 → IO34 | ADC 분압 | 60 |
| W13 | ZE07 Vin → 레인 칸 2 5V | 5V | 42 |
| W14 | ZE07 GND → 레인 칸 2 GND | GND | 42 |
| W15 | ZE07 TXD → IO16 | UART ZE07 TXD → RX | 120 |
| W19 3.3V | QT② 끝 3.3V → 레인 칸 3 | 센서 3.3V | 4 |
| W19 GND | QT② 끝 GND → 레인 칸 3 | GND | 5 |
| W19 SCL | QT② 끝 SCL → 레인 칸 3 | I2C SCL | 8 |
| W19 SDA | QT② 끝 SDA → 레인 칸 3 | I2C SDA | 11 |
| W18 3.3V | QT① 끝 3.3V → 레인 칸 4 | 센서 3.3V | 4 |
| W18 GND | QT① 끝 GND → 레인 칸 4 | GND | 5 |
| W18 SCL | QT① 끝 SCL → 레인 칸 4 | I2C SCL | 9 |
| W18 SDA | QT① 끝 SDA → 레인 칸 4 | I2C SDA | 12 |
| W17 GND | QT③ 끝 → SCD41 GND | GND | 26 |
| W17 VDD | QT③ 끝 → SCD41 VDD | 센서 3.3V | 25 |
| W17 SCL | QT③ 끝 → SCD41 SCL | I2C SCL | 25 |
| W17 SDA | QT③ 끝 → SCD41 SDA | I2C SDA | 26 |
| W06 + | 1000µF (5V) + → 레인 5V (띠 뒤) | 5V | 5 |
| W06 − | 1000µF (5V) − → 레인 GND (띠 뒤) | GND | 5 |
| W07 + | 1000µF (3.3V) + → 레인 3.3V (띠 뒤) | 센서 3.3V | 5 |
| W07 − | 1000µF (3.3V) − → 레인 GND (띠 뒤) | GND | 5 |
| W08 | 분압 ① 입력 ← 5V | 5V | 4 |
| W10 | 분압 ② 입력 ← 센서 3.3V | 센서 3.3V | 2 |
| W08·W10 GND | 분압 GND | GND | 0 |
| W18 QT① | QT① 케이블 SEN6x 보드 위 → 테이프 힌지 2 → 판2 → 테이프 힌지 1 컷아웃 → 판1 레인 옆 (칸 4) | STEMMA QT 4가닥 (3.3V·GND·SCL·SDA) | 130 |
| W19 QT② | QT② 케이블 SHT45 위 → 테이프 힌지 2 → 판2 → 테이프 힌지 1 컷아웃 → 판1 레인 옆 (칸 3) | STEMMA QT 4가닥 (3.3V·GND·SCL·SDA) | 112 |
| W17 QT③ | QT③ 케이블 SHT45 아래 → 테이프 힌지 2 → SCD41 | STEMMA QT 4가닥 (3.3V·GND·SCL·SDA) | 84 |
| T01 | TFT VCC → NodeMCU 5V | 5V | 84 |
| T02 | TFT GND → NodeMCU GND | GND | 140 |
| T03 | TFT CS → NodeMCU IO27 | TFT CS | 96 |
| T04 | TFT RESET → NodeMCU IO25 | TFT RST | 106 |
| T05 | TFT DC → NodeMCU IO26 | TFT DC | 114 |
| T06 | TFT SDI(MOSI) → NodeMCU IO23 | SPI MOSI | 171 |
| T07 | TFT SCK → NodeMCU IO18 | SPI SCK | 144 |
| T08 | TFT LED → NodeMCU IO32 | 백라이트 PWM | 130 |
| T09 | TFT SDO(MISO) → NodeMCU IO19 | SPI MISO | 160 |
| T10 | TFT T_CLK → NodeMCU IO18 | SPI SCK | 153 |
| T11 | TFT T_CS → NodeMCU IO33 | 터치 CS | 138 |
| T12 | TFT T_DIN → NodeMCU IO23 | SPI MOSI | 187 |
| T13 | TFT T_DO → NodeMCU IO19 | SPI MISO | 172 |
| T14 | TFT T_IRQ → NodeMCU IO4 | 터치 IRQ | 155 |

- QT 케이블 (경로 + 가장 긴 끝): W17 QT③ 약 110, W18 QT① 약 141, W19 QT② 약 122 (200 고정, QT③ 종류는 하네스 확인 필요)
- 없는 선: W05 (AMS1117 꽂음), W12 (100nF 다리), W16 (GH 동봉)
