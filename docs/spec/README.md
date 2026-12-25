# 사양 문서 (docs/spec)

요구사항·설계·결정의 기준 폴더 (2026-12-03, DEC-SYS-01).
무엇을·어떻게·왜 정했는지 찾을 때 여기서 시작함 — 다른 문서(`CLAUDE.md`, `UI_DESIGN.md`, `README.md`)는 여기를 링크함.

## 한눈에 보기

| 찾는 것 | 볼 문서 |
|---|---|
| 장치가 무엇을 해야 하는가 | [requirements.md](requirements.md) (`REQ-`) |
| 어떻게 만드는가, 핀·I2C 주소·API 스키마 | [design.md](design.md) (`DES-`) |
| 왜 그렇게 골랐는가 | [decisions.md](decisions.md) (`DEC-`) |
| 가공 공차·제작 규칙과 그 때문에 생긴 설계 | [fabrication.md](fabrication.md) (`DES-FAB-`) |
| 구현·검증이 어디까지 됐는가 | [traceability.md](traceability.md) |
| 요구사항·설계·결정·검증이 어떻게 이어지는가 (그림) | [trace-graph.html](trace-graph.html) (브라우저로 열기) |
| 옛 ID의 새 ID | [id-map.md](id-map.md) |
| 화면 배치·터치·경고 기준 | [../../UI_DESIGN.md](../../UI_DESIGN.md) |

