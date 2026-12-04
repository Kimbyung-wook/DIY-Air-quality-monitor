# 사양 문서 (docs/spec)

이 폴더가 요구사항·설계·결정의 기준이다 (2026-12-03, DEC-SYS-01). 다른 문서(`CLAUDE.md`, `UI_DESIGN.md`, `README.md`)는 여기를 링크한다.

| 문서 | 내용 |
|---|---|
| [requirements.md](requirements.md) | 요구사항 `REQ-<영역>-nn`: 무엇을 해야 하는가 + 수용 기준 (확정, 사용자 승인) |
| [design.md](design.md) | 설계 `DES-<영역>-nn`: 어떻게 만족하는가. **핀 배정·I2C 주소·HTTP API 스키마의 단일 기준** |
| [decisions.md](decisions.md) | 결정 `DEC-<영역>-nn`: 배경·버린 선택지·결정·날짜 |
| [traceability.md](traceability.md) | 추적표: REQ ↔ DES ↔ DEC ↔ 코드·시험 ↔ `VER-<영역>-nn`, 구현·검증 상태 |
| [id-map.md](id-map.md) | 옛 ID(SYS-01, UI-13, D-25, DEC-47 …) → 새 ID |
| [requirements-review.md](requirements-review.md) | 정제 과정 기록 (모순·중복·질문 Q-01~21과 답). 기록용, 고치지 않음 |
| [handoff-phase2.md](handoff-phase2.md) | 2단계 인계 기록 (2026-12-03 당시 미구현 항목·주석 ID 변경). 기록용, 지금 상태는 traceability.md |
| [../../UI_DESIGN.md](../../UI_DESIGN.md) | 화면 설계 본문 (DES-UI-01): 화면 배치, 터치 조작, 경고 기준 기본값 표 |

## 식별자

| 종류 | 형식 | 예 | 뜻 |
|---|---|---|---|
| 요구사항 | `REQ-<영역>-nn` | `REQ-UI-05` | 장치가 무엇을 해야 하는가 |
| 설계 | `DES-<영역>-nn` | `DES-PWR-02` | 어떻게 (회로, 모듈, 알고리즘, 프로토콜). 만족하는 REQ를 적음 |
| 결정 | `DEC-<영역>-nn` | `DEC-UI-21` | 여러 선택지 중 고른 것 |
| 검증 | `VER-<영역>-nn` | `VER-SEN-03` | 요구사항 확인 시험. 번호는 REQ와 같음 |
| 질문 | `Q-nn` | `Q-03` | 확정 전 사용자에게 묻는 것. 답하면 DEC |

영역: **SYS** 시스템·안정성·안전 · **SEN** 센서 측정 · **PWR** 전원·전압 감시 · **HW** 화면·입력 장치·케이스·핀 · **UI** 화면·터치 · **NET** Wi-Fi·mDNS·API·푸시·OTA · **SEC** 인증·비밀값 · **ST** SmartThings Edge 드라이버 · **DATA** 기록·설정 저장

검증 방법: T native 단위 테스트 · B 빌드 · H 실물 시험 · M 계측 · R 검토 · A 분석

## 고치는 규칙

- 요구사항·결정을 바꾸면 지우지 않고 `폐기 → 대체 ID`로 남긴다 (폐기 요구사항 번호는 90번대)
- 새 요구사항은 사용자 확인을 받고 넣는다. 새 기능을 만들면 [traceability.md](traceability.md)의 코드·시험·상태 열을 갱신한다
- 코드 주석에는 새 ID를 쓴다 (예: `// 히스테리시스 2% (DEC-UI-21)`)
- 핀·I2C 주소·API 스키마를 바꾸면 [design.md](design.md)와 `firmware/include/pins_nodemcu32s.h`(본 보드, 보드 기능 플래그는 `board.h`)·`firmware/lib/api`를 함께 고친다
