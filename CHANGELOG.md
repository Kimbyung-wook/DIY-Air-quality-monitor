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

- [확인] 2026-12-15 PCB판 요구사항·결정 정리, v2와 공통·PCB판 전용으로 나눔: REQ-PWR-08·REQ-HW-21·22 (공통), REQ-PCB-01~09·DEC-PCB-01~07 (PCB판). v2 요구·결정은 유효 그대로, 수용 기준은 제안(사용자 "이러한 요구사항도 문서로 잘 정리해줄래?") — 문서 영향: docs/spec/requirements.md, docs/spec/decisions.md, docs/spec/traceability.md, docs/spec/README.md — 반영: ☑
- [확인] 2026-12-09 시험 조각(fit-coupon) 가공 먼저 → 실측 후 본 가공(사용자, 업체에 전달) — 문서 영향: docs/project-log.md, docs/measurements/2026-12-09-fit-coupon.md — 반영: ☑
- [확인] 2026-12-12 시험 조각 실측: 실제 절삭 약 Ø3.0, 구멍 +0.40, 깊이 정확, 판 3.00, 인서트 Ø4.2 확정(사용자) → 보정 규칙 v2 — 문서 영향: docs/spec/decisions.md#dec-hw-21, docs/spec/fabrication.md — 반영: ☑
- [확인] 2026-12-12 화면 유리(4.0) 앞면을 앞벽과 평평, 개구부 모서리는 칼로 직각(사용자) — 문서 영향: docs/spec/decisions.md#dec-hw-22 — 반영: ☑
- [확인] 2026-12-12 TFT 고정은 볼트 대신 1T 양면 테이프(PCB 앞면 ↔ 앞벽), 인서트 구멍·보강판은 남김(사용자) — 문서 영향: docs/spec/decisions.md#dec-hw-15, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-12 TFT는 듀폰 점퍼, NodeMCU는 핀헤더 빼고 납땜, 점퍼 안 B(판1+판2 위 컷아웃), 패널 어셈블리 넣은 뒤 점퍼 꽂기(사용자) — 문서 영향: docs/spec/decisions.md#dec-hw-23, docs/wiring-harness.md — 반영: ☑
- [확인] 2026-12-12 조립 경로 전 구간 간섭 검사, 조립 순서 고정(사용자) — 문서 영향: docs/spec/decisions.md#dec-hw-24 — 반영: ☑
- [확인] 2026-12-12 판1 재배치(레인 위, 캡 양옆, 격벽 3T), 지지판 홈 36.5·걸림 탭 내림, ZE07 내림, 옆벽은 USB 외 구멍 없음(사용자) — 문서 영향: docs/gen_fold_case_draft.py, docs/spec/design.md#des-hw-10 — 반영: ☑
- [확인] 2026-12-12 클리어런스: 판 ↔ 옆벽 0, 탭 끝 0, 뒤 연장 3.5·TFT 개구부 0.2·USB 0.2·안쪽 높이 86 유지(사용자) — 문서 영향: docs/spec/design.md#des-hw-12 — 반영: ☑
- [확인] 2026-12-12 스탠드 7 → 8, 바깥 57 × 100 × 62.6, 높이 100은 보기 좋게 정한 설계 값(요구사항 상한 아님)(사용자) — 문서 영향: docs/spec/design.md#des-hw-11, docs/spec/requirements.md — 반영: ☑
- [확인] 2026-12-12 원판: 판2 반전 배치, 받침 15(사용자) — 문서 영향: docs/spec/design.md#des-hw-14 — 반영: ☑
- [확인] 2026-12-12 REQ-HW-08~19 수용(사용자) — 문서 영향: docs/spec/requirements.md, docs/spec/traceability.md — 반영: ☑
- [확인] 2026-12-12 용어집 승인(혀 → 탭 등), 생성기 변수 이름은 코드 안정화 뒤(사용자) — 문서 영향: docs/spec/glossary.md, docs/gen_fold_case_draft.py — 반영: ☑
- [확인] 2026-12-12 3D 모델(build123d) 도입, 3D 실제 크기 ↔ 2D DXF 가공 보정 분리, 문서 그림은 실제 크기(사용자) — 문서 영향: docs/spec/design.md#des-hw-16, docs/cad/README.md — 반영: ☑
- [확인] 2026-12-12 기압 센서는 지금 안 달고 나중 검토(사용자) — 문서 영향: docs/project-log.md, docs/sensors.md — 반영: ☑
- [확인] 2026-12-12 옛 버전 그림·문서는 백업 후 현재 기준으로 새로 만들기(사용자) — 문서 영향: docs/old/, docs/case-layout.svg, README.md — 반영: ☑
- [확인] 2026-12-12 판1 격벽 높이 12.4 전체(계단 없음), 지지판 뒤 1 여유 규칙 폐기(사용자 "우측처럼 해줘. 선은 내가 정리할게.") — 문서 영향: docs/spec/decisions.md#dec-hw-25, docs/spec/design.md#des-hw-10 — 반영: ☑
- [확인] 2026-12-12 TFT SD 슬롯 3.0(실측 2.95) → 지지판 Z 5.6~8.6(사용자) — 문서 영향: docs/spec/design.md#des-hw-08, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-12 TFT 핀헤더 수핀 PCB에서 8.3 실측(사용자) — 문서 영향: docs/spec/design.md#des-hw-09, docs/spec/decisions.md#dec-hw-23 — 반영: ☑
- [확인] 2026-12-12 레인용 양면 테이프 0.2(사용자가 구할 예정) — 문서 영향: docs/build-manual.md, docs/spec/design.md#des-hw-01 — 반영: ☑
- [확인] 2026-12-12 3D 조립 애니메이션 확인, 패널 어셈블리는 TFT 선 단 채 뒤로 약 0.5 띄워 내림 (3D c893f4f, 생성기와 같음) → 걸림 탭 +13.5에서 앞으로, 점퍼는 넣은 뒤 하나씩(사용자) — 문서 영향: docs/spec/design.md#des-hw-15, docs/build-manual.md, docs/wiring-harness.md — 반영: ☑
- [확인] 2026-12-12 레인 GND 단 듀폰 하우징 4개 끝이 테이프 힌지 1 천 테이프를 약 0.1 누름 → 그대로 둠, 천 테이프가 흡수(사용자 "그대로 둠") — 문서 영향: docs/spec/decisions.md#dec-hw-25, docs/spec/design.md#des-hw-01 — 반영: ☑
- [확인] 2026-12-12 시험 조각 B 노치 실측: 한 장 3.10 → 3.50, 두 장 6.10 → 6.52 → 열린 노치도 포켓과 같이 +0.40(사용자) — 문서 영향: docs/measurements/2026-12-09-fit-coupon.md, docs/spec/fabrication.md#des-fab-04-포켓은-030-커짐--중요한-구멍은-원하는-실제--03 — 반영: ☑
- [확인] 2026-12-13 시험 조각 A 슬롯 길이: 도면 20.2 → 도그본 아닌 곳 20.50 (+0.30), 한 장 슬롯 끝까지 21.2 (끝 도그본)(사용자) — 문서 영향: docs/measurements/2026-12-09-fit-coupon.md — 반영: ☑
- [확인] 2026-12-13 A 두 장 6.60 슬롯 헐겁게 잼 6.90 → 포켓 보정 +0.3으로 통일 (폭·길이 모두, 이전 +0.4는 꽉 눌러 잰 값)(사용자) — 문서 영향: docs/measurements/2026-12-09-fit-coupon.md, docs/spec/decisions.md#dec-hw-21, docs/spec/fabrication.md — 반영: ☑
- [확인] 2026-12-13 +0.3 보정 자를 선 반영: 두 장 슬롯·걸림 탭 노치 5.6 → 5.7, seat 0.55 → 0.6, FIT_LEN 0.15, TFT 개구부 60.6 × 43.1, USB-C 자를 선 12.9 × 7.0 (실제 크기 유지) (ea9e10a) — 문서 영향: docs/spec/decisions.md#dec-hw-21, docs/spec/fabrication.md, docs/spec/design.md, docs/build-manual.md, README.md — 반영: ☑
- [확인] 2026-12-13 테이프 힌지 1 아래 컷아웃을 판 아래 변까지 열기 (판1·판2 모서리 계단 4 × 10.7, 테이프 Y 0.5~10.2, 8a3ca0a)(사용자 "차라리 테이프 힌지를 좌측으로 확장해서 튀어나오는 부분이 없도록 하는건 어때?") — 문서 영향: docs/spec/design.md, docs/spec/decisions.md#dec-hw-25, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-13 격벽 ㄷ자 탭 2 + 판1 닫힌 슬롯 2, 위 끝 B안 73.6 (09f7601·f625da1·ea9e10a)(사용자 "격벽에 판 1 탭/슬롯을 넣어줘…", "차라리 ㄷ 자 모양으로…", "B 안으로 하고 대칭형은 유지해서 반영해줘.") — 문서 영향: docs/spec/design.md, docs/spec/decisions.md#dec-hw-25, docs/spec/fabrication.md, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-13 Ø2 시험 구멍 (엔드밀 실제 지름 확인 → TFT 지지판 X 14 · Y 35, e71963b)(사용자 "추가로, 판 1/2 에 2mm 직경 원을 하나만 뚫자. 엔드밀 직경을 알아볼 겸." "아니면 TFT 받침판 뒤에 뚫어도 좋고.") — 문서 영향: docs/spec/design.md, docs/spec/fabrication.md — 반영: ☑
- [확인] 2026-12-13 격벽 ㄷ자 탭 직각 모서리가 판1 슬롯 끝 반원 (R 1.5)에 약 0.2 눌림 (3D e4d0fac) → 그대로 둠 (버린 안: 탭 모서리 0.5 모따기, 이 슬롯만 SEAT_OVER 1.5, 2D 모따기는 두께 방향 모서리를 못 깎아 무효 (실제 약 0.18), B 탭 6.5, C 슬롯 0.75 길게·위 끝 72.8)(사용자 "그대로 둠" → "컷아웃해줘 / 그대로 두지 말고" → 최종 "눌려도 좋아. A 안으로") — 문서 영향: docs/spec/design.md, docs/spec/decisions.md#dec-hw-25, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-13 가공 보정 규칙 3 나눔: 판1+판2 두 장 (6.0) 자리 = 대각선 도그본 (보이는 빈틈 7.26 → 4.39 mm²), 한 장 = 0.75 더 그대로 → 바닥 판1+2 슬롯 19.7 × 5.7 + 도그본, 옆벽 노치 깊이 13.5, 도그본 118 (격벽 포함 122) (c782cb0)(사용자 "탭 폭이 3mm 가 넘으면 도그본을 적용하는건 어때? 6mm 두께에서 0.75 mm 만큼 옆으로 더 파면 그만큼 비어보일 것 같아서") — 문서 영향: docs/spec/decisions.md#dec-hw-21, docs/spec/fabrication.md, docs/spec/design.md, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-13 검토용 가공 보정 표시 도면 case-sheet-compensation.svg·-preview.png (업체에 안 보냄, 296eea8)(사용자 "도그본이나 0.75mm를 더 깎은 부분을 별도로 도면에 표시해줄 수 있어? … 공차 처리 표시도면으로 다시 검토하고 싶어") — 문서 영향: docs/spec/fabrication.md, docs/build-manual.md, README.md — 반영: ☑
- [확인] 2026-12-13 원판 배치 검토: 격벽 나란히 안은 받침 9 → 8이라 버림, 엇갈림 그대로 (원판 사용 길이 282 유지, 24조각 63%, c782cb0)(사용자 제안 "옆으로 딱 붙이면 받침 9도 세로로 들어갈것 같은데") — 문서 영향: docs/spec/design.md — 반영: ☑
- [확인] 2026-12-13 테이프 힌지 지그 4개 (펼친 간격 = 접었을 때 테이프 길이, 힌지1 6.0·힌지2 23.3, J1-위 14.1 × 28.52·J2-위 23.6 × 11.0·J1-아래 20.0 × 7.0·J2-아래 31.3 × 7.0, 그림 tape-jig.svg, 3df69bc)(사용자 "판1/2 를 옆으로 나란히 두고, 테잎을 바른 다음에, 지그 판을 떼어낼거야", "폴딩 후의 간격을 고려해서 테입 길이가 결정되니까, 폈을 때에도 테입길이가 만족되도록", "기준이 되는 지점이 있어야", "테잎과 겹쳐도 되", "J1 폭은 … 펼쳤을 때 걸림 탭이 맞닿으면 되고, 접을 때 판의 등이 딱 붙으면 되") — 문서 영향: docs/spec/design.md, docs/build-manual.md — 반영: ☑
- [확인] 2026-12-13 원판 끝까지 배치: 사용 길이 297, 39조각 (판 9·보강판 4·받침 20·격벽 2·지그 4), 68% (3df69bc)(사용자 "어차피 300 까지 써도 되", "도면 간의 빈틈 … 받침을 옮겨서 더 넣으면") — 문서 영향: docs/spec/design.md, docs/spec/decisions.md, docs/spec/fabrication.md, docs/build-manual.md, README.md, docs/case-vendor-inquiry.md — 반영: ☑
- [확인] 2026-12-13 원판 조각 사이·가장자리 간격 2.7 → 3.5 (실제 공구 Ø3.0 + 0.5, 위 테두리 3.5·아래 4.0) → 32조각 (받침 13) 66%, 사용 길이 296 (d9d49f7)(사용자 "혹시 부품 간 간격은 3mm 정도가 될까? 도면 상, 엔드밀 직경을 고려하면 3mm 이상은 되어야할 것 같은데" → "3.5 (여유 0.5)") — 문서 영향: docs/spec/design.md, docs/spec/decisions.md#dec-hw-21, docs/spec/fabrication.md, docs/build-manual.md, README.md, docs/case-vendor-inquiry.md — 반영: ☑
- [확인] 2026-12-13 SEAT_OVER 0.75 근거 문구 정정: 근거 = B 통기구 관찰 (판 끝 ↔ 홈 맨 끝 0.75) + 사용자 원칙, A 슬롯 21.2는 보조 관찰 (끝 도그본 해석 취소), 계산 예 탭 20 → 실제 21.5 → 자르는 선 21.2(사용자 "측정 기록 근거 문구도 고쳐줘") — 문서 영향: docs/measurements/2026-12-09-fit-coupon.md, docs/spec/fabrication.md — 반영: ☑
- [확인] 2026-12-14 포맥스 3T v2 본 가공 주문 (도면 d9d49f7 case-sheet-layout.dxf, 32조각) → 남은 것: 받은 뒤 조립·Ø2 시험 구멍 실측(사용자 "v2 가공 맡겼어. 돌아와서 조립해보고 또 말해줄게.") — 문서 영향: docs/project-log.md — 반영: ☑
- [확인] 2026-12-14 도면 v2 = 주문본 (d9d49f7) 고정, 조립 후 수정은 docs/draft/v3/(사용자 "만약 문제가 있다면 다음 도면의 버전은 v3 이야.") — 문서 영향: docs/spec/design.md, docs/project-log.md — 반영: ☑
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
