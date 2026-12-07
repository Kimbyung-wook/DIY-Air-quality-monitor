# 변경 기록

### 양식 규칙 (검사 도구가 읽음)

- 맨 위 `## 미출시` 절 하나, 그 아래 `## <버전> (<YYYY-MM-DD>)`
- `## 미출시` 항목 한 줄 형식: `- [영역] 변경 한 줄 — 문서 영향: 경로#앵커, 경로 — 반영: ☐`
  - `[영역]`: 프로젝트 영역 이름, 그리고 `확인`(실기 확인 결과·사용자 결정. 코드 변경 아님)
  - `문서 영향:` 고쳐야 할 문서. 없으면 `없음`
  - `반영:` `☐` 아직, `☑` 문서까지 고침. 출시 전 모두 `☑`
- `[확인]` 줄은 사용자가 결과·결정을 말한 그 자리에서 PM이 씀
  - 예: `- [확인] 2026-12-04 TARGET_A 로그인 통과(사용자) — 문서 영향: docs/VERIFY_LOG.md#기록 — 반영: ☐`

## 미출시

- [확인] 2026-12-08 mDNS 없는 장치를 앱에 더하는 길(/24 스캔·가짜 장치 mDNS 광고)은 지금은 두기(사용자) — 문서 영향: docs/spec/decisions.md#dec-st-06 — 반영: ☑
- [확인] 2026-12-08 Hub v3, BwAQM10in1 2026-12-07T15:18:28 채널 배포 뒤 앱 주변 기기 검색 → 빈 기기 안 생김, logcat `기기 추가 안 함`(사용자·PM 세션) — 문서 영향: docs/VERIFY_LOG.md#기록, docs/spec/traceability.md — 반영: ☑
- [ST] 기기 검색이 mDNS로 못 찾을 때 빈 수동 기기 '공기질 측정기 (IP 입력 필요)'를 더는 만들지 않음, 로그만 (REQ-ST-02 폐기 → REQ-ST-19, DEC-ST-06). 예전 `aqmon-manual` 기기는 그대로 동작 — 문서 영향: docs/spec/requirements.md, docs/spec/design.md#des-st-02, docs/spec/decisions.md#dec-st-06, docs/spec/traceability.md, docs/edge/install.md, docs/build-manual.md, docs/project-log.md — 반영: ☑
- [확인] 2026-12-05 TFT 모듈 J1 점퍼 열림(사용자) → TFT VCC를 레인 5V 칸에 꽂음, 모듈 레귤레이터로 3.3V — 문서 영향: docs/spec/design.md#des-pwr, docs/spec/decisions.md — 반영: ☑ (6bc30eb DEC-PWR-07)
- [확인] 2026-12-05 분압 저항 100k×2를 레인 밑(NodeMCU 쪽) 납땜 면에 둠(사용자 결정) — 문서 영향: docs/spec/design.md, docs/gen_fold_case_draft.py — 반영: ☑ (3846486·6bc30eb)
- [확인] 2026-12-05 판 배치도에서 옆벽 왼 ↔ 판2 자리 맞바꿈(사용자, 오른쪽 여유) — 문서 영향: docs/case-sheet-layout.svg, docs/spec/decisions.md — 반영: ☑ (c19f7ca)
- [확인] 2026-12-05 SCD41 받침은 손으로 자름 → 판 배치도에서 뺌, 조립도에는 표시(사용자) — 문서 영향: docs/case-sheet-layout.svg, docs/spec/decisions.md — 반영: ☑ (662eff7)
- [확인] 2026-12-05 레인 = 한 덩어리 5단(GND·3.3V·5V·SCL·SDA), 단마다 6핀 암 핀헤더(사용자, 전원 6핀·I2C 4핀 3단 안 대체) — 문서 영향: docs/spec/design.md, docs/spec/decisions.md, docs/build-manual.md — 반영: ☑ (7dc2223·fe12610, 매뉴얼은 커밋 전)
- [확인] 2026-12-05 전해 캡 1000µF ×2(5V 1, 3.3V 1), 크기 Ø10.3 × 17.5 실측(사용자) — 문서 영향: docs/spec/decisions.md#dec-pwr-05, docs/spec/design.md — 반영: ☑ (7dc2223·fe12610)
- [확인] 2026-12-05 STEMMA QT 암-점퍼 200mm ×2(QT① SCD41 납땜, QT② 레인), QT-QT 케이블 안 씀(사용자) — 문서 영향: docs/spec/design.md, docs/spec/decisions.md, docs/project-log.md — 반영: ☑ (0ad1d3e·011f272)
- [확인] 2026-12-05 부품 가격은 1대 기준, USB 케이블·충전기·테이프·듀폰은 측정기 품목 아님, 6핀 암 핀헤더 110원, 저항 무료(사용자) — 문서 영향: docs/project-log.md#부품-가격-2026-12-05-사용자-정리, docs/build-manual.md — 반영: ☑ (011f272, 매뉴얼은 커밋 전)
- [확인] 2026-12-05 100nF 세라믹은 ADC 2곳(IO34·IO35)만, 레인 5V·3.3V 단·ZE07 Vin·센서는 생략(사용자: 모듈에 디커플링 있음) — 문서 영향: docs/spec/design.md#des-pwr, docs/build-manual.md, docs/project-log.md, README.md — 반영: ☑
- [확인] 2026-12-05 AMS1117-3.3 모듈(HW-764) 도착(사용자) — 문서 영향: docs/parts/README.md, CLAUDE.md — 반영: ☑
- [확인] 2026-12-05 판 사이·TFT 전선은 실리콘 28AWG로 통일(사용자) — 문서 영향: docs/gen_fold_case_draft.py, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-05 케이스 판 크기 이름 분리: 본체(혀·귀 뺀 판, 조립도 F) / 외곽(혀·귀 포함 자를 크기, 배치도)(사용자) — 문서 영향: docs/gen_fold_case_draft.py, docs/case-fold-assembly.svg, docs/case-sheet-layout.svg, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-05 REQ-SEN-12 실물 부분 확인으로 올림 (2026-12-03 bring-up SCD41 시리얼·변종), REQ-SYS-01은 CO 미확인이라 그대로(사용자) — 문서 영향: docs/spec/traceability.md, docs/VERIFY_LOG.md — 반영: ☑
