# 선 길이 (3D 뷰어 경로 근사)

- 생성기 c1eb8b5 (검사 때 HEAD c1a9b85), `export_viewer.py`가 만듦. 하네스 [`docs/wiring-harness.md`](../wiring-harness.md) 길이 칸 **확인용** (확정 값 아님)
- 경로 = 판 정면 2D 경로(fold-panel-wiring.svg와 같음)를 판 높이에 올린 꺾은선 + 판 사이 건너기. 휘는 반지름·여유 고리·납땜 꼬리 없음 → 실제 자를 길이는 + 여유
- TFT 점퍼 T01~T14: 하우징 뒤 끝 → 판1+판2 위 컷아웃 → 지지판 ↔ 판1 사이 → 패드. 하우징 안 길이·핀 순서(▲ 핀 1 = 왼쪽 가정) 미반영

| 번호 | 연결 | 신호 | 길이 (mm, 근사) |
|---|---|---|---|
| W02 | NodeMCU GND → 레인 칸 1 GND | GND | 40 |
| W01 | NodeMCU 5V → 레인 칸 1 5V | 5V | 58 |
| W03 | NodeMCU IO22 → 레인 칸 1 SCL | I2C SCL | 63 |
| W04 | NodeMCU IO21 → 레인 칸 1 SDA | I2C SDA | 56 |
| W09 | 분압 ① 탭 → IO34 | ADC 분압 | 18 |
| W11 | 분압 ② 탭 → IO35 | ADC 분압 | 12 |
| W13 | ZE07 Vin → 레인 칸 2 5V | 5V | 73 |
| W14 | ZE07 GND → 레인 칸 2 GND | GND | 68 |
| W15 | ZE07 TXD → IO16 | UART ZE07 TXD → RX | 127 |
| W19 3.3V | QT② 끝 3.3V → 레인 칸 3 | 센서 3.3V | 11 |
| W19 GND | QT② 끝 GND → 레인 칸 3 | GND | 11 |
| W19 SCL | QT② 끝 SCL → 레인 칸 3 | I2C SCL | 16 |
| W19 SDA | QT② 끝 SDA → 레인 칸 3 | I2C SDA | 19 |
| W18 VCC | QT① 끝 → SCD41 VCC | 센서 3.3V | 26 |
| W18 GND | QT① 끝 → SCD41 GND | GND | 25 |
| W18 SCL | QT① 끝 → SCD41 SCL | I2C SCL | 25 |
| W18 SDA | QT① 끝 → SCD41 SDA | I2C SDA | 26 |
| W06 + | 1000µF (5V) + → 레인 5V (띠 뒤) | 5V | 6 |
| W06 − | 1000µF (5V) − → 레인 GND (띠 뒤) | GND | 11 |
| W07 + | 1000µF (3.3V) + → 레인 3.3V (띠 뒤) | 센서 3.3V | 6 |
| W07 − | 1000µF (3.3V) − → 레인 GND (띠 뒤) | GND | 11 |
| W08 | 레인 5V → 분압 ① 입력 (띠 뒤) | 5V | 9 |
| W10 | 레인 3.3V → 분압 ② 입력 (띠 뒤) | 센서 3.3V | 12 |
| W08·W10 GND | 분압 GND → 레인 GND (띠 뒤) | GND | 13 |
| W18 QT① | QT① 케이블 브레이크아웃 → 테이프 힌지 2 → SCD41 | STEMMA QT 4가닥 (3.3V·GND·SCL·SDA) | 70 |
| W19 QT② | QT② 케이블 브레이크아웃 → 테이프 힌지 2 → 판2 → 테이프 힌지 1 컷아웃 → 판1 레인 옆 | STEMMA QT 4가닥 (3.3V·GND·SCL·SDA) | 125 |
| T01 | TFT VCC → 레인 칸 4 5V | 5V | 75 |
| T02 | TFT GND → 레인 칸 4 GND | GND | 78 |
| T03 | TFT CS → NodeMCU IO27 | TFT CS | 81 |
| T04 | TFT RESET → NodeMCU IO25 | TFT RST | 83 |
| T05 | TFT DC → NodeMCU IO26 | TFT DC | 78 |
| T06 | TFT SDI(MOSI) → NodeMCU IO23 | SPI MOSI | 120 |
| T07 | TFT SCK → NodeMCU IO18 | SPI SCK | 99 |
| T08 | TFT LED → NodeMCU IO32 | 백라이트 PWM | 78 |
| T09 | TFT SDO(MISO) → NodeMCU IO19 | SPI MISO | 97 |
| T10 | TFT T_CLK → NodeMCU IO18 | SPI SCK | 99 |
| T11 | TFT T_CS → NodeMCU IO33 | 터치 CS | 76 |
| T12 | TFT T_DIN → NodeMCU IO23 | SPI MOSI | 104 |
| T13 | TFT T_DO → NodeMCU IO19 | SPI MISO | 104 |
| T14 | TFT T_IRQ → NodeMCU IO4 | 터치 IRQ | 120 |

- QT 케이블 (200 고정): W18 경로 약 96 (케이블 + 가장 긴 끝), W19 약 144
- 없는 선: W05 (AMS1117 꽂음), W12 (100nF 다리), W16 (GH 동봉), W17 (스택)