- 세부: [문서 목록](#문서-목록) · [식별자](#식별자) · [고치는 규칙](#고치는-규칙)

## 두 안 한눈에

이 폴더는 두 안에 **공통**. v2에만 맞는 항목은 "(v2)", 다음 PCB판에만 맞는 항목은 "(PCB판)"으로 표시함.

| | **수작업 안 (v2)** | **PCB 보드 안** (문서 표기: PCB판) |
|---|---|---|
| 상태 | 부품 보유, 케이스 본 가공 주문함 (2026-12-14), 손으로 만든 측정기 있음 (DEC-HW-27, 완성 정도는 사진 확인 전, ~~조립 전~~) | 배치·시험 배선 끝 (b600f21, 안 A2 e196625·7b22746, ~~회로도 단계 2026-12-15 시작~~). 거버·주문은 아직 |
| 모양 | Z접기 판 3장에 모듈을 붙이고 선으로 이음 | PCB 한 장 (50.6 × 86): 앞면 화면·MCU·전원, 뒷면 센서 |
| 케이스 | 포맥스 3T, 바깥 57 × 100 × 62.6. 도면 `docs/draft/v2/` | 따로 새로 설계 (도면 전), 안쪽 깊이 48.3으로 더 얇음. 도면 자리 `docs/draft/pcb-v1/` (폴더 아직 없음) |
| 전원 | 보드 USB-C → 5V 핀 → AMS1117 모듈 1개 (센서 3.3V) | 보드 USB-C → 5V 핀 → 센서용 3.3V 레귤레이터 3개 (A·B·C) |
| 센서 | SEN68 · SCD41 · SHT45 · ZE07-CO | 같은 구성, 또는 SEN63C + SGP40 + ZE08 + SHT45 + ZE07-CO |
| 센서 연결 | 점퍼·케이블을 전원 레인에 꽂거나 납땜 | 커넥터 (QT·GH)와 소켓에 꽂음 |
| 손납땜 | 선을 직접 납땜 약 25가닥 + 레인·캡 등 | 선 0가닥. PCB에 부품만 인두·열풍기로 붙임 (업체 조립은 선택) |
| 1대분 금액 | [cost.md](../cost.md) | [cost.md](../cost.md) |
| 기준 문서 | [제작 매뉴얼](../build-manual.md) · [배선 하네스](../wiring-harness.md) · [제작 규칙](fabrication.md) | [PCB 개념 설계](../pcb/concept.md) · [PCB판 요구](requirements.md#11-pcb판-전용-pcb) |

- 두 안이 함께 쓰는 것: NodeMCU-32S, 펌웨어, 화면 설계, Edge 드라이버, [docs/spec](README.md)의 공통 요구·설계
- PCB 보드 안은 v2를 대신하지 않음. 나눈 기준은 [적용 범위](requirements.md#적용-범위-v2--pcb판)

## 문서 목록

기준 문서 6개 + 기록용 2개 + 화면 설계 본문.

| 문서 | 내용 |
|---|---|
| [requirements.md](requirements.md) | 요구사항 `REQ-<영역>-nn`: 무엇을 해야 하는가 + 수용 기준 (확정, 사용자 승인) |
| [design.md](design.md) | 설계 `DES-<영역>-nn`: 어떻게 만족하는가. **핀 배정·I2C 주소·HTTP API 스키마의 단일 기준** |
| [decisions.md](decisions.md) | 결정 `DEC-<영역>-nn`: 배경·버린 선택지·결정·날짜 |
| [fabrication.md](fabrication.md) | 제작 규칙 `DES-FAB-nn`: 포맥스 CNC 가공 공차·업체 조건 (시험 조각 실측)과 그 규칙에서 생긴 케이스 설계 (2026-12-12) |
| [traceability.md](traceability.md) | 추적표: REQ ↔ DES ↔ DEC ↔ 코드·시험 ↔ `VER-<영역>-nn`, 구현·검증 상태 |
| [trace-graph.html](trace-graph.html) | 추적 그림: REQ · DES (FAB 포함) · DEC · VER 4열, 마우스 올리면 연결 강조, 클릭하면 상세·관련만. 생성 `python docs/spec/gen_trace_graph.py` (표준 라이브러리만, 외부 라이브러리·인터넷 없이 열림). spec 문서를 고친 뒤 다시 생성 (2026-12-12) |
| [id-map.md](id-map.md) | 옛 ID(SYS-01, UI-13, D-25, DEC-47 …) → 새 ID |
| [requirements-review.md](requirements-review.md) | 정제 과정 기록 (모순·중복·질문 Q-01~21과 답). 기록용, 고치지 않음 |
| [handoff-phase2.md](handoff-phase2.md) | 2단계 인계 기록[^handoff]. 기록용, 지금 상태는 traceability.md |
| [../../UI_DESIGN.md](../../UI_DESIGN.md) | 화면 설계 본문 (DES-UI-01): 화면 배치, 터치 조작, 경고 기준 기본값 표 |

## 식별자

ID는 `<종류>-<영역>-nn` 형식.

| 종류 | 형식 | 예 | 뜻 |
|---|---|---|---|
| 요구사항 | `REQ-<영역>-nn` | `REQ-UI-05` | 장치가 무엇을 해야 하는가 |
| 설계 | `DES-<영역>-nn` | `DES-PWR-02` | 어떻게 (회로, 모듈, 알고리즘, 프로토콜). 만족하는 REQ를 적음 |
| 결정 | `DEC-<영역>-nn` | `DEC-UI-21` | 여러 선택지 중 고른 것 |
| 검증 | `VER-<영역>-nn` | `VER-SEN-03` | 요구사항 확인 시험. 번호는 REQ와 같음 |
| 질문 | `Q-nn` | `Q-03` | 확정 전 사용자에게 묻는 것. 답하면 DEC |

영역:

| 영역 | 범위 |
|---|---|
| **SYS** | 시스템·안정성·안전 |
| **SEN** | 센서 측정 |
| **PWR** | 전원·전압 감시 |
| **HW** | 화면·입력 장치·케이스·핀 |
| **FAB** | 제작 규칙 (가공 공차·업체 조건). 설계 `DES-FAB-nn`만, [fabrication.md](fabrication.md) |
| **UI** | 화면·터치 |
| **NET** | Wi-Fi·mDNS·API·푸시·OTA |
| **SEC** | 인증·비밀값 |
| **ST** | SmartThings Edge 드라이버 |
| **DATA** | 기록·설정 저장 |
| **PCB** | 다음 PCB판 전용 요구·결정 (2026-12-15). v2와 공통인 것은 원래 영역에 둠, 나눈 표는 [적용 범위](requirements.md#적용-범위-v2--pcb판) |

검증 방법:

| 기호 | 방법 |
|---|---|
| T | native 단위 테스트 |
| B | 빌드 |
| H | 실물 시험 |
| M | 계측 |
| R | 검토 |
| A | 분석 |

## 고치는 규칙

지우지 않고 남기며, 코드·핀·API를 바꾸면 문서와 함께 고침.

- 요구사항·결정을 바꾸면 지우지 않고 `폐기 → 대체 ID`로 남김
  - 폐기 요구사항 번호는 90번대
- 새 요구사항은 사용자 확인을 받고 넣음
  - 확인 전 제안은 요구사항 칸에 **사용자 확인 대기** (날짜)로 표시하고 원문을 출처에 둠. 추적표 상태는 '확인 대기', 한눈에 보기 개수에 안 셈 (2026-12-12 REQ-HW-08~19, 같은 날 승인)
- 다음 판 (PCB판)에만 맞는 것은 `PCB` 영역에. v2의 요구·결정은 PCB판 때문에 폐기하지 않음
- 새 기능을 만들면 [traceability.md](traceability.md)의 코드·시험·상태 열을 갱신함
- 코드 주석에는 새 ID를 씀 (예: `// 히스테리시스 2% (DEC-UI-21)`)
- 핀·I2C 주소·API 스키마를 바꾸면 함께 고침:
  - [design.md](design.md)
  - `firmware/include/pins_nodemcu32s.h` (본 보드)
  - 보드 기능 플래그 `board.h`
  - `firmware/lib/api`

## 각주

[^handoff]: 2026-12-03 당시 미구현 항목·주석 ID 변경.
