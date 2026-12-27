# 케이스 도면 판 안내 (v1 · v2 · v3)

포맥스 케이스 도면은 판마다 폴더가 다름. **조립할 때는 v3 그림을 보고, 판을 자른 도면은 v2가 맞음.**

| 폴더 | 무엇 | 지금 쓰는 것 | 쓰지 말 것 |
|---|---|---|---|
| [`v1/`](v1/) | 가공 보정 전 도면 (시험 조각을 재기 전, 커밋 4a98b63 출력) | 없음, 기록용 | 전부 |
| [`v2/`](v2/) | **2026-12-14에 주문한 절단 도면** (d9d49f7, 32조각). 고치지 않음 | [case-sheet-layout.dxf](v2/case-sheet-layout.dxf)와 그 그림 (자른 모양) | 배선·부품 배치·조립 그림: 옛 설계 |
| [`v3/`](v3/) | **지금 설계** | 배선·부품 배치·조립·끼움 그림 모두. 다시 자를 때는 [case-sheet-layout.dxf](v3/case-sheet-layout.dxf) | 없음 |

## v2와 v3이 다른 곳

| 항목 | v2 | v3 | 날짜·근거 |
|---|---|---|---|
| **절단 (DXF)** | 판3 ZE07 구멍 중심 Y 67.12 | Y 70.12 (위로 3) | 2026-12-25, DEC-HW-23 |
| **절단 (DXF)** | 뚜껑에 터치펜 구멍 없음 | 뚜껑 앞쪽 양옆에 터치펜 구멍 두 개 (완성 Ø3.6, 자를 선 Ø3.3) | 2026-12-26 사용자, 왼쪽은 2026-12-27 추가, 실물 확인 전. 나머지 자를 선은 같음 |
| TFT 전원 | 레인 칸 4 | NodeMCU 5V·GND 핀에 직접 (칸 4는 QT①) | 2026-12-23, DEC-PWR-07 |
| TFT 연결 | 듀폰 점퍼를 나중에 꽂음 | 핀헤더를 뽑고 연선 직접 납땜, 지지판은 뒤에서 넣음 | 2026-12-26 사용자 |
| ZE07 | 핀을 짧게 잘라 박음 | 6번 핀만 제거, 쇠 막대로 3.45 띄움, 3 위로 | 2026-12-25, DEC-HW-23 |
| SEN6x 보드 | SHT45 위에 핀헤더로 쌓음 | SEN68 옆면에 세움 | 2026-12-25, DEC-HW-27 |
| 레인·콘덴서 | 납땜 레인 6칸, 1000µF 2개, 분압 | 손 케이스 실물: 25핀 브레드보드 (5칸), HW-764, 470µF 1개. 분압은 예정 (점선). 자리는 사진에서 재서 ±2. **자를 선은 그대로** | 2026-12-27, DEC-HW-30 |
| QT 배선 | 보드 → SCD41, 보드 → 레인 | SEN6x 보드 → 레인, SHT45 → 레인, SHT45 → SCD41 (실물 사진대로) | 2026-12-26 |
| ⚠ SCD41 핀 순서 그림 | VCC·GND·SCL·SDA (**틀림, 역전압**) | GND·VDD·SCL·SDA (모듈 글자) | 2026-12-26 사진 확인 |

- 공구: v2의 Ø2 시험 구멍이 뚫려 나옴 (2026-12-27) → 그 구멍은 Ø2 이하 공구로 냄. 둥근 구멍에도 홈처럼 +0.3이 되는지는 모름. 안 되면 v3 펜 구멍은 Ø3.3으로 나옴 (손으로 넓힘). Ø4.2 구멍을 재서 정함 ([제작 매뉴얼 §4.2](../build-manual.md))
- 이미 자른 v2 뚜껑에는 [1:1 본](v3/pen-hole-template-1to1.pdf)을 대고 손으로 뚫음 ([제작 매뉴얼 §4.3](../build-manual.md#43-손으로-할-것))
- ⚠ 이미 자른 v2 판3은 ZE07 구멍을 위로 3 넓혀 씀 (12 × 15, [제작 매뉴얼 §4.3](../build-manual.md#43-손으로-할-것))

## v3 그림

| 파일 | 내용 |
|---|---|
| [fold-panel-wiring.svg](v3/fold-panel-wiring.svg) | 펼친 판 배선 (연결의 기준). [TFT 선 실물 색으로 그린 것](v3/fold-panel-wiring-tft-colors.svg) |
| [fold-panel-top.svg](v3/fold-panel-top.svg) | 펼친 판 부품 자리·치수 |
| [panel3-sen6x-upright.svg](v3/panel3-sen6x-upright.svg) | 판3: SHT45와 세운 SEN6x 보드 자리, QT 연결 |
| [ze07-pin-cut.svg](v3/ze07-pin-cut.svg) | ZE07 6번 핀 제거, 박는 법 |
| [case-fold-assembly.svg](v3/case-fold-assembly.svg) | 케이스 단면·깊이·검사 결과 |
| [case-isometric.svg](v3/case-isometric.svg) · [case-views.svg](v3/case-views.svg) | 끼움 순서 · 바깥 6면과 뚜껑 뗀 모습 |
| [pen-slot.svg](v3/pen-slot.svg) · [pen-hole-template-1to1.pdf](v3/pen-hole-template-1to1.pdf) | 터치펜 자리 · 뚜껑에 대고 뚫는 1:1 본 (100%로 인쇄) |
| [tape-jig.svg](v3/tape-jig.svg) | 테이프 힌지 지그 자리 |
| [case-sheet-layout.svg](v3/case-sheet-layout.svg) · [case-sheet-compensation.svg](v3/case-sheet-compensation.svg) | 원판 배치 · 가공 보정 표시 (검토용) |

- 생성기: `python docs/gen_fold_case_draft.py` · `gen_case_isometric.py` · `gen_case_views.py` · `gen_pen_hole.py` → `v3/`에 씀 (v2는 건드리지 않음)
- 이 폴더 바로 아래의 `fit-coupon*`: 2026-12-09 끼움 시험 조각 도면과 실측 비교 (끝남)
