# 화면 UI 설계 (2.4" TFT 240×320 세로 + 저항막 터치)

> **어느 안**: 두 안 공통 (수작업 안 v2 / PCB 보드 안). [두 안 비교](README.md#두-안-한눈에)

화면 배치·터치 조작·경고 기준 기본값 표의 기준 문서 (DES-UI-01). 화면을 그리거나 바꿀 때 봄.

- 요구사항·결정·추적은 [`docs/spec/`](docs/spec/README.md) (DEC-SYS-01)[^spec]
  - 화면 요구사항 [REQ-UI-01~68](docs/spec/requirements.md#5-화면터치-ui), 결정 [DEC-UI-01~56](docs/spec/decisions.md)[^id-range], 구현 상태 [traceability.md](docs/spec/traceability.md)
  - 핀·전원·API는 [design.md](docs/spec/design.md)
  - 옛 ID(UI-nn, D-nn, D-Qn)는 [id-map.md](docs/spec/id-map.md)
- 마지막 갱신: 2026-12-25 (fw 0.4.1). 펌웨어 구현 완료, 실물 확인 진행 중 (항목별 상태 [traceability.md](docs/spec/traceability.md))[^updated]

---

## 한눈에 보기

| 화면 | 들어가는 법 | 하는 일 |
|---|---|---|
| [메인](#31-메인-req-ui-0107-req-ui-1528364142) | 부팅, 화면 켜짐, [< 메인] | 측정값 타일 (구성 전체/선택), 상태바 (Wi-Fi·허브·시계·5V) |
| [그래프](#32-그래프-req-ui-15204651) | 메인 타일·줄 탭 | 10분/1시간/24시간 기록, 경고·위험 기준선, 가로로 끌어 지난 기록 |
| [메뉴](#33-메뉴-req-ui-222526353741) | 상태바 시계 탭, 제목 탭 = 일반 ↔ 개발자 | 일반 9줄 (통신·화면·센서·기타), 개발자 9줄 (센서·기타) |
| [I2C 상태/설정](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 | 0x44·0x62·0x6B 응답·식별, 선 상태, 통신 속도 |
| [화면 설정·메인 화면 구성](#33-메뉴-req-ui-222526353741) | 메뉴 › 화면, 메뉴 › 메인 화면 구성 | 상시 켜기·밝기·유지 시간·취침 모드 / 메인 구성 |
| [CO2 보정](#33-메뉴-req-ui-222526353741) | 메뉴 | 기준 ppm → [실행] 2초 (FRC) |
| 설치 고도 | 메뉴 | 고도 저장 → SCD41 적용 |
| [온습도 출처](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 › 센서 | 대표 온습도 자동/SHT45/SEN68/SCD41, 데이터시트 정확도 |
| [허브 연결](#33-메뉴-req-ui-222526353741) (옛 API 토큰) | 메뉴, 상태바 허브 아이콘 | 허브 [켬/끔]·상태, 토큰 표시, [허브 연결]·[재생성] 2초 |
| [터치 보정](#33-메뉴-req-ui-222526353741) | 메뉴, BOOT 2초 | 4점 보정 → NVS |
| [기기 정보](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 | 전압·버전·리셋 이유·팬 세정, [공장 초기화] 2초 |
| [글자 크기 보기](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 | 글꼴 크기별 쓰임새·예시 (읽기 전용, REQ-UI-47) |
| [재부팅](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 › 기타 | [재부팅] 2초 → 설정 저장 뒤 다시 시작 (REQ-UI-64) |
| [시각 설정](#33-메뉴-req-ui-222526353741) | 메뉴 › 기타 | 연·월·일·시·분 −/+, [저장]에서만 적용 (0.4.1) |
| [측정 설정](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 › 센서 | 측정·점검 간격, 전압 경고 기준을 실행 중에 바꿈, [모두 기본값] 2초 (0.4.2) |
| [원격 제어](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 › 기타 | [금지] [허용] (기본 금지), 진행 중인 동작·남은 시간, [지금 멈추기] (0.4.2) |
| [화면 칩](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 › 기타 | 칩·색 반전 고르기, [재부팅해서 적용] 2초, 재부팅 뒤 [유지] 확인 (0.4.2) |
| [점검 기록](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 › 기타 | 기록 상태·건수·용량, 시작·중지·재시작·종료, [기록 보기] (종류·정렬), [모두 삭제] 2초 (0.4.1) |
| [센서 기능](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 › 센서 | 팬 청소·센서 재부팅·가열 건조·자가 진단·공장 초기화 2초, 측정 간격·CO2 자동 보정 (0.4.1) |
| [전압 그래프](#35-센서-값-확인-req-ui-2324) | 센서 값 확인 › 전압 줄 | 전체 5V·센서 3.3V의 1분/10분/1시간, 경고 기준선 (0.4.1, 기준은 측정 설정 0.4.2) |
| [보정](#33-메뉴-req-ui-222526353741) | 메뉴 › 센서 | 전압 둘·센서 값 열 가지의 오프셋, 줄 탭 → 편집, [저장]에서만 적용 (0.4.2) |
| [센서 값 무시](#33-메뉴-req-ui-222526353741) | 개발자 메뉴 › 센서 | 전압 둘·센서 넷마다 사용/무시, 누르면 바로 (0.4.1) |
| [경고 기준](#34-경고-기준-req-ui-1014) | 메뉴 | 기준 표 (항목·단위·경고·위험, 14px), 줄 탭 → 편집 |
| [센서 값](#35-센서-값-확인-req-ui-2324) | 개발자 메뉴 | 센서별 raw·변환값 (스크롤) |
| [OTA 안내 상자](#37-ota-안내-상자-req-ui-55) | OTA 받을 때 자동 | 진행 막대·%, 완료·실패 표시 |
| [Wi-Fi](#36-wi-fi-연결-req-net-0105) | 메뉴, 상태바 Wi-Fi 아이콘 | 연결 상태, [설정 모드] 2초 → AP |

- 공통 규칙 (색·글꼴·버튼 크기): [§2](#2-공통-화면-규칙)
- 경고·위험 기준과 기본값 표: [§4](#4-경고위험-기준)
- 터치 제스처·화면 켜기·취침 모드: [§5](#5-터치-조작-req-ui-27323839)
- 그래프 기록 저장: [§6](#6-그래프-기록-req-data-010509)
- 구현 모듈·화면별 상태: [§8](#8-구현-현황-2026-12-25-fw-041)

---

## 1. UI 요구사항

[docs/spec/requirements.md §5](docs/spec/requirements.md#5-화면터치-ui)로 옮김 (2026-12-03, 지금 REQ-UI-01~68).

- 이 문서의 절 제목에 관련 REQ를 적음
- 옛 표(UI-01~29)의 새 ID는 [id-map.md](docs/spec/id-map.md) §1

---

## 2. 공통 화면 규칙

모든 화면이 따르는 크기·색·글꼴·버튼 규칙.

- 240×320 세로, TFT는 180° 돌려 장착 (`AQ_TFT_ROTATION` 기본 2)
- 위 20px 상태바 또는 제목줄 (뒤로 버튼 왼쪽)
- 색: 배경 검정, 기본 글자 흰색, 보조 글자 회색, **경고 주황, 위험 빨강**, 정상·연결 초록, 선택·버튼 파랑
- 글꼴
  - 메인 값: FreeSansBold24pt7b (넘치면 18pt)
  - 보정·고도 화면 큰 숫자: FreeSansBold24pt7b
  - 나머지: efontKR **12 / 14 / 16** 세 크기만, **굵은 글꼴 없음**, 강조는 알약 반전 (아래). 메뉴와 메뉴 안 화면은 14 이상 (DEC-UI-41, REQ-UI-50)[^font-sizes]

| 크기 | 쓰는 곳 |
|---|---|
| 12 | 메뉴 밖만: 메인 타일 단위·출처 센서, 그래프 눈금·시간·기준선 이름, 상태바 "데모" |
| 14 | 메뉴 안 전부: 메뉴 줄·분류 머리줄, 목록·표 줄과 열 머리줄 (경고 기준, 센서 값, 기기 정보, Wi-Fi, I2C), raw, 정확도·근거 기관·안내, 터치 보정 안내, 제목줄 [< 메뉴]. 메뉴 밖: 상태바 시계·전압, 타일 이름 |
| 16 | 제목줄 제목, 버튼 글자 (예외: 허브 연결 화면 [허브 연결]·[재생성] 14, 경고 기준 조건 버튼 14) |
| 예외 | FreeSansBold 24/18pt 숫자 (메인 값, 보정·고도), FreeSansBold 12pt (선택 구성 알약 이름) |

- 알약 반전 (DEC-UI-42): 옛 굵은 글자 자리. 양 끝 반원 상자 + 검정 글자, 높이 = 글자 + 4 (14 → 18), 반지름 = 높이/2, 좌우 여백 = 반지름 − 2. 상자는 흰색, 경고·위험 단계는 그 색, 안 쓰는 줄은 흐림
  - 쓰는 곳: 센서 값 센서 머리줄, I2C 주소, 기준 편집 "경고"·"위험", 메인 구성 줄 항목, CO2 확인 질문 (16), 글자 크기 보기 예시
  - 글씨로 되돌린 곳 (기기 보고 사용자 요청 2026-12-05~06, DEC-UI-42 보완): 메인 타일 이름, 화면 설정 −/+ 사이 값 (숫자 굵은 12pt, "23:00" 16), 기기 정보 "전압"

  - 펌웨어에는 쓰는 글자만 뽑은 서브셋이 들어감 (DEC-UI-34)
  - 화면 문구를 새로 넣으면 `python firmware/tools/font_subset.py`로 다시 만듦
  - 서브셋 밖 글자는 기기에서 `?`로 보임[^subset]
- efontKR에 없는 글자 `µ • ‹ › −`는 안 씀[^glyphs]
- 누름 영역 최소 크기 (REQ-UI-32, DEC-UI-39): 모든 영역 폭 30·높이 22px, 목록 줄은 화면 폭 (메뉴 28px, 경고 기준 25px), 2초 버튼 88×34px. 누르면 바로 색이 바뀜
- 화면 전체를 스프라이트에 그려 한 번에 갱신 (깜빡임 없음)
  - 본 보드 NodeMCU-32S는 PSRAM이 없어 내부 RAM에 8비트 색(256색) 77KB로 잡음 (DEC-HW-14)[^sprite]
  - 실물 색이 시뮬레이터(16비트)보다 거칠 수 있음

---

## 3. 화면

화면별 배치·좌표·동작. 그림은 픽셀 UI 시뮬레이터 `docs/ui/simulator.html`에서 만든 PNG.

- 그림: 240×320을 2배로 확대
- 글자: 펌웨어와 같은 비트맵 글꼴(efontKR, FreeSansBold) → 실물 TFT와 같은 픽셀[^fonts-js]
- 화면을 바꾸면 `python docs/ui/render_ui_images.py`로 그림을 다시 만듦
- 시뮬레이터는 펌웨어와 따로 그림 → 펌웨어 색 넘김 버그 (3d5f682)를 못 잡음. 보완: `pio test -e render` (c41a114): 실제 `src/display` 코드를 PC에서 그려 갱신 신호 색·모양 5개 검사, 그림 `firmware/.pio/render/`. 패널 설정 (반전·색 순서·방향)과 글자 겹침은 자동으로 못 잡음
- 시뮬레이터: 브라우저로 열어 마우스로 터치(탭·스와이프·스크롤·2초 누르기) 시험, 오른쪽 패널에서 측정값·센서 오류·전압·Wi-Fi 상태를 바꿈
- 글꼴 비교 (2026-12-02): 지금은 실물 비트맵 글꼴이라 선명함[^font-compare]

<table><tr><td align="center"><img src="docs/ui/before_pc/main_alert.png" width="240" alt="이전: PC 글꼴 (흐림)"><br><sub>이전: PC 글꼴 (흐림)</sub></td><td align="center"><img src="docs/ui/main_alert.png" width="240" alt="지금: 실물 글꼴 (efontKR + FreeSansBold18pt)"><br><sub>지금: 실물 글꼴 (efontKR + FreeSansBold18pt)</sub></td></tr><tr><td align="center"><img src="docs/ui/before_pc/sensors.png" width="240" alt="이전: PC 글꼴"><br><sub>이전: PC 글꼴</sub></td><td align="center"><img src="docs/ui/sensors.png" width="240" alt="지금: 실물 글꼴"><br><sub>지금: 실물 글꼴</sub></td></tr></table>

### 3.1 메인 (REQ-UI-01~07, REQ-UI-15·28·36·41·42)

측정값 10개를 타일(구성 '전체') 또는 줄(구성 '선택')로 보여 주는 첫 화면.

<table><tr><td align="center"><img src="docs/ui/main.png" width="240" alt="정상"><br><sub>정상</sub></td><td align="center"><img src="docs/ui/main_alert.png" width="240" alt="경고(주황)·위험(빨강) 섞임"><br><sub>경고(주황)·위험(빨강) 섞임</sub></td><td align="center"><img src="docs/ui/main_offline.png" width="240" alt="Wi-Fi·허브 끊김"><br><sub>Wi-Fi·허브 끊김</sub></td></tr></table>

**상태바** (DEC-UI-28, 연결 아이콘 DEC-UI-49)

| 자리 | 표시 | 누르면 |
|---|---|---|
| 왼쪽 | **Wi-Fi 아이콘**: 연결 = 초록 호 3단계 (−60·−70·−80 dBm 경계)[^wifi-icon], 켬인데 끊김 = 회색 + 빨간 빗금, 끔 (REQ-NET-18)·설정 모드 중 = 회색 | Wi-Fi 화면 (누름 칸 x 0~29) |
| 왼쪽 | **허브 아이콘** (집 모양, x 38): 초록 = 연결, 회색 + 빨간 빗금 = 켬인데 허브가 안 가져감 (REQ-NET-15, DEC-NET-05)[^hub-icon], 회색 = 허브 끔 (REQ-NET-19) 또는 Wi-Fi 끔[^hub-gray-old] | 허브 연결 화면 (누름 칸 x 30~59) |
| 가운데 | **시계 HH:MM:SS** (허브가 준 시각 + 시간대, 받기 전 "--:--:--") | 메뉴 (누름 영역 x 60~180, y 0~22) |
| 오른쪽 | 5V 레일 전압 `4.96V(5V)` (efontKR 14, 기준 벗어나면 주황), 무시 중이면 (기본) `--V(5V)` 회색 | — |

- 아이콘 누름 칸은 y 0~22 (REQ-UI-42, DEC-UI-33)
- 연결 아이콘 세 상태 (REQ-UI-56, DEC-UI-49, 0.4.0-dev f73f3a6): 연결 초록 · 끔 회색 · 켬인데 연결 불능 회색 + 빨간 빗금
  - 빗금은 왼쪽 아래 → 오른쪽 위, 바탕색 테두리 2.5px 위 빨강 1.5px
<table><tr><td align="center"><img src="docs/ui/status_off.png" width="240" alt="Wi-Fi·허브 끔 (회색)"><br><sub>Wi-Fi·허브 끔 (회색)</sub></td><td align="center"><img src="docs/ui/status_down.png" width="240" alt="켬인데 연결 불능 (빨간 빗금)"><br><sub>켬인데 연결 불능 (빨간 빗금)</sub></td><td align="center"><img src="docs/ui/status_hub_down.png" width="240" alt="Wi-Fi 연결·허브 안 가져감"><br><sub>Wi-Fi 연결·허브 안 가져감</sub></td></tr></table>
- 누르는 동안 시계처럼 눌림 배경
- 아이콘으로 연 화면은 [< 메인]으로 메인에 돌아감
- 아래 [메뉴]·가동시간 줄 없음 (가동시간은 기기 정보에)

**구성 '전체'** (기본)
- 타일 2열 5행, 한 칸 115×57px, 상태바 아래 화면 끝까지
- 윗줄: 항목 이름 왼쪽 (efontKR 14 회색 보통 글씨, 2026-12-05 알약에서 되돌림), 단위 오른쪽 (efontKR 12) (REQ-UI-48)
- 값: 오른쪽 정렬 FreeSansBold24pt, 기준선을 타일 아래 3px 위에 맞춤
- 칸 폭 − 10px를 넘는 5자리 값은 18pt (DEC-UI-29)[^digits]
- 온도·습도 타일: 대표 값이 SHT45가 아니면 이름 옆에 작게(12, 파랑) 출처 센서 "SEN68"·"SCD41" (REQ-SEN-03, 선택 구성도 같음)
- 값 글자색: 정상 흰색, 경고 주황, 위험 빨강 (§4). 센서 오류·값 없음은 회색 "--"
- VOC·NOx 단계 말 (REQ-UI-63, DEC-UI-52, 0.4.0-dev 80f83e3, 기기 확인 전): 이름 뒤에 짧은 말 (12) "평소"·"높음"·"매우 높음"
  - 색: 정상 초록 · 경고 주황 · 위험 빨강. 단계는 숫자 색과 같은 경고 등급 (§4.1)
  - 말이 있으면 단위 "지수"는 뺌 (남는 자리가 2px뿐이라 붙어 보임)
  - 값 없음·예열·학습 중이면 말 없음
- 타일을 누르면 그 항목의 그래프 (§3.2), 상태바 시계를 누르면 메뉴 (§3.3)
- **값 갱신 점** (REQ-UI-66, DEC-UI-54, 0.4.0-dev 44fa969, 기기 확인 전): 칸 이름 앞 지름 7 (이름 10px 오른쪽, 모든 칸 같은 열)
  - 상태 (§3.5와 같음): 방금 읽음 0.3초 초록 점 · 기다림 어두운 회색 점 · 예열·준비 중 **파란 테두리 원** · 없음 **붉은 X** · 오류·값 멈춤 **붉은 !**[^beat-x] (메인은 칸이 좁아 ! 만, 종류 글자 없음)
  - 점은 값을 낸 센서를 봄. 온도·습도는 지금 출처 (SHT45 → SEN68 → SCD41)
- PM4는 메인에 없음 (센서 값 확인 화면에만)

**예열 표시** (REQ-SEN-17, DEC-SEN-10)

<table><tr><td align="center"><img src="docs/ui/main_beat.png" width="240" alt="값 갱신 신호 (방금 읽음·기다림·SCD41 없음 X·ZE07 값 멈춤 !)"><br><sub>값 갱신 신호 (전체 구성)</sub></td><td align="center"><img src="docs/ui/main_fault.png" width="240" alt="오류: SEN68 칸들·온습도·CO에 붉은 !"><br><sub>오류 (!)</sub></td><td align="center"><img src="docs/ui/main_scd41_missing.png" width="240" alt="SCD41 미연결: CO2 칸 붉은 X"><br><sub>SCD41 미연결</sub></td><td align="center"><img src="docs/ui/main_index.png" width="240" alt="VOC·NOx 단계 말 (전체 구성)"><br><sub>VOC·NOx 단계 말 (전체 구성)</sub></td></tr></table>

<table><tr><td align="center"><img src="docs/ui/main_warmup.png" width="240" alt="전원 뒤 약 2분: NOx·HCHO·CO 예열, VOC 학습"><br><sub>전원 뒤 약 2분: NOx·HCHO·CO 예열, VOC 학습</sub></td></tr></table>

- 예열 중인 값은 숫자 대신 "예열 2:30" (남은 분:초, efontKR 16, 파랑, 값 자리 오른쪽 정렬)
- 경고·위험 색 없음, 판정·기록 안 함. 선택 구성 줄은 알약도 파랑
- VOC·NOx 학습 중 (1시간·6시간): 값은 보이고 이름 옆에 작게 "학습" (12, 파랑), 경고 판정 안 함
- 예열 시간은 값마다 다름 (PM 30초, VOC 60초, NOx 5분, HCHO 10분, CO2 약 65초, CO 3분. 표는 DEC-SEN-10)

**구성 '선택'** (REQ-UI-41, DEC-UI-32)
- 메뉴 › 메인 화면 구성에서 고름

<table><tr><td align="center"><img src="docs/ui/main_select.png" width="240" alt="선택 구성 (기본 CO2·PM2.5·VOC·HCHO)"><br><sub>선택 구성 (기본 CO2·PM2.5·VOC·HCHO)</sub></td><td align="center"><img src="docs/ui/main_select_alert.png" width="240" alt="경고(주황)·위험(빨강)·값 없음(회색)"><br><sub>경고(주황)·위험(빨강)·값 없음(회색)</sub></td></tr></table>

- 1행 온도·습도 타일은 '전체'와 같음
- 2~5행 자리에 가로 전체 줄 4개: x 3~237 (234×57), y 82·141·200·259, 간격 2px → 아래 끝 316
- 알약: 줄 왼쪽 86×32 (줄 안 x+6, 세로 가운데 y+12), 항목 이름을 FreeSansBold 12pt 검은 글자로 크게[^pill]
- 알약 색 = 단계: 정상 초록, 경고 주황, 위험 빨강, 값 없음 회색(흰 글자)
- 값: FreeSansBold 24pt 오른쪽 정렬 (줄 오른쪽 6px 안, 기준선 y+50)
  - 알약 오른쪽 8px까지 안 들어가면 18pt
  - 글자색은 타일과 같음 (정상 흰색·경고 주황·위험 빨강·값 없음 회색 "--")
- 단위: efontKR 12, 줄 오른쪽 위 (y+3, 타일과 같은 자리)
- VOC·NOx 줄: 알약 오른쪽 윗줄에 긴 말 (12) "평소 수준"·"평소보다 높음"·"매우 높음 · 환기" (가장 긴 말 96px, 단위 앞 8px), 색은 알약과 같은 단계 색 (REQ-UI-63)
- 값 갱신 점 (REQ-UI-66): 위 온도·습도 칸은 '전체'와 같고, 아래 줄은 왼쪽 아래 구석 (알약·글자 그대로)
- 줄 항목: 온도·습도를 뺀 8개 (PM1·CO2·PM2.5·CO·PM10·VOC·NOx·HCHO) 중 하나. 같은 항목을 여러 줄에 골라도 됨
- 줄을 누르면 그 항목의 그래프 (누름 판정은 `touch_layout.h` `selectRowRect` + 메뉴 `mainItemAt`)

**쪽 넘기기** (REQ-UI-54, DEC-UI-46, fw 0.3.0)
- 1쪽 = 고른 4줄, 2쪽부터 고르지 않은 나머지 항목 (온도·습도 제외, 메인 순서) 4줄씩. 1행 온도·습도 타일은 모든 쪽에
- 왼쪽으로 밀면 다음 쪽, 오른쪽으로 밀면 이전 쪽. 끝에서 멈춤 (돌지 않음)
- 상태바 허브 아이콘과 시계 사이에 쪽 점
- 2쪽 줄을 눌러 그래프로 갔다 오면 보던 쪽. 메인 복귀 시간 (REQ-UI-53)·화면 꺼짐 뒤 1쪽. '전체' 구성은 쪽 없음

<table><tr><td align="center"><img src="docs/ui/main_select_beat.png" width="240" alt="선택 구성 값 갱신 점"><br><sub>선택 구성 값 갱신 점</sub></td><td align="center"><img src="docs/ui/main_select_index.png" width="240" alt="선택 구성 VOC·NOx 긴 말"><br><sub>선택 구성 VOC·NOx 긴 말</sub></td></tr></table>

<table><tr><td align="center"><img src="docs/ui/main_select_page2.png" width="240" alt="선택 구성 2쪽 (나머지 항목)"><br><sub>선택 구성 2쪽 (나머지 항목)</sub></td></tr></table>

### 3.2 그래프 (REQ-UI-15~20·46·51)

한 항목의 기록을 3가지 기간으로 보여 줌 (30일은 fw 0.3.2에서 삭제, DEC-DATA-06). 기준 값은 세로축 눈금과 점선으로.

<table><tr><td align="center"><img src="docs/ui/graph.png" width="240" alt="CO2 1시간 (위험 2000이 범위 밖이면 "2000↑")"><br><sub>CO2 1시간 (위험 2000이 범위 밖이면 "2000↑")</sub></td><td align="center"><img src="docs/ui/graph_10m.png" width="240" alt="CO2 10분"><br><sub>CO2 10분</sub></td><td align="center"><img src="docs/ui/graph_24h.png" width="240" alt="PM2.5 24시간"><br><sub>PM2.5 24시간</sub></td><td align="center"><img src="docs/ui/graph_voc.png" width="240" alt="VOC 그래프 (지금 단계 말)"><br><sub>VOC (지금 단계 말)</sub></td></tr></table>

**배치**
- 위: [뒤로], 항목 이름·단위, 기간 버튼 [10분][1시간][24시간] (처음 10분, DEC-UI-31, 폭 74, fw 0.3.2부터 3개[^period-old]). 나머지는 모두 그래프
- 세로축 위 왼쪽에 단위 (예: ppm)
- VOC·NOx 그래프: 축 단위 줄 오른쪽에 "지금 평소 수준" (12, 단계 색, REQ-UI-63)
- 평균/최대/최소 숫자, 설명 문구, 그래프 안의 '경고'·'위험' 글자 없음

**가로축 (시간)**

| 기간 | 눈금 간격 | 해상도 |
|---|---|---|
| 10분 | 2분 (글자는 4분마다) | 10초 × 60점 (RAM만, 60분 보관, DEC-DATA-05) |
| 1시간 | 15분 | 1분 × 60점 (6시간 보관, 재부팅 뒤 남음, DEC-DATA-02·05) |
| 24시간 | 6시간 | 10분 × 144점 (24시간 보관 = 한 화면, fw 0.3.3) |

- 맨 왼쪽은 단위만 ("분"), 눈금마다 숫자, 맨 오른쪽 "지금", 옅은 세로 격자선
- 눈금은 시각에 붙음 (지금에서 눈금 간격의 배수만큼 전): 끌면 격자·글자가 데이터와 같이 움직이고, 오른쪽·왼쪽 끝 글자와 겹치는 눈금 글자는 뺌 (DEC-UI-43)

**세로축과 기준선**
- **기준 값은 왼쪽 세로축 눈금으로**: 경고 값 주황, 위험 값 빨강 글자. 그 높이에 같은 색 점선
- 눈금 (REQ-UI-20): 1·2·2.5·5 × 10ⁿ 간격으로 4~6칸 (예: CO2 250, PM2.5 10), 축 끝도 눈금에 맞춤
- 눈금 값은 회색 + 그래프 안에 옅은 가로 눈금선
- 경고·위험 값 글자와 겹치는 눈금 값은 생략 (기준 값 우선)
- 범위: 데이터와 경고선은 항상 포함
- 위험선이 범위 밖이면 축 맨 위에 빨간 "2000↑"만[^danger-off]
- 조건이 범위(내·외)인 항목 (온도·습도)은 아래·위 경계선 둘 다

**조작** (DEC-UI-40·43)
- 가로로 끌면 시간 이동 (REQ-UI-51): 그래프가 손가락을 따라 점 단위로 움직이고 떼면 그 자리에 멈춤. 오른쪽으로 끌면 과거
  - 점 간격: 10분·1시간 약 3.4px, 24시간 1.4px. 방향을 바꿀 땐 4px 넘게 움직여야 따라감 (저항막 떨림)
  - 처음 20px 움직인 방향이 세로면 시간은 그대로 (항목 전환). 끌기 없이 튕긴 스와이프만 반 화면
  - 시간 글자 (fw 0.3.1): 10분·1시간 그래프는 "-HH:MM" 두 자리 ("-01:00", "-05:45", 분 반올림), 0 시점은 "지금", 맨 왼쪽 단위 글자 없음. 10분 그래프 글자는 4분마다 (눈금선은 2분마다). 24시간은 그대로[^label-old]
  - 과거를 보는 동안 맨 오른쪽 눈금은 "지금" 대신 파랑 글자 ("-01:00")
  - 가장 오래된 점이 왼쪽 끝에 닿으면 그래프 안 왼쪽 위에 "기록 처음", 더 안 움직임. 24시간은 보관 = 한 화면이라 안 움직임 (fw 0.3.3, DEC-DATA-07)
  - 기록이 한 화면보다 짧으면 움직일 곳이 없음: 끄는 동안 그래프 안 왼쪽 위에 파랑 "기록이 짧아 이동 없음" (DEC-UI-44). 한 화면을 넘으면 넘는 만큼만 움직임
  - 끄는 중 새 점이 들어와도 보던 곳이 안 튐. 끌기 밖에서는 "지금에서 몇 점 전" 유지 (새 점마다 같이 밀림)
  - 기간 버튼 (같은 버튼 포함)·[뒤로]·화면 꺼짐 = "지금"으로. 항목을 바꿔도 시간 위치 유지
- 관성 (DEC-UI-45, fw 0.3.0): 빠르게 튕기고 떼면 (떼기 전 120ms 속도 0.4 px/ms 넘음) 같은 방향으로 미끄러지다 멈춤 (감속 0.004 px/ms², 최대 3 px/ms). 80ms 넘게 멈췄다 떼면 관성 없음. 기록 끝·다시 누름·화면 떠남에서 멈춤. 값은 실물 보고 조정
- 위아래로 밀면 항목 (REQ-UI-46): 위로 = 다음, 아래로 = 이전 (메인 순서). 관성 없음

<table><tr><td align="center"><img src="docs/ui/graph_past.png" width="240" alt="1시간 그래프를 끌어 -60분"><br><sub>1시간, 끌어서 -60분</sub></td><td align="center"><img src="docs/ui/graph_drag.png" width="240" alt="10분 그래프를 끌다 멈춤 (-6.2분)"><br><sub>10분, 점 단위로 멈춤 (-6.2)</sub></td><td align="center"><img src="docs/ui/graph_oldest.png" width="240" alt="기록 처음 표시 (0.3.2까지의 24시간 그래프, 3일 보관)"><br><sub>"기록 처음" 표시 (옛 그림: 24시간을 3일 보관하던 0.3.2까지. 지금은 10분·1시간에서만 나옴)</sub></td></tr><tr><td align="center"><img src="docs/ui/graph_short.png" width="240" alt="1시간, 25분만 모임, 끄는 중"><br><sub>기록이 한 화면보다 짧음, 끄는 중 (DEC-UI-44)</sub></td></tr></table>

### 3.3 메뉴 (REQ-UI-22·25·26·35·37·41)

상태바 시계로 여는 메뉴와 그 아래 하위 화면 (I2C 스캔·터치 보정·화면·CO2 보정·허브 연결·기기 정보).

<table><tr><td align="center"><img src="docs/ui/menu.png" width="240" alt="메뉴"><br><sub>메뉴 (일반)</sub></td><td align="center"><img src="docs/ui/menu_dev.png" width="240" alt="개발자 메뉴"><br><sub>개발자 메뉴</sub></td><td align="center"><img src="docs/ui/menu_dev_title_pressed.png" width="240" alt="개발자 메뉴, 제목을 누르는 중"><br><sub>제목을 누르는 중</sub></td></tr><tr><td align="center"><img src="docs/ui/i2c.png" width="240" alt="I2C 상태/설정"><br><sub>I2C 상태/설정</sub></td><td align="center"><img src="docs/ui/info.png" width="240" alt="기기 정보"><br><sub>기기 정보</sub></td></tr></table>

**메뉴**
- 분류 머리줄 16px (14, 회색, 누름 없음) + 줄 28px (30px 간격, 이름 14)
- 일반 메뉴와 개발자 메뉴로 나눔 (0.4.1, 사용자 2026-12-26, 기기 확인 전). 순서는 REQ-UI-52 (옛 REQ-UI-22)를 둘로 나눈 것

| 메뉴 | 분류와 줄 | 높이 (한 화면 298px) |
|---|---|---|
| 일반 | **통신** Wi-Fi 연결, 허브 연결 · **화면** 화면, 메인 화면 구성, 터치 보정 · **센서** 경고 기준, 보정, CO2 보정, 설치 고도 · **기타** 시각 설정 | 366px, 68px 스크롤 |
| 개발자 | **센서** 센서 값 확인, 센서 기능, 센서 값 무시, 측정 설정, 온습도 출처, I2C 상태/설정 (~~I2C ID 스캔~~, 2026-12-26) (순서 2026-12-27) · **기타** 원격 제어, 점검 기록, 기기 정보, 글자 크기 보기, 화면 칩, 재부팅 | 394px, 96px 스크롤 |

- 직결 SDK가 든 빌드(`AQ_ST_SDK`)만 개발자 메뉴 맨 위에 **통신** 연결 방식, API 토큰이 더 있음 (470px, 172px 스크롤, 아래 "스마트싱스 연결 방식")
- 전환: 제목 "메뉴 ⇄"을 한 번 누르면 "개발자 메뉴 ⇄", 다시 누르면 일반. 바꾸면 맨 위부터
  - 누름 영역 `kMenuTitle` x 70~239, y 0~21 ([< 메인] x 0~69 바로 오른쪽). 누르는 동안 제목이 파랑 알약
  - ⇄는 글꼴에 없어 선으로 그림
- 개발자 메뉴는 제목줄 배경이 진한 파랑 (`kSelFill`)
- 메인에서 열면 늘 일반. 화면 꺼짐·메인 복귀 뒤에도 일반
- 하위 화면에서 돌아오면 들어온 쪽 메뉴와 스크롤 위치 유지[^menu-old]. 상태바 아이콘으로 연 화면은 그대로 메인으로
- 오른쪽 작은 글자: 통신 두 줄 연결 상태 (아래), 설치 고도 값, 온습도 출처 모드, I2C 속도, 무시하는 개수·보정한 개수 ("2개", 없으면 "없음"), 시각 설정 `26.12.26/14:05:09` (1초마다) 또는 "설정 필요" (빨강), 점검 기록 "꺼짐" (회색)·"기록 중" (초록)·"중지됨" (파랑)

**통신 두 줄 상태** (REQ-UI-62, DEC-UI-51, 0.4.0-dev 9f49a7f, 기기 확인 전)

| 상태 | 색 | Wi-Fi 연결 | 허브 연결 |
|---|---|---|---|
| 꺼짐 | 회색 | Wi-Fi 끔 (REQ-NET-18) | 허브 연결 끔 (REQ-NET-19) |
| 켜짐 | 파랑 | 켠 뒤·부팅 뒤 아직 한 번도 연결 안 됨, 20초까지[^link-wait] | 같음, 120초까지 |
| 설정 필요 | 빨강 | 저장된 공유기 없음 | 허브에 등록된 적 없음 (구독 주소 `hub_host` 없음) |
| 연결 안 됨 | 빨강 | 설정은 있는데 연결 실패·끊김 | 같음 + Wi-Fi 끔 |
| 연결됨 | 초록 | 연결 | 상태바 허브 아이콘 초록과 같은 조건 |

- 한 번 연결됐다 끊기면 기다리지 않고 바로 "연결 안 됨"
- Wi-Fi 화면 상태 줄 (§3.6)·허브 연결 화면 상태 상자도 같은 판정·색. 상태바 아이콘 (REQ-UI-56)은 그대로
- 함수: `ui::wifiLinkStatus`·`hubLinkStatus`·`linkStatusShort`, 기다림 `ui::LinkWait`

<table><tr><td align="center"><img src="docs/ui/menu_links.png" width="240" alt="통신 두 줄: 연결됨·켜짐"><br><sub>통신 두 줄 (연결됨·켜짐)</sub></td><td align="center"><img src="docs/ui/menu_links_red.png" width="240" alt="통신 두 줄: 설정 필요·연결 안 됨 (빨강)"><br><sub>설정 필요·연결 안 됨 (빨강)</sub></td></tr></table>

<table><tr><td align="center"><img src="docs/ui/menu_scrolled.png" width="240" alt="메뉴 끝까지 스크롤"><br><sub>메뉴 끝까지 스크롤</sub></td><td align="center"><img src="docs/ui/temp_source.png" width="240" alt="온습도 출처"><br><sub>온습도 출처</sub></td></tr></table>

**온습도 출처** (REQ-SEN-03)
- 네 줄 (y 26부터 56px 간격, 높이 52): 이름 14 + 지금 값 오른쪽, 아래 정확도 12. 값은 소수 둘째 자리·습도 `%RH` ("23.40°C 42.31%RH", 0.4.1 18b1891, 기기 확인 전)[^temp-src-dec]. 고른 줄은 파랑 채움·테두리
- 자동 (기본): SHT45 → 없음·오류면 SEN68 → SCD41. 고정: 그 센서만 (없으면 "--")
- 바꾸면 바로 적용, 몇 초 뒤 NVS 저장. API `temp_source_mode`로도 바꿈

| 줄 | 화면 정확도 (typ.) | 근거 (docs/sensors.md) |
|---|---|---|
| SHT45 | ±0.1 °C · ±1.0 %RH | SHT4x v7.3 p.4 Table 1·p.6 Table 2 |
| SEN68 | ±0.45 °C · ±4.5 %RH | SEN6x v1.0 p.6 Table 3 (15~30 °C, 25 °C 30~70 %RH), 기기 발열은 온도 오프셋으로 |
| SCD41 | ±0.8 °C · ±6 %RH | SCD4x v1.7 p.3 Table 2·3 (15~35 °C, 20~65 %RH) |

**I2C 상태/설정** (~~I2C ID 스캔~~)[^i2c-speed-menu]
- 들어갈 때와 [다시 스캔]에서 한 번 스캔 (읽기 전용, 드라이버 `scanI2c()`)
- 표시: 0x44·0x62·0x6B 응답과 시리얼, 예상 밖 주소, 장치 연결 수·버스 복구 횟수
- 센서 줄 (사용자 2026-12-26 "장비 ID 가 앞에 나올 필요는 없어 보여"): "[갱신 신호] SHT45 (ID 0x44)", 점 x 14·이름 x 23 (세 줄 같게, ~~주소 알약 앞~~). 오른쪽 상태 그대로
  - 둘째 줄: 세 센서 같게 "시리얼 XXXX", 못 읽었으면 "시리얼 못 읽음" (사용자 2026-12-26 "SHT 는 그냥 시리얼 로 시작하는데 …", ~~"SCD41 시리얼 …"~~)
  - 센서가 스스로 알려 준 변종·제품명이 기대(SCD41·SEN68)와 다를 때만 붉게 "SCD40 감지, 시리얼 …". 14로 넘치면 12
  - 이름 없는 주소도 같은 꼴: "알 수 없음 (ID 0x3C·0x50·0x77)" (~~"예상 밖: 0x3C …"~~) y 232
- 장치 연결·복구 한 줄 y 51 (사용자 2026-12-26 "장치 연결과 버스 복구는 같은 행으로 합쳐줘."): 왼쪽 x 4 "장치 연결(예상) : 2(3) 개" (같으면 초록·모자라면 주황), 오른쪽 끝 236 "복구 N회" (0 초록·아니면 주황, 1000 이상 "복구 999+")
  - 글자 14 실측으로 사이 8px 넘는 가장 긴 꼴: 원문 → "장치 연결(예상): 2(3)개" (복구 0~99회·999+) → "장치 연결(예상):2(3)개" (100~999회). 겹침 시험 test_render (0·12·123·999·1000회)
  - 옛 아래 줄 "장치 N개 / 예상 3개" 없앰
- 선 상태 (2026-12-23 사용자 "선 상태 추가", 기기 확인 전): 스캔 직전 SDA·SCL을 내부 풀업·풀다운으로 읽어 "SDA 정상 · SCL 정상"[^i2c-line]
- 배치 (0.4.1 54595ca, 기기 확인 전)[^i2c-rows]: 장치 연결·복구 줄 y 51, 그 아랫줄 "SDA … · SCL …" y 69 왼쪽 x 8
- 갱신 신호 (0.4.1, 사용자 2026-12-25 "i2c id 스캔에도 정상 동작하는지 확인 목적으로 센서 이름 앞에 동일하게 heartbeat"): 이름 앞 지름 7 점·파란 테두리·X·! (x 14). 스캔 결과가 아니라 **실제 값 읽기**를 따라감 (센서 값 화면과 같은 판정), 이 화면에 있는 동안 점만 부분 갱신
- 오류 종류: 오른쪽 "응답" 자리에 (센서 값 화면과 같은 문구, 응답한 주소만). "SEN68 (ID 0x6B)"와 가장 긴 오류 글자 ("팬 속도 이상") 사이 8px 넘음 (test_render)
  - 장치 칸 y 80 + 48i, 높이 44 (마지막 칸 끝 220), 알 수 없는 주소 232, "통신 속도 (kHz)" 261. 아래 버튼 줄 (y 272~304)과 안 겹침
- 통신 속도 (0.4.1, 사용자 2026-12-26, 기기 확인 전): 아래 줄 [25] [50] [100] kHz (x 8·58·108, 폭 46) + [다시 스캔] (x 162, 폭 70, 글자 14)
  - 고른 것 파랑. 누르면 바로 적용 (`Wire.setClock`, loop 안이라 진행 중인 전송 없음)·NVS 저장. 버스 복구·선 점검 뒤 Wire를 다시 열 때도 같은 속도
  - 기본 = 빌드 값 `AQ_I2C_HZ` (이번 기기 50). 저장된 적 없거나 목록 밖이면 기본, 공장 초기화도 기본. API로는 못 바꿈 (`/api/info` `i2c_scan.khz` 읽기만)
  - 위 100 = SEN6x 최대 100 kbit/s. 아래 제한은 없음 (SCD4x 0~400 kHz, SHT4x·SEN6x I2C 표준 모드). 25 kHz에서 가장 긴 읽기 48바이트 ≈ 17 ms < Wire 시간 제한 50 ms
  - 바꾸면 점검 기록에 한 줄 "I2C 속도 50 → 100 kHz" (분류 I2C 선)
  - 메뉴 줄 오른쪽에 지금 속도 "50 kHz" (회색), 맨 위 줄 "GPIO SDA 21 · SCL 22 · 50kHz"

<table><tr><td align="center"><img src="docs/ui/i2c.png" width="240" alt="I2C 상태/설정 50 kHz"><br><sub>50 kHz (기본)</sub></td><td align="center"><img src="docs/ui/i2c_speed_25.png" width="240" alt="25 kHz"><br><sub>25 kHz</sub></td><td align="center"><img src="docs/ui/i2c_speed_100.png" width="240" alt="100 kHz"><br><sub>100 kHz</sub></td><td align="center"><img src="docs/ui/i2c_speed_fault.png" width="240" alt="가장 긴 경우 + 알 수 없는 주소 (25 kHz)"><br><sub>가장 긴 경우 + 알 수 없음</sub></td><td align="center"><img src="docs/ui/i2c_variant.png" width="240" alt="SCD41 자리 SCD40 감지 (붉음)"><br><sub>변종 다름</sub></td></tr></table>

<table><tr><td align="center"><img src="docs/ui/i2c_scd41_missing.png" width="240" alt="SCD41 미연결: 0x62 줄 붉은 X"><br><sub>SCD41 미연결</sub></td><td align="center"><img src="docs/ui/i2c_fault.png" width="240" alt="오류 종류: CRC 오류·시간 초과·팬 오류"><br><sub>오류 종류</sub></td><td align="center"><img src="docs/ui/i2c_warmup.png" width="240" alt="예열 중: 파란 테두리"><br><sub>예열 중</sub></td><td align="center"><img src="docs/ui/i2c_bad.png" width="240" alt="가장 긴 경우 (복구 123회, SDA 끊김 · SCL GND, SCD41 응답 없음)"><br><sub>가장 긴 경우</sub></td></tr></table>
- [다시 스캔]은 눌린 동안 파랑. 버튼 아래 "n번째 스캔 · 방금" (3초 안 파랑) → "m초 전"·"m분 전" (회색). 결과가 같아도 다시 했는지 보임 (사용자 2026-12-05)

**터치 보정** (REQ-UI-35)
- [시작] → LovyanGFX 4점 보정 → NVS `aqtouch/cal` 저장 (env:tfttest와 같은 형식)
- 터치가 어긋나 메뉴를 못 쓰면 보드 BOOT 버튼 2초

**화면**
- 상시 켜기, 밝기, 유지 시간[^hold-label]
- **복귀 (초)** −/+ (REQ-UI-53, fw 0.3.0): 메인 밖 화면에서 터치 없이 이 시간이 지나면 메인 1쪽. 10~300, 10 단위, 기본 30, 빠른 반복 100초씩. 예외: Wi-Fi 설정 모드 안내, 허브 연결 창이 열린 토큰 화면
- **취침 모드** (REQ-UI-38·39) 줄 y 206: 켜기, 시작·끝 시각 10분 단위, 취침 밝기 기본 10%
- 아래 안내 두 줄 y 218·240 ("복귀: 터치 없으면 메인으로" 포함)[^layout-entry-old]
- 글자 (사용자 2026-12-05): 이름·줄·안내 16. −/+ 사이 값은 알약 없이 숫자 FreeSansBold 12pt (두 버튼 사이 56px), 취침 시작·끝 "23:00"은 16. 취침 화면 라벨은 "밝기 (%)"로 줄임

**메인 화면 구성** (DEC-UI-32)
- [전체] [선택] 버튼 (y 31, 62×26)
- 1줄~4줄 (y 77·123·169·215): 각각 항목 이름과 [<] [>] (36×26, x 100·192)로 8개 항목을 돌아가며 고름
- '전체'면 줄을 흐리게 하고 누름 무시
- 바꾸면 바로 적용, 몇 초 뒤 NVS 저장. [< 메뉴]로 돌아감 (메뉴 '화면' 분류에서 들어옴, 2026-12-06)
- API `main_layout`·`main_rows`로도 바꿀 수 있음

<table><tr><td align="center"><img src="docs/ui/display.png" width="240" alt="화면 설정"><br><sub>화면 설정</sub></td><td align="center"><img src="docs/ui/main_layout.png" width="240" alt="메인 화면 구성: 선택"><br><sub>메인 화면 구성: 선택</sub></td><td align="center"><img src="docs/ui/main_layout_all.png" width="240" alt="메인 화면 구성: 전체 (줄 흐림)"><br><sub>메인 화면 구성: 전체 (줄 흐림)</sub></td></tr></table>

**CO2 보정**
- 기준 ppm −/+ → 확인 화면 [실행] 2초

**허브 연결** (옛 이름 API 토큰, REQ-SEC-11·12, DEC-SEC-06, 이름 DEC-UI-51)

- 메뉴 이름·화면 제목 "허브 연결" (~~API 토큰~~, 2026-12-25). 버튼·동작·API 필드·설정 키는 그대로

| 요소 | 위치 | 내용 |
|---|---|---|
| **허브 연결 [켬/끔]** | 맨 위 (x 168, y 26, 60×24) | REQ-NET-19, DEC-UI-50 (0.4.0-dev). 탭하면 바뀌고 저장 |
| 토큰 | 두 줄 (y 62·86) | 왼쪽에 이름 "API 토큰" (14, 회색, x 12), 값 (16) 오른쪽 맞춤 (x 228까지). 토큰 없으면 "Wi-Fi 설정 후 생성" |
| 허브 연결 상태 상자 | y 106~138 | 늘 허브 상태 (`ui::hubStatusText`, 메뉴 줄과 같은 판정·색, 9f49a7f): "허브 꺼짐 · 앱에서 오프라인"(회색) / "허브 켜짐"(파랑) / "허브 켜짐 / 설정 필요"(빨강) / "허브 켜짐 / 연결 안 됨"·"허브 켜짐 / Wi-Fi 꺼짐"(빨강) / "허브 켜짐 / 연결됨"(초록)[^hub-box-old]. 대기 중 파랑 "허브 연결 대기 중 1:58"·건넨 뒤 30초 초록 "허브에 연결됨"이 먼저 |
| 안내 | 4줄 (y 152·170·188·206) | 앱 기기 추가 → [허브 연결] 2초 → 2분 안 연결, 안 되면 드라이버에 토큰 입력 |
| 경고 | y 234 | 주황, "재생성하면 허브 연결 다시" |
| **[허브 연결] 2초** | x 12, y 262, 120×44 | 파랑, 대기 중이면 채움 |
| **[재생성 2초]** | x 140 (120 옆), 88×44 | 주황 |

- [허브 연결] 2초 → 2분 창: 그동안 허브(Edge 드라이버)가 `POST /api/pair`로 토큰을 한 번 받아 감. 다시 2초 누르면 다시 2분
- 창이 닫히는 때: 2분 지남, 토큰 건넴, 이 화면을 떠남[^leave], [재생성]
- 앱에 토큰을 직접 넣는 방식도 그대로 됨 (허브 연결이 안 될 때)
- 허브 연결 끔이면: 상자 "허브 꺼짐 · 앱에서 오프라인", [허브 연결] 흐리고 2초 누름 막힘 (열린 창도 닫힘), [재생성]은 됨. 기기는 허브 요청에 503 (DEC-NET-09)

<table><tr><td align="center"><img src="docs/ui/token.png" width="240" alt="허브 연결"><br><sub>허브 연결</sub></td><td align="center"><img src="docs/ui/token_pairing.png" width="240" alt="허브 연결 대기 중 (상태바 허브 아이콘으로 열면 [< 메인])"><br><sub>허브 연결 대기 중 (아이콘으로 열면 [&lt; 메인])</sub></td><td align="center"><img src="docs/ui/token_paired.png" width="240" alt="허브에 연결됨"><br><sub>허브에 연결됨</sub></td><td align="center"><img src="docs/ui/token_hub_off.png" width="240" alt="허브 연결 끔"><br><sub>허브 연결 끔</sub></td></tr></table>

**기기 정보**
- 5V·센서 3.3V 현재/최저/최고
- 펌웨어 버전, 가동시간, 화면 컨트롤러, RAM 두 줄 (아래), IP
- RAM 두 줄 (REQ-UI-26 보완, fw 0.3.3, DEC-UI-47)[^ram-old]: 8비트 힙 기준 (malloc·Wi-Fi가 쓰는 일반 메모리, DEC-SYS-03[^info-heap-old])
  - "가용/전체" `65 KB / 266 KB` (`free_heap` / `heap_total`)
  - "Min/Max" `47 KB / 77 KB` (최근 24시간 최소 / 최대, 없으면 "- / -")
  - "/"는 두 줄 같은 x 133: 앞 값 오른쪽 맞춤, 뒤 값 왼쪽 맞춤
  - Min/Max 줄 오른쪽 끝 12px 흐린 글자: 켠 지 24시간 전 "켠 뒤", 넘으면 "24시간"
- 아래 줄 10개, 간격 17px (y 98~251, [공장 초기화] y 266과 안 겹침)[^info-old]
- 리셋 이유·저전압 횟수 ("poweron·저전압 0", 값 칸 158px), 부팅 횟수
- 시각: 허브가 시각을 주면 현지 시각 (시간대 기본 UTC+9)
- **마지막 팬 세정·경과 시간** (REQ-SEN-15)
- **[공장 초기화] 2초** (REQ-UI-37)[^factory]

**글자 크기 보기** (REQ-UI-47)
- 화면 글자 기준(§2 글꼴 표)을 실물에서 눈으로 익히는 화면. 읽기 전용
- 크기마다 한 덩어리: 위에 크기 이름(파랑 14)·쓰는 곳(회색 14, 오른쪽), 아래 그 글꼴로 쓴 예시
- 순서: 12 ("메뉴 밖만") · 14 (예시 옆에 "강조 알약") · 16 · 숫자 12pt · 18pt · 24pt (덩어리 높이 `kFontRowH` 38~62, 내용 278px). 굵은 줄 없음
- 숫자 글꼴(FreeSansBold)은 ASCII만 → 예시도 숫자·영문만
- 한 화면(282px)에 다 들어가 지금은 스크롤 없음. 넘치면 센서 값처럼 끌어 스크롤

<table><tr><td align="center"><img src="docs/ui/font_sizes.png" width="240" alt="글자 크기 보기"><br><sub>글자 크기 보기</sub></td></tr></table>

**측정 설정** (0.4.2, 사용자 2026-12-27 "설정 가능한 것들은 런타임 때에 설정 가능하도록 해주는게 좋겠어", 기기 확인 전)
- 줄을 누르면 다음 값, 바로 적용·저장. 기본값과 다르면 값이 파랑. 표는 `lib/ui/tuning.h`, 434px라 끌어서 스크롤

| 분류 | 줄 | 값 (굵은 것이 기본) |
|---|---|---|
| 센서 | SCD41 간격 | **30초** · 5초 (센서 기능의 측정 간격과 같은 값) |
| 센서 | SCD41 빠른 복구 | **켬** · 끔 |
| 센서 | SHT45 간격 | 1 · **2** · 5 · 10 · 30초 |
| 센서 | SEN68 간격, ZE07-CO 간격 | 1초 고정 (센서가 정함, 흐리게, 누름 없음) |
| 전압 | 전압 간격 | **0.1** · 0.2 · 0.5 · 1초 |
| 전압 | 5V 하한 | **4.60V**, 4.00~5.00V |
| 전압 | 3.3V 하한 · 상한 | **3.20V** · **3.40V**, 3.00~3.30V · 3.30~3.60V (둘은 10mV 넘게 떨어짐) |
| I2C 점검 | 평소 | 10 · 30 · **60** · 300초 |
| I2C 점검 | 문제 때 | **0.5** · 1 · 5초 |

- 전압 하한·상한은 −/+ 10mV, 길게 누르면 50mV씩. 상태바·기기 정보의 주황 글자와 전압 그래프 기준선이 이 값을 씀
- [모두 기본값]: 2초 누름, SCD41 간격도 30초로
- 메뉴 오른쪽: 기본값에서 바뀐 수 ("2개", 없으면 "기본")

**스마트싱스 연결 방식** (실험 브랜치, 사용자 2026-12-28 "스싱 연결은 자동이면 허브 연결을 기본으로 하고, 직결은 차순위로 하자. 그리고 둘 중 하나를 고를 수 있도록 해줘.", 그림 확정 2026-12-28, 기기 확인 전)
- 직결 SDK가 든 빌드에만 있음. 없으면 메뉴·화면·아이콘이 예전 그대로 (늘 허브 방식)
- 개발자 메뉴 › 통신 › **연결 방식**: 자동 (기본)·허브·직결 세 줄, 누르면 바로 저장. 허브·직결 줄 오른쪽에 그 길의 상태, 아래에 지금 쓰는 길
- 개발자 메뉴 › 통신 › **API 토큰**: 토큰 보기, [재생성] 2초. 방식과 상관없이 늘 있음 (직결이면 허브 연결 화면이 없으므로)
- 일반 메뉴 허브 연결 줄

| 방식 | 줄 이름 | 오른쪽 | 누르면 |
|---|---|---|---|
| 허브 | 허브 연결 | 예전 그대로 | 허브 연결 화면 그대로 |
| 자동 | 스마트싱스 연결 | "허브 연결됨"·"직결 연결됨" (초록), 둘 다 아니면 켜짐·연결 안 됨·시각 필요·설정 필요 | 허브 연결 화면 + "직결" 상태 줄 (y 142, 누르면 직결 상태) |
| 직결 | 스마트싱스 직결 | 연결됨 (초록)·연결 중 (파랑)·등록 필요·시각 필요·Wi-Fi 없음·메모리 적음·오류 (빨강) | 직결 상태 화면 |

- 직결 상태 화면 맨 위 **직결 [켬/끔]** (x 168, y 26, 60×24, 기본 켬, 바로 저장, `ui.st_direct_enabled`, 사용자 2026-12-28)
  - 끔: 상태·메뉴 줄·자동 화면의 직결 줄이 회색 "꺼짐". 자동이면 허브만 쓰고, 직결 방식이면 아무 데도 안 보냄
  - 연결된 채 끄면 "보내기는 바로 멈췄습니다 / 서버 연결은 재부팅 뒤 끊깁니다"
- 직결 상태 화면: 상태 상자, 등록·시각·Wi-Fi, 할 일 두 줄. 시각이 모자라면 (모름·추정) [시각 설정], 저장·취소하면 이 화면으로. 토큰·페어링·재생성 없음, 등록 비밀 값도 안 보임
- 자동에서 허브를 쓰는 중 (고장이 아니므로 회색): 등록돼 있으면 "준비됨", 아니면 "등록 필요", 직결을 쓰다 허브로 돌아왔으면 "멈춤"
- 오류·메모리 적음: 할 일 둘째 줄에 다음 시도까지 남은 시간. 다시 시도하지 않는 오류(앱에서 삭제, 시작 실패)는 "기기를 재부팅해 보세요"
- 상태바: 직결을 쓰는 동안 (직결 방식이면 늘) 집 대신 구름. 초록 = 연결됨, 회색 + 빨간 빗금 = 켬인데 연결 안 됨, 회색 = 직결 끔 또는 Wi-Fi 끔. 누르면 그 방식의 화면
- 상태 `lib/st_mode/st_mode.h` (로직), 화면 판정·문구 `lib/ui/st_view.h`

<table><tr><td align="center"><img src="docs/ui/st_dev.png" width="240" alt="개발자 메뉴"><br><sub>개발자 메뉴</sub></td><td align="center"><img src="docs/ui/st_mode.png" width="240" alt="연결 방식"><br><sub>연결 방식</sub></td><td align="center"><img src="docs/ui/st_token.png" width="240" alt="API 토큰"><br><sub>API 토큰</sub></td></tr><tr><td align="center"><img src="docs/ui/st_menu_auto.png" width="240" alt="메뉴: 자동, 허브 사용 중"><br><sub>메뉴: 자동, 허브 사용 중</sub></td><td align="center"><img src="docs/ui/st_menu_auto_direct.png" width="240" alt="메뉴: 자동, 직결 사용 중"><br><sub>메뉴: 자동, 직결 사용 중</sub></td><td align="center"><img src="docs/ui/st_menu_direct.png" width="240" alt="메뉴: 직결"><br><sub>메뉴: 직결</sub></td></tr><tr><td align="center"><img src="docs/ui/st_auto.png" width="240" alt="자동: 허브 연결 화면"><br><sub>자동: 허브 연결 화면</sub></td><td align="center"><img src="docs/ui/st_direct.png" width="240" alt="직결 연결됨"><br><sub>직결 연결됨</sub></td><td align="center"><img src="docs/ui/st_direct_enroll.png" width="240" alt="직결 등록 필요"><br><sub>직결 등록 필요</sub></td></tr><tr><td align="center"><img src="docs/ui/st_direct_time.png" width="240" alt="직결 시각 필요"><br><sub>직결 시각 필요</sub></td><td align="center"><img src="docs/ui/st_main_direct.png" width="240" alt="상태바 구름 아이콘"><br><sub>상태바 구름 아이콘</sub></td></tr><tr><td align="center"><img src="docs/ui/st_direct_off.png" width="240" alt="직결 끔"><br><sub>직결 끔</sub></td><td align="center"><img src="docs/ui/st_main_direct_off.png" width="240" alt="직결 끔: 회색 구름"><br><sub>직결 끔: 회색 구름</sub></td></tr></table>

**원격 제어** (0.4.2, 사용자 2026-12-27 "'원격 제어' (허용/금지) 메뉴를 만들어서 이후에 원격제어가 런타임에서 막는 기능도 추가해줘", 기기 확인 전)
- [금지] [허용]: 누르면 바로 저장. 기본 금지 (시험 펌웨어 `env:esp32_ota_remote`만 허용). 누른 적이 없으면 저장값은 "안 정함"이라 펌웨어의 기본값을 따름, 한 번 누르면 누른 대로. 금지로 바꾸면 진행 중인 원격 동작도 바로 끝남
- 메뉴 오른쪽: "금지" 회색 / "허용" 파랑 / 동작이 있으면 "제어 중" 초록
- 안내: 토큰을 아는 기기가 센서와 화면을 잠시 멈추거나 켤 수 있음, CO2 보정·초기화는 원격으로 못 함
- 지금 동작: 이름과 남은 시간 ("2분 5초"), 동작마다 한 줄. SEN68·SCD41·SHT45 멈춤, 화면 켬/끔, 밝기 바꿈, Wi-Fi 멈춤. 없으면 "없음"
  - 팬 청소·가열·자가 진단처럼 한 번 하는 동작은 여기 안 나오고 센서 기능 화면에 보임
- 점검 기록에 시작과 끝이 남음 (분류 기기): "원격: SEN68 멈춤 시작", "… 끝 (시간)", "… 끝 (해제)"
- [지금 멈추기]: 동작이 있을 때만. 모두 평소로, 허용은 그대로
- 원격으로 멈춘 센서: 갱신 신호는 회색 ('일부러 멈춤'), 센서 값 머리줄은 "원격 멈춤" (회색). 붉은 X·!·오류 글자 없음, I2C 상태/설정에도 오류 종류 없음

<table><tr><td align="center"><img src="docs/ui/menu_remote_deny.png" width="240" alt="메뉴 금지"><br><sub>메뉴: 금지</sub></td><td align="center"><img src="docs/ui/menu_remote_allow.png" width="240" alt="메뉴 허용"><br><sub>메뉴: 허용</sub></td><td align="center"><img src="docs/ui/menu_remote_active.png" width="240" alt="메뉴 제어 중"><br><sub>메뉴: 제어 중</sub></td></tr><tr><td align="center"><img src="docs/ui/remote_deny.png" width="240" alt="원격 제어 금지"><br><sub>금지</sub></td><td align="center"><img src="docs/ui/remote_allow.png" width="240" alt="원격 제어 허용"><br><sub>허용</sub></td><td align="center"><img src="docs/ui/remote_active.png" width="240" alt="원격 제어 중"><br><sub>제어 중</sub></td></tr></table>

**화면 칩** (0.4.2, 사용자 2026-12-27, 기기 확인 전)
- 칩 자동·ILI9341·ST7789, 색 반전 자동·끔·켬. 오른쪽 위에 지금 쓰는 칩
- 고르기만 해서는 저장 안 됨. [재부팅해서 적용] 2초 누름에서만. 바꾼 것이 없으면 버튼 대신 "바꾼 것 없음"
- 빌드가 칩·색 반전을 정한 펌웨어 (`env:esp32_st7789*`)는 버튼 대신 "빌드에서 고정"
- 재부팅 뒤 "이 화면이 잘 보이나요?": 빨강·초록·파랑 네모, [유지], 남은 초. 30초 안에 안 누르면 이전 설정으로 되돌리고 재부팅
  - 이 화면에는 뒤로가 없고 화면 꺼짐·메인 복귀도 안 함

<table><tr><td align="center"><img src="docs/ui/tuning.png" width="240" alt="측정 설정"><br><sub>측정 설정</sub></td><td align="center"><img src="docs/ui/tuning_end.png" width="240" alt="측정 설정 (끝까지 끌었을 때)"><br><sub>끝까지 끌었을 때</sub></td></tr><tr><td align="center"><img src="docs/ui/panel_chip.png" width="240" alt="화면 칩"><br><sub>화면 칩</sub></td><td align="center"><img src="docs/ui/panel_confirm.png" width="240" alt="재부팅 뒤 확인"><br><sub>재부팅 뒤 확인</sub></td></tr></table>

**보정** (0.4.2, 사용자 2026-12-27 "전압 보정과 센서 별 오프셋 보정 기능도 추가해줄래?", "전압 보정은 오프셋을 추가하는 형식으로", 기기 확인 전)
- 보정 값 = 센서 값 + 오프셋. 기본은 모두 0. 표는 `lib/ui/offset_items.h`

| 분류 | 줄 | 한 칸 | 범위 |
|---|---|---|---|
| 전압 | 전체 5V, 센서 3.3V | 1mV (길게 10mV) | ±500mV |
| SHT45 · SEN68 · SCD41 | 온도 | 0.1°C | ±10°C |
| SHT45 · SEN68 · SCD41 | 습도 | 0.5%RH | ±20%RH |
| SEN68 | PM (PM1·2.5·4·10 공통) | 1ug/m³ | ±50 |
| SEN68 | HCHO | 1ppb | ±100 |
| SCD41 | CO2 | 10ppm | ±500 |
| ZE07-CO | CO | 0.1ppm | ±10 |

- 목록: 메뉴와 같은 머리줄·줄, 442px라 끌어서 스크롤. 오른쪽에 오프셋, 0이 아니면 파랑
- 편집: 위에 "센서 값 → 보정 값", 가운데 −/+와 오프셋. 누르는 대로 보정 값이 바로 바뀜. 누르고 있으면 반복, 15번 넘으면 10칸씩
  - 전압은 1mV 변화가 보이게 소수 셋째 자리까지
  - 센서 값이 없으면 둘 다 "--", 오프셋은 고칠 수 있음. '센서 값 무시'인 전압도 여기서는 값이 보임
  - [저장]에서만 적용 (경고 기준 편집과 같음). [0으로]도 [저장]해야 적용. [< 취소]·화면 꺼짐·메인 복귀는 버림
- 안내: PM "위 값은 PM2.5", CO2 "센서 자체 보정(FRC)은 따로", CO "경고는 보정 전 값도 함께 봄"
- VOC·NOx 지수는 오프셋 없음

<table><tr><td align="center"><img src="docs/ui/menu_offsets.png" width="240" alt="메뉴의 보정 줄"><br><sub>메뉴의 보정 줄</sub></td><td align="center"><img src="docs/ui/offsets.png" width="240" alt="보정 목록"><br><sub>보정 목록</sub></td><td align="center"><img src="docs/ui/offset_edit_volt.png" width="240" alt="전압 편집"><br><sub>전압 편집</sub></td></tr><tr><td align="center"><img src="docs/ui/offset_edit_temp.png" width="240" alt="센서 편집 (SEN68 온도)"><br><sub>센서 편집 (SEN68 온도)</sub></td><td align="center"><img src="docs/ui/offset_edit_co2.png" width="240" alt="CO2 편집"><br><sub>CO2 편집</sub></td><td align="center"><img src="docs/ui/offset_edit_co.png" width="240" alt="CO 편집"><br><sub>CO 편집</sub></td></tr></table>

**센서 값 무시** (0.4.1, 사용자 2026-12-27 "개발자 메뉴에 센서 값 무시 기능을 만들어줄래?", 기기 확인 전)
- 줄 여섯: 전압 (전체 5V, 센서 3.3V) · 센서 (SEN68, SCD41, SHT45, ZE07-CO). 메뉴와 같은 머리줄·줄, 오른쪽 "사용" 초록 / "무시" 회색
- 한 번 누르면 바로 바뀌고 저장 (재부팅·OTA 뒤 유지). 기본 = 전압 둘 무시, 센서 넷 사용. 공장 초기화도 기본
- 전압 핀은 늘 읽음 (빌드 하나). 분압기를 달면 여기서 '사용'으로 바꿈. 바꾼 때부터 최저·최고를 새로 잼

| 자리 | 무시한 항목 |
|---|---|
| 메인·그래프 | 값 "--", 점 회색 (붉은 X·! 없음), 예열·학습·경고 없음, 그래프 기록은 빈칸 |
| 상태바·기기 정보 | 전압 "--" |
| 센서 값 | raw·값 "--", 센서 머리줄 오른쪽 "무시" (전압은 값 자리에) |
| I2C 상태/설정 | 스캔 결과 (응답·시리얼)는 그대로, 점만 회색, 오류 종류 안 보임 |
| 대표 온습도 | 자동이면 그 센서를 건너뜀, 고정한 센서가 무시면 "--" (없음·오류와 같은 규칙) |
| API·웹 화면 | 값과 `status.<센서>`는 null, `ignored` 배열에 이름. 웹 화면 센서 표 "무시" 회색 |
| 허브 알림 | `sensor_error`·`sensor_ok` 안 보냄 |

- 그대로인 것: 센서 읽기, 통신 점검, 점검 기록, `/api/info` `sensors`·`link`, 센서 기능·CO2 보정·팬 청소

<table><tr><td align="center"><img src="docs/ui/ignore.png" width="240" alt="센서 값 무시 (기본)"><br><sub>센서 값 무시 (기본)</sub></td><td align="center"><img src="docs/ui/main_ignore.png" width="240" alt="메인: SCD41·ZE07 무시"><br><sub>메인: SCD41·ZE07 무시</sub></td></tr><tr><td align="center"><img src="docs/ui/sensors_ignore.png" width="240" alt="센서 값: SCD41·ZE07·전압 무시"><br><sub>센서 값: SCD41·ZE07·전압 무시</sub></td><td align="center"><img src="docs/ui/info_voltage.png" width="240" alt="기기 정보: 전압 둘 사용"><br><sub>기기 정보: 전압 둘 사용</sub></td></tr></table>

**센서 기능** (REQ-UI-67, DEC-UI-55, 센서 동작 REQ-SEN-18~20, 0.4.1, 사용자 2026-12-25, 기기 확인 전)
- 개발자 메뉴 '센서'의 "센서 기능" → 센서별 목록 7줄 → 하위 화면. 뒤로는 목록으로 (이름은 "기능", "센서 기능"은 제목과 겹침)
- 응답 없는 센서의 줄: 흐리게 + "응답 없음", 누름 무시. 자기 동작이 진행 중인 줄은 열림

| 줄 | 화면 | 누름 |
|---|---|---|
| SEN68 팬 청소 | 자동 주기 −/+ (끔, 1~30일), 마지막 청소 시각, 팬 상태 | [지금 청소] 2초 |
| SEN68 센서 재부팅 | VOC 학습이 처음부터 다시 시작 | [재부팅] 2초 |
| SHT45 가열 건조 | 1초 가열, 5분 동안 SHT45 값 안 씀, 온습도 안내, 남은 시간 | [가열 건조] 2초 |
| SCD41 자가 진단 | 약 10초, 결과 정상/이상 (센서가 준 값) | [자가 진단] 2초 |
| SCD41 측정 간격 | 30초 (기본) / 5초 | 탭, 바로 저장 |
| SCD41 CO2 자동 보정 | 켬 (기본) / 끔 | 탭, 바로 저장 |
| SCD41 공장 초기화 | 빨간 안내, 빨간 버튼 | [초기화] 2초 |

- 2초 버튼은 재부팅 화면과 같은 자리·부품. 동작이 진행 중이거나 실행할 수 없으면 흐리고 막힘
- 버튼 아래: 진행 중 (파랑) · 성공/정상 (초록) · 실패/이상 (빨강), 그 아래 막힌 까닭
- 진행 중에는 메인 복귀 시간을 세지 않고, 끝난 때부터 다시 셈
- 가열 건조의 온습도 안내: SHT45를 '없음'으로 놓은 `bridge::pickTemperature` 결과로 정함 (`ui::heatDryNote`)

<table><tr><td align="center"><img src="docs/ui/fn_list.png" width="240" alt="센서 기능 목록"><br><sub>센서 기능 목록</sub></td><td align="center"><img src="docs/ui/fn_fan.png" width="240" alt="팬 청소"><br><sub>팬 청소</sub></td><td align="center"><img src="docs/ui/fn_reset.png" width="240" alt="센서 재부팅"><br><sub>센서 재부팅</sub></td><td align="center"><img src="docs/ui/fn_heat.png" width="240" alt="가열 건조"><br><sub>가열 건조</sub></td></tr></table>

<table><tr><td align="center"><img src="docs/ui/fn_test.png" width="240" alt="자가 진단"><br><sub>자가 진단</sub></td><td align="center"><img src="docs/ui/fn_interval.png" width="240" alt="측정 간격"><br><sub>측정 간격</sub></td><td align="center"><img src="docs/ui/fn_asc.png" width="240" alt="CO2 자동 보정"><br><sub>CO2 자동 보정</sub></td><td align="center"><img src="docs/ui/fn_factory.png" width="240" alt="공장 초기화"><br><sub>공장 초기화</sub></td></tr></table>

<table><tr><td align="center"><img src="docs/ui/fn_list_missing.png" width="240" alt="SCD41 응답 없음"><br><sub>SCD41 응답 없음</sub></td><td align="center"><img src="docs/ui/fn_fan_running.png" width="240" alt="청소 중"><br><sub>청소 중</sub></td><td align="center"><img src="docs/ui/fn_heat_hold.png" width="240" alt="가열 뒤 남은 시간"><br><sub>가열 뒤 남은 시간</sub></td><td align="center"><img src="docs/ui/fn_heat_none.png" width="240" alt="가용센서 없음"><br><sub>가용센서 없음</sub></td><td align="center"><img src="docs/ui/fn_test_bad.png" width="240" alt="진단 결과 이상"><br><sub>진단 결과 이상</sub></td></tr></table>

**시각 설정** (사용자 2026-12-26, 0.4.1, 기기 확인 전)
- 연·월·일·시·분 다섯 줄 [-] 값 [+]. 길게 누르면 반복, 오래 누르면 분만 10칸씩
- 처음 값: 지금 시각 → 모르면 마지막으로 저장된 시각 → 그것도 없으면 2026-01-01 00:00. 현지 시각 (`tz_offset_min`)으로 보임
- 일·시·분은 달력대로 넘어감 (12-31 23:59 다음은 1-1 00:00). 연·월을 바꿔 그 달에 없는 날이면 말일로 (1-31 → 2-28, 윤년 2-29). 2025~2099년
- [저장]을 눌러야 시계가 바뀜 (초는 0). [취소]·뒤로·화면 꺼짐·메인 복귀는 그대로 둠
- 아래 한 줄: "지금은 허브 시각 (허브가 우선)" · "지금은 직접 맞춘 시각" · "지금 시각 모름"·"추정 (꺼져 있던 시간만큼 늦음)" (주황). 허브가 시각을 주면 허브 시각으로 다시 맞춤

**추정 시각** (사용자 2026-12-26, 0.4.1, 기기 확인 전)[^time-est]
- 시각을 알면 (허브·화면·추정) 10분마다 NVS `aqclock/last`에 마지막 시각을 덮어씀. 시각을 맞춘 직후와 메뉴 재부팅·OTA·포털 저장 재시작 직전에도. 점검 기록이 꺼져 있어도
- 전원을 껐다 켜서 시계가 없으면 그 값으로 시작 = **추정** (꺼져 있던 시간만큼 늦음). 빌드 날짜 앞이면 안 씀, 공장 초기화 때 지움
  - 소프트 재시작(재부팅·OTA·워치독)은 시계가 살아 있어 복원 안 함. 추정이었으면 추정 그대로 (RTC 메모리)
  - 허브·화면 시각이 오면 차이와 상관없이 (5초 규칙 없이) 바로 맞춤 → 확정
- 보임: 메인 상태바 시계 흐리게 (모를 때 색), 메뉴 '시각 설정' 오른쪽 "~26.12.25/09:53:20" 더 흐리게, 시각 설정 아랫줄 "추정 (꺼져 있던 시간만큼 늦음)", 기기 정보 시각 "~09:53 (UTC+9)" 흐리게 + 오른쪽 끝 작게 "추정" (값 칸 158px라 긴 안내 대신)
- API: `time_synced`는 확정만 (false면 허브 드라이버가 구독으로 시각을 다시 줌), `time_estimated` 더함 (`/api/status`·`/api/info`). `/api/info` `epoch`는 추정이어도 넣음 (드라이버는 epoch를 안 읽음)
- 점검 기록: '시각 맞춤' arg 2 = "추정 시각으로 시작". 다음 허브·화면 맞춤 줄까지의 epoch는 추정, 그 줄의 (epoch − 전 epoch)만큼 늦음 → `tools/soak_log.py pull`이 구간·늦은 초 표시
- 그래프 기록에는 추정 시각을 넘기지 않음 (시각 모름 = 부팅 경계 한 칸). 허브 시각으로 몇 시간 앞으로 건너뛰어도 빈 칸이 끼지 않음. 팬 세정 일시도 확정 시각에서만

<table><tr><td align="center"><img src="docs/ui/time_est_main.png" width="240" alt="메인: 시계 흐리게"><br><sub>메인</sub></td><td align="center"><img src="docs/ui/time_est_menu.png" width="240" alt="메뉴: ~26.12.25/09:53:20"><br><sub>메뉴</sub></td><td align="center"><img src="docs/ui/time_est_clock.png" width="240" alt="시각 설정: 추정 안내"><br><sub>시각 설정</sub></td><td align="center"><img src="docs/ui/time_est_info.png" width="240" alt="기기 정보: ~09:53 추정"><br><sub>기기 정보</sub></td></tr></table>

**점검 기록** (사용자 2026-12-26, 0.4.1, 기기 확인 전)
- 상태, 시작 시각, 기록 시간, 건수, 용량 %. 저장 공간을 못 쓰면 상태가 "저장 불가" (빨강)
- 안 되는 버튼은 보이지 않음

| 상태 | 색 | 버튼 |
|---|---|---|
| 꺼짐 | 회색 | [시작] · [기록 보기] · [모두 삭제 (2초)] |
| 기록 중 | 초록 | [중지] · [종료] · [기록 보기] |
| 중지됨 | 파랑 | [재시작] · [종료] · [기록 보기] |

- [시작]은 새 회차, [중지]·[재시작]은 같은 회차 안에서 멈췄다 이어 감. 앞 회차 기록은 남음. 상태는 전원을 껐다 켜도 이어짐
- [모두 삭제]는 꺼짐에서 기록이 있을 때만, 2초 누름 (REQ-SYS-05), 모든 회차
- 시각을 모르면 "시각 설정 필요" 한 줄. 그래도 시작할 수 있고 시작 시각은 "모름"

**기록 보기** (점검 기록 › [기록 보기])
- 종류 하나 선택: 전체 / 센서 통신 / I2C 선 / 기기. 정렬: 최신순 (기본) / 오래된순. 순서는 기록 번호 기준이라 시각을 나중에 맞춰도 맞음
- 한 건 두 줄: 시각 (모르면 "부팅 57 +01:02:03")과 묶인 횟수 ×N, 아래에 내용. 회차가 바뀌는 곳에 파란 선과 "3회차"
- 끌어 스크롤, [↑][↓] 한 쪽 (6건)씩. 길게 누르면 반복, 오래 누르면 10쪽씩
- 들어올 때의 기록으로 고정해 보는 동안 자리가 튀지 않음. 다시 들어오거나 종류·정렬을 누르면 맨 위부터 새로 읽음
- 맞는 기록이 없으면 "해당 기록 없음"
- 화면은 24건씩만 받아 둠 (`ui::LogRowsRequest` → `ui::LogRows`, 문구는 `lib/ui/log_view`)

<table><tr><td align="center"><img src="docs/ui/clock.png" width="240" alt="시각 설정"><br><sub>시각 설정</sub></td><td align="center"><img src="docs/ui/clock_unknown.png" width="240" alt="시각 설정 (시각 모름)"><br><sub>시각 설정 (시각 모름)</sub></td><td align="center"><img src="docs/ui/menu_end_time_unknown.png" width="240" alt="메뉴 끝 (시각 모름)"><br><sub>메뉴 끝 (시각 모름)</sub></td></tr></table>

<table><tr><td align="center"><img src="docs/ui/log_off.png" width="240" alt="점검 기록 꺼짐"><br><sub>점검 기록 꺼짐</sub></td><td align="center"><img src="docs/ui/log_running.png" width="240" alt="점검 기록 중"><br><sub>점검 기록 중</sub></td><td align="center"><img src="docs/ui/log_paused.png" width="240" alt="점검 기록 중지됨"><br><sub>점검 기록 중지됨</sub></td><td align="center"><img src="docs/ui/log_running_time_unknown.png" width="240" alt="기록 중 (시각 모름)"><br><sub>기록 중 (시각 모름)</sub></td></tr></table>

<table><tr><td align="center"><img src="docs/ui/logview_all_newest.png" width="240" alt="기록 보기 전체·최신순"><br><sub>기록 보기 전체·최신순</sub></td><td align="center"><img src="docs/ui/logview_all_oldest.png" width="240" alt="전체·오래된순"><br><sub>전체·오래된순</sub></td><td align="center"><img src="docs/ui/logview_i2c_only.png" width="240" alt="I2C 선만"><br><sub>I2C 선만</sub></td><td align="center"><img src="docs/ui/logview_none.png" width="240" alt="해당 기록 없음"><br><sub>해당 기록 없음</sub></td><td align="center"><img src="docs/ui/logview_time_unknown.png" width="240" alt="시각 모름"><br><sub>시각 모름</sub></td></tr></table>

**재부팅** (REQ-UI-64, DEC-UI-53, 0.4.0-dev 2b979c2, 기기 확인 전)
- 개발자 메뉴 '기타' 맨 끝 "재부팅" → 확인 화면 "기기를 다시 켤까요? / 설정·기록은 그대로 / 약 10초 뒤 다시 켜짐"
- [재부팅 (2초)] 파랑. 탭으로는 안 됨 (REQ-SYS-05와 같은 2초 누름). 기기 정보 안 [공장 초기화] (빨강)와 화면·색을 떼어 둠
- 누르면 "재부팅 중..." → 설정 저장 (NVS) → 다시 시작. OTA 받는 중이면 막음
- 그래프 기록은 구간마다 이미 저장됨. 1분 점의 안 찬 묶음 (최대 10분)은 OTA·재시작 때처럼 빠짐
- API 재부팅 명령은 없음

<table><tr><td align="center"><img src="docs/ui/reboot.png" width="240" alt="재부팅 확인 화면"><br><sub>재부팅 확인</sub></td></tr></table>

### 3.4 경고 기준 (REQ-UI-10~14)

항목별 경고·위험 기준 표와 편집. 기본값은 §4.2.

<table><tr><td align="center"><img src="docs/ui/thresholds.png" width="240" alt="표"><br><sub>표</sub></td></tr></table>

**표** (DEC-UI-38)
- 4열: 항목 · 단위 · 경고 · 위험. 머리줄 y 22~42 (글자 14), 줄 43부터 25px × 10줄 (글자 14)
- 열 위치: 항목 x 6·단위 x 48 왼쪽 맞춤, 경고 x 124·위험 x 200 가운데 맞춤 (값 열 76px)
- 경고 값 주황, 위험 값 빨강, 단위 회색 (14, 작게 줄이지 않음). 범위 조건은 "아래~위"
- 기본값과 다르게 바꾼 값(조건 포함) 뒤에 `*`[^changed-mark]
- 맨 아래 안내 12: "* 바꾼 값 · 줄을 눌러 편집 (조건도)"
- 조건 열 없음: 조건(초과·미만·범위)과 근거 기관은 편집 화면에서 보임[^thr-table]

**편집**

<table><tr><td align="center"><img src="docs/ui/threshold_edit.png" width="240" alt="편집 (온도, 경고 위 값 선택)"><br><sub>편집 (온도, 경고 위 값 선택)</sub></td><td align="center"><img src="docs/ui/co2_confirm.png" width="240" alt="되돌릴 수 없는 동작: [실행] 2초"><br><sub>되돌릴 수 없는 동작: [실행] 2초</sub></td></tr></table>

- 조건이 초과·미만이면 경고·위험 값이 하나씩, 범위 내·외면 아래~위 두 개씩
- 저장할 때 검사: 위험이 경고보다 느슨하면 저장 안 함

| 조건 | 저장 가능 |
|---|---|
| 초과 | 위험 ≥ 경고 |
| 미만 | 위험 ≤ 경고 |
| 범위 외 | 위험 범위가 경고 범위를 감쌈 |
| 범위 내 | 위험 범위가 경고 범위 안 |

- 값을 바꾸면 근거 줄은 "바꿈 · 기본 1000 초과"로
- [기본값으로]는 이 항목만 공식 기본값으로 되돌림
- 글자: 조건 버튼 14, 근거 기관 줄 14 (회색, "바꿈 · 기본 …", 넘치면 "…"), 선택 안내 14

### 3.5 센서 값 확인 (REQ-UI-23·24)

센서별 raw 정수와 변환 값을 나란히 보여 주는 점검 화면.

<table><tr><td align="center"><img src="docs/ui/sensors.png" width="240" alt="센서 값 (스크롤, 머리줄 고정)"><br><sub>센서 값 (스크롤, 머리줄 고정)</sub></td><td align="center"><img src="docs/ui/sensors_scrolled.png" width="240" alt="맨 아래 (ZE07·전압)"><br><sub>맨 아래 (ZE07·전압)</sub></td></tr></table>

| 센서 | 보여 주는 값 |
|---|---|
| SEN68 | PM1·2.5·4·10, VOC, **VOC 기준선** (2026-12-25, 이름 2026-12-26), NOx, HCHO, 온도, 습도, 상태 (값 "오류 없음"/"확인 필요", raw 열에 레지스터 16진) |
| SCD41 | CO2, 온도, 습도, 변종 |
| SHT45 | 온도, 습도 |
| ZE07-CO | 프레임 High·Low → ppm (예열 중·오류는 센서 머리줄 상태로, 따로 줄 없음) |
| 전압 ADC | mV → V (5V·센서 3.3V) |

- raw = 센서가 보낸 정수 그대로, 값 = 변환 결과, 단위는 따로 열
- 열 (사용자 2026-12-05): raw 오른쪽 끝 x 124, 값 숫자 오른쪽 끝 x 186 (소수점 자리 맞춤), 단위 왼쪽 x 192 회색, 머리줄 "raw"·"값"·"단위". 글자 값(변종·상태)은 오른쪽 끝 x 234
- 글자: 모두 14, 굵게 없음. 센서 머리줄(22px)의 센서 이름은 흰 알약 반전, 줄 21px. 긴 값은 "…"로 자름
- 위아래로 끌어 스크롤 (손가락을 따라감)
- 지금 보이는 센서의 머리줄은 위에 붙고, 다음 센서 머리줄이 올라오면 밀려 올라감 (겹치지 않음)
- 전압 줄 이름은 "전체 5V"·"센서 3.3V" (핀 표시 뺌, 2026-12-05), raw = 핀 mV 숫자만 (머리줄 "전압 (raw = 핀 mV)")
- **VOC 기준선** (옛 이름 "VOC 평균", 2026-12-26 사용자 "VOC 기준선으로 바꿔줘") (REQ-UI-65, 0.4.0-dev a01bbf7, 기기 확인 전): VOC 다음 줄
  - raw 열 = 지금 원시값 (비교용), 값 = 원시값 이동평균 (정수), 단위 "원시" (ppb·µg/m³ 안 씀)
  - 아래 흐린 안내 줄 "낮을수록 VOC 많음"
  - 알고리즘 상태를 못 읽었거나 3분 넘게 갱신이 없으면 "--". 색·경고 없음
  - 기준선은 센서가 학습한 "평소 수준" (단순 이동평균·농도 아님). SEN68 VOC 알고리즘 상태 (`0x6181`)에서 꺼낸 **추정** 해석 (DES-SEN-05)
- **값 갱신 점** (REQ-UI-66, DEC-UI-54, 44fa969): 센서 머리줄 이름 알약 앞 지름 9 (알약 x 4 → 16). 전압은 점 없음
  - 방금 새 값 0.3초 초록 점 · 기다림 어두운 회색 점 (0.4.1, 사용자 2026-12-25)[^beat-x]
  - **파란 테두리 원** (속이 빔, 2px): 예열 중, 켠 뒤 10초까지의 첫 값 기다림 ('준비 중'). 새 값을 읽은 순간 0.3초 밝은 파랑 (강조 파랑), 평소 어두운 파랑 — 사라지지 않음
  - **붉은 X** = 없음 (부팅 뒤 한 번도 응답 없음이 정해짐)
  - **붉은 !** = 오류 (통신 실패·SEN68 상태 비트·ZE07 끊김), 또는 정상·예열인데 주기 × 3 (최소 5초) 넘게 새 값 없음 (값 멈춤, SHT45·SCD41 주기는 측정 설정 값)
  - 회색 점 (예열·오류보다 먼저): 일부러 멈춤 — SEN68 팬 청소·재부팅, SHT45 가열·가열 뒤 5분, SCD41 측정 루프 밖 (자가 진단·공장 초기화·FRC·간격 바꿈). 멈춤이 끝난 뒤부터 주기 × 3을 다시 셈
  - X·!는 점과 같은 자리·같은 칸 (지름 9 → 9×9), 위험색. X 대각선 두 줄 2px, ! 2px 막대 + 한 칸 띄고 2×2 점
  - 오류 종류: 머리줄 오른쪽 "오류" 자리에 고정 문구 (`ui::faultText`, I2C 스캔과 같은 함수), 정상이 되면 사라짐. 여럿이면 하나
    - 통신: 응답 없음 (NACK) · CRC 오류 · 시간 초과 (데이터가 제때 안 나옴) — 오류로 넘어가게 한 **마지막 실패** (`DriverBase::errorCause`, 횟수 비교로 추측 안 함)
    - SEN68 상태 비트 (값은 유지): 팬 오류 (4) > PM 오류 (11) > 가스 오류 (7) > HCHO 오류 (10) > 온습도 오류 (6) > 팬 속도 이상 (21) > 상태 오류
    - ZE07: 신호 없음 (바이트 안 옴, 머리줄 알약은 "ZE07-CO · UART1"로 줄임 — ~~UART1 9600~~) · 수신 오류 (바이트는 오는데 맞는 프레임 없음)
    - 정상·예열인데 멈춤: 값 멈춤
  - 예열 중에도 읽기가 되면 깜빡임. 스크롤 밖·붙은 머리줄에 덮인 점은 안 그림
- 예열 (REQ-SEN-17, DEC-SEN-10): 값·단위 자리에 "예열 0:12" (파랑, 오른쪽 끝 x 234), raw는 그대로. 머리줄 상태 "예열 중"도 파랑 (경고색 아님). 학습 중 VOC·NOx 값은 회색

<table><tr><td align="center"><img src="docs/ui/sensors_warmup.png" width="240" alt="예열 중 센서 값"><br><sub>예열 중 센서 값</sub></td><td align="center"><img src="docs/ui/sensors_beat.png" width="240" alt="값 갱신 신호 (방금 새 값·SCD41 없음 X·기다림·ZE07 값 멈춤 !)"><br><sub>값 갱신 신호</sub></td></tr><tr><td align="center"><img src="docs/ui/sensors_fault.png" width="240" alt="오류 종류: SEN68 팬 오류"><br><sub>오류 종류 (SEN68 팬 오류)</sub></td><td align="center"><img src="docs/ui/sensors_fault2.png" width="240" alt="오류 종류: SCD41 시간 초과·SHT45 응답 없음·ZE07 수신 오류"><br><sub>오류 종류 (시간 초과·응답 없음·수신 오류)</sub></td></tr></table>

**전압 그래프** (0.4.1, 사용자 2026-12-27 "전압 그래프도 보여주게만들 수 있어?", 기기 확인 전)
- 맨 끝 전압 두 줄 (오른쪽 ">")을 누르면 열림. [뒤로] = 센서 값의 보던 자리
- 모양·조작은 그래프 (§3.2)와 같음: 가로로 끌면 시간 이동, 위아래로 밀면 5V ↔ 3.3V
- 선 = 평균, 옅은 띠 = 0.1초 표본의 최저~최고
- 단위 줄 오른쪽 숫자 (12): "지금" = 마지막 1초 평균, "최저"·"최고" = 보이는 구간. 값이 없으면 "--"

| 기간 | 눈금 간격 | 해상도 (RAM만, 재부팅하면 빔) |
|---|---|---|
| 1분 | 10초 ("-10", 맨 왼쪽 "초") | 1초 × 60점 (160초 보관) |
| 10분 | 2분 (글자는 4분마다) | 10초 × 60점 (12분 30초 보관) |
| 1시간 | 15분 | 1분 × 60점 (75분 보관) |

- 세로축: 데이터에만 맞추고 최소 폭 0.1V, 눈금 0.02~1V, 소수 2자리 → 수십 mV 변화가 보임
- 경고 기준선: 5V 하한 / 3.3V 하한·상한 (측정 설정 값, 기본 4.60V / 3.20·3.40V, 3.3V 선은 0.4.2부터). 주황 점선, 범위 밖이면 축 끝에 "4.60↓"
- '센서 값 무시'여도 값·선이 보임: 제목 "전체 5V · 무시", 경고 색만 없음
- 분압기가 없으면 "--". 떠 있는 핀 값이 우연히 유효 범위 (5V 2.5~6.5V, 3.3V 1.5~4.5V)에 들면 그 값이 보임
- 같은 1초 점을 `GET /api/voltage?since=N`으로 읽음 (토큰 없음, 읽기 전용)
- 0.1초 표본 그대로는 `GET /api/voltage?raw=N` (최근 65초, 잰 간격 `gap` 포함, 20초에 한 번 이어 읽기, 0.4.1)

<table><tr><td align="center"><img src="docs/ui/volt.png" width="240" alt="전체 5V 1분 (무시 상태)"><br><sub>전체 5V 1분 (무시 상태)</sub></td><td align="center"><img src="docs/ui/volt_10m.png" width="240" alt="전체 5V 10분"><br><sub>전체 5V 10분</sub></td><td align="center"><img src="docs/ui/volt_33.png" width="240" alt="센서 3.3V 1분 (사용)"><br><sub>센서 3.3V 1분 (사용)</sub></td></tr></table>

### 3.6 Wi-Fi 연결 (REQ-NET-01~05)

연결 상태 화면과 설정 모드(AP)로 공유기를 고르는 순서.

<table><tr><td align="center"><img src="docs/ui/wifi.png" width="240" alt="연결 상태"><br><sub>연결 상태</sub></td><td align="center"><img src="docs/ui/wifi_ap.png" width="240" alt="설정 모드 (AP)"><br><sub>설정 모드 (AP)</sub></td><td align="center"><img src="docs/ui/wifi_off.png" width="240" alt="Wi-Fi 끔"><br><sub>Wi-Fi 끔</sub></td><td align="center"><img src="docs/ui/wifi_down.png" width="240" alt="켜짐 / 연결 안 됨"><br><sub>켜짐 / 연결 안 됨</sub></td></tr></table>

1. 저장된 Wi-Fi가 없거나 [설정 모드]를 2초 누르면 AP `AQMON-xxxx`(MAC 끝 4자리)를 엶
   - AP는 WPA2, 비밀번호는 설정 모드를 열 때마다 새로 만든 무작위 숫자 8자리 (DEC-SEC-01)
   - 화면에 AP 이름·**비밀번호**·주소 표시
2. 폰으로 접속하면 설정 페이지가 자동으로 뜸 (안 뜨면 `http://192.168.4.1`)
3. 공유기 고르고 비밀번호 입력 → 저장 → 재시작해 연결. 2.4GHz만
4. 새 설정을 저장하기 전까지 기존 설정 유지. 10분 동안 접속이 없으면 설정 모드를 닫음
5. API 토큰은 최초 설정 때 생성, Wi-Fi만 바꿀 때는 유지 (DEC-SEC-03)[^token-keep]
6. 연결 상태 화면
   - 맨 위 줄 "Wi-Fi" + **[켬/끔]** (x 168, y 26, 60×24, REQ-NET-18, DEC-UI-50, 0.4.0-dev): 탭하면 바뀌고 저장. 끔이면 IP "--", [다시 연결] 흐리고 안 됨, [설정 모드]는 그대로 (그동안만 AP)
   - 상태·SSID·IP·신호·**MAC** (y 62부터 20px 간격, REQ-UI-43)[^mac]. 상태 줄이 버튼과 다른 줄이라 겹치지 않음 (5d3938e)[^wifi-row-old]
   - 상태 문구 (`ui::wifiStatusText`, "끊김"은 안 씀, 2026-12-25 다섯 상태 REQ-UI-62)[^wifi-text-old]

     | 경우 | 문구 | 색 |
     |---|---|---|
     | 끔 | 꺼짐 | 회색 |
     | 켬, 아직 연결 안 됨 (20초까지) | 켜짐 | 파랑 |
     | 켬, 공유기 설정 없음 | 켜짐 / 설정 필요 | 빨강 |
     | 켬, 연결 안 됨 | 켜짐 / 연결 안 됨 | 빨강 |
     | 켬, 연결됨 | 켜짐 / 연결됨 | 초록 |

   - 메뉴 "Wi-Fi 연결" 줄 오른쪽 짧은 문구 (`ui::linkStatusShort`): 꺼짐 · 켜짐 · 설정 필요 · 연결 안 됨 · 연결됨 (§3.3 표)
   - 긴 SSID는 값 칸(172px, 약 24자)에 맞게 잘라 끝에 "…"
   - 설정 모드 안내 상자 (y 154~214), "2초 누르기" (y 234). 설정 모드(AP) 화면에는 [켬/끔] 없음
   - [다시 연결]·[설정 모드] 2초 (y 262)

### 3.7 OTA 안내 상자 (REQ-UI-55)

OTA로 펌웨어를 받는 동안 지금 화면 위에 뜨는 상자 (fw 0.3.4, 백로그 B10, DEC-UI-48).

<table><tr><td align="center"><img src="docs/ui/ota_box.png" width="240" alt="OTA 진행"><br><sub>진행</sub></td><td align="center"><img src="docs/ui/ota_box_fail.png" width="240" alt="OTA 실패"><br><sub>실패</sub></td></tr></table>

- 자리: x 12~228, y 104~216. LCD에 바로 그림 (OTA 동안 loop가 멈춤)
- 시작: 파랑 테두리, "펌웨어 업데이트 중" (16) · "OTA 수신 중" (회색 14) · "전원을 끄지 마세요" (주황 14) + 진행 막대 (x 24~180) · % (오른쪽)
- 진행: 10% 단위가 바뀔 때만 막대·%를 다시 그림
- 완료: 초록 테두리 "업데이트 완료" · "재부팅 중..." 100%
- 실패: 빨강 "업데이트 실패" · 오류 번호·이름 ("오류 3 · 수신") · "지금 펌웨어 그대로 동작" · "곧 원래 화면으로" → 1.5초 뒤 원래 화면
- 화면이 꺼져 있으면 켜고 밝기 최대. 인증 실패(틀린 토큰)는 상자 없음
- 새 펌웨어의 상자는 그 펌웨어가 받는 쪽인 다음 OTA부터 보임

---

## 4. 경고·위험 기준

값을 정상·경고·위험으로 나누는 조건 4종과 항목별 기본값·근거 기관.

### 4.1 조건 (REQ-UI-07·08)

| 조건 | 경고/위험 판정 | 값 개수 | 쓰는 곳 |
|---|---|---|---|
| 초과 | 값 > 기준 | 1 | 농도 (공식 기준이 "○○ 이하"로 정해진 것) |
| 미만 | 값 < 기준 | 1 | 지금 기본값에는 없음 (예: 낮을수록 나쁜 값) |
| 범위 내 | 아래 ≤ 값 ≤ 위 | 2 | 지금 기본값에는 없음 |
| 범위 외 | 값 < 아래 또는 값 > 위 | 2 | 온도·습도 (공식 기준이 "○~○ 유지") |

- 판정 순서: 위험 → 경고 → 정상
- 공식 기준이 "35 이하"면 기준 값 35 + 초과 → 36부터 경고 (근거 기준의 판정과 같아짐)
- 히스테리시스 2% (DEC-UI-21): 경고·위험에서 돌아올 때는 기준 값의 2%만큼 안쪽까지 들어와야 함 → 경계에서 색이 깜빡이지 않음
  - 예: CO2 1000 → 980 아래, 온도 상한 28 → 27.44 아래, 하한 18 → 18.36 위
  - 실측 후 항목별로 조정 가능
- VOC·NOx 단계 말 (REQ-UI-63, DEC-UI-52): 따로 기준 없이 이 등급 (히스테리시스 포함) 그대로 → 숫자 색과 늘 같음
  - 정상 "평소 수준" (짧게 "평소") · 경고 "평소보다 높음" ("높음") · 위험 "매우 높음 · 환기" ("매우 높음")
  - 기본값 기준 경계: VOC 150/151·250/251, NOx 20/21·150/151 (경고 기준을 바꾸면 말도 따라 바뀜)
  - 농도 (TVOC·NO2)로 바꿔 보이지 않음 (DEC-UI-52). 센서 값 화면에는 넣지 않음 (표가 14 글자로 꽉 참)

### 4.2 기본값과 근거 기관 (REQ-UI-09·12)

근거 기관 순서 (DEC-UI-09): **1순위 환경부**[^moe] → **2순위 WHO** → 다른 공식 기관 → 그래도 없으면 **제안값**으로 표시.

| 항목 | 단위 | 경고 | 위험 | 조건 | 경고 근거 | 위험 근거 |
|---|---|---|---|---|---|---|
| 온도 | °C | 18~28 | 16~32 | 범위 외 | 교육부 · 학교보건법 시행규칙 (실내 18~28°C), 하한 18은 WHO 주거 건강 지침과 같음 | 공식 기준 없음 (제안) |
| 습도 | %RH | 30~70 | 20~80 | 범위 외 | 하한 30: 교육부 · 학교보건법 시행규칙. 상한 70: 사용자 결정 (교육부 80보다 엄격, DEC-UI-12) | 상한 80: 교육부 · 학교보건법 시행규칙 상한. 하한 20: 공식 기준 없음 (제안) |
| PM1 | µg/m³ | 50 | 75 | 초과 | 공식 기준 없음 → 환경부 PM2.5 기준 준용 | 〃 |
| PM2.5 | µg/m³ | 50 | 75 | 초과 | 환경부 · 실내공기질 관리법 유지기준 (50 이하) | 환경부 · 대기질 예보 '매우나쁨' (76 이상) |
| PM10 | µg/m³ | 100 | 150 | 초과 | 환경부 · 실내공기질 관리법 유지기준 (100 이하) | 환경부 · 대기질 예보 '매우나쁨' (151 이상) |
| NOx 지수 | 지수 | 20 | 150 | 초과 | 제조사 Sensirion 안내 (공기청정기 작동 예시 20) | 공식 기준 없음 (제안) |
| CO2 | ppm | 1000 | 2000 | 초과 | 환경부 · 실내공기질 관리법 유지기준 (1000 이하) | 독일 연방환경청(UBA) · 위생상 수용 불가 (2000 초과, DEC-UI-11) |
| CO | ppm | 10 | 25 | 초과 | 환경부 · 실내공기질 관리법 유지기준 (10 이하) | 환경부 · 실내공기질 유지기준 실내주차장 (25 이하), 대기환경기준 1시간 평균과 같음 |
| VOC 지수 | 지수 | 150 | 250 | 초과 | 공식 기준 없음 (제안, Sensirion: 100 = 24시간 평균) | 〃 |
| HCHO | ppb | 81 | 171 | 초과 | 환경부 · 실내공기질 유지기준 100µg/m³ (WHO 30분 기준과 같음) | 환경부 · 신축 공동주택 권고기준 210µg/m³ |

- HCHO 환산: 25°C, 1기압에서 1 ppb = 1.23 µg/m³
- 기준은 `lib/ui`의 표 하나로 두고 메인 글자색·그래프 기준선이 같이 씀
- NVS 저장, `/api/settings`의 `thresholds`로 읽고 쓰기 (🔒)
- Edge 드라이버는 기준 알림을 하지 않음. 알림은 SmartThings 앱 자동화로 (DEC-ST-04)

**근거 기관별 정리**

| 기관 | 덮는 값 |
|---|---|
| 환경부 | PM2.5·PM10 경고·위험, CO2 경고, CO 경고·위험, HCHO 경고·위험 (9개 값) |
| 교육부 | 온도·습도 경고[^moe-edu] |
| 기타 | CO2 위험 (독일 연방환경청), NOx 경고 (Sensirion), 습도 경고 상한 70 (사용자 결정) |
| 제안 (공식 기준 없음) | PM1, VOC, NOx 위험, 온도 위험, 습도 위험 하한 |

**참고: 기본값으로 쓰지 않은 공식 값**
- 환경부 실내공기질 유지기준
  - 어린이집·의료기관 등 PM2.5 35, PM10 75 (일반 시설 50·100은 경고로 씀)
  - 기계환기 시설 CO2 1500ppm
- 환경부 대기환경기준 CO 8시간 평균 9ppm (실외 기준, DEC-UI-20)
- 환경부 대기질 예보 '나쁨': PM2.5 36 이상, PM10 81 이상 (실외 기준, DEC-UI-19)
- 질병관리청 한파 건강수칙: 겨울 실내 18~20°C, 습도 40~50% (2차 보도로만 확인)
- WHO 2021 대기질 지침: PM2.5 24시간 15, PM10 24시간 45 (경고로 쓰면 거의 항상 주황)

---

## 5. 터치 조작 (REQ-UI-27~32·38·39)

입력은 저항막 터치(XPT2046)만. 제스처 판별은 `firmware/lib/touch`.

**제스처**

| 제스처 | 판정 |
|---|---|
| 누름 인정 | 30ms 이어짐 |
| 뗌 인정 | 60ms 동안 안 눌림 |
| 흔들림 무시 | 20px 안 |
| 탭 | — |
| 좌우 스와이프 | 가로 50px 이상, 세로의 1.5배 넘게 (메인 '선택' 구성 = 쪽 넘기기 REQ-UI-54, 그래프는 끌기) |
| 위아래 스와이프 | 세로 50px 이상, 가로의 1.5배 넘게 (그래프만, 스크롤 화면은 끌기로) |
| 위아래 끌기 | 스크롤 |
| 길게 누름 | 2초, 떼기 전에 실행 |
| 반복 | 0.5초 뒤 0.12초마다, 15번 넘으면 10칸씩 |

**규칙**
- 화면이 꺼져 있으면 첫 터치는 화면만 켬 (손을 뗄 때까지 메뉴에 전달 안 함)
- 터치할 때마다 화면 유지 타이머 연장
- 되돌리기 어려운 동작은 버튼을 2초 누르고 있어야 실행, 누르는 동안 진행 막대. 탭으로는 실행 안 됨[^hold2s]
- 화면이 꺼지면 메인으로 돌아가고 편집 중이던 값은 버림
- 메인 밖 화면에서 터치 없이 복귀 시간 (기본 30초)이 지나도 같음 (REQ-UI-53, 상시 켜기여도)

### 화면 켜기·밝기

- 켤 때 번쩍임 없음 (REQ-UI-68, DEC-UI-56, 0.4.1 fc4ac99, 기기 확인 전): 새 화면을 보낸 뒤 120ms 기다렸다 120ms에 걸쳐 밝게. 끌 때는 백라이트 먼저 끔
- 기본: 화면 유지 시간 (기본 30초) 뒤 꺼짐 (백라이트 0 + 패널 sleep). 상시 켜기 옵션
- 밝기: 메뉴 › 화면의 고정값 (조도 센서 없음, 2026-12-02 제외)
- 백라이트를 GPIO 32 PWM으로 못 하면 밝기 조절·끄기 불가, 패널 sleep만 (DES-HW-05)[^bl]
- **취침 모드** (REQ-UI-38·39, DEC-UI-25)
  - 메뉴 › 화면에서 켜고 시간대(시작·끝, 10분 단위, 자정 넘김)를 정함
  - 취침 시간대에는 취침 밝기(5~100%, 기본 10%)로 켜짐
  - 상시 켜기여도 유지 시간 뒤 꺼짐
  - 시각: 허브 시각(UTC) + 시간대 (기본 UTC+9, `/api/settings`). 허브 시각 전에는 적용 안 함
- 조도 기반 밝기 곡선은 폐기 (DEC-UI-25)

---

## 6. 그래프 기록 (REQ-DATA-01~05·09)

10분은 RAM만, 1시간·24시간은 LittleFS에도 저장 (DEC-DATA-02). 30일은 fw 0.3.2에서 삭제, 옛 `/h30.bin`은 부팅 때 지움 (DEC-DATA-06). 시간 기준은 허브 시각.

- 보관 (DEC-DATA-05·06·07, fw 0.3.3): 10분 그래프 60분, 1시간 6시간, 24시간 24시간 → 864점 (0.3.2는 24시간 3일 1,152점, 0.3.1은 30일 30일 포함 1,332점, 0.3.0까지 30분·4시간 1,032점, DEC-UI-40)
- 크기: 점 버퍼 51,840 B (uint16 양자화, 0.3.2 69,120 B), 단마다 따로 IRAM 먼저 → 일반 RAM (fw 0.3.2, DEC-SYS-03). 본 보드 PSRAM 없음 (DEC-HW-14). 부팅 로그 `[hist] 기록 OK: 점 버퍼 IRAM … B + DRAM … B`[^hist-ram]
- 1시간·24시간 기록은 LittleFS에 저장
  - 10분 구간이 끝날 때마다 한 줄 추가 (`/h24.bin`)
  - 1분 점은 10개씩 묶어 10분 점과 같은 때 한 번에 추가 (`/h1.bin`, 1,320바이트). 정전 때 마지막 10분 안의 1분 점은 잃음
  - 한 줄 132바이트 = 머리 8 + float 30개 + CRC32, 파일 열기 하루 약 290번 (1분 묶음 144 + 10분 144)[^hist-wear]
  - 줄 수가 보관분(1시간 360·24시간 144)의 2배를 넘으면 마지막 보관분만 남겨 다시 씀. 형식이 같아 옛 파일도 그대로 읽음
  - 파티션은 `partitions_aq_4mb.csv`의 spiffs 영역 (384KB, LittleFS로 포맷, DEC-NET-07)[^hist-part]
- **시간 기준 (DEC-NET-02, 허브 시각)**
  - 구간은 가동시간(millis)으로 끊고, 각 줄에 허브에게서 받은 시각(UTC epoch, 모르면 0)을 적음
  - 다시 읽을 때 두 줄의 시각 차이만큼 빈 점을 넣어 꺼져 있던 시간을 비워 둠 (최대 보관분까지)
  - 시각을 모르면 부팅 경계에 빈 점 하나만 넣고 이어 붙임
- 10분 기록은 RAM만 (재부팅하면 비어 있음). 재부팅하면 진행 중이던 1분 묶음·10분 구간 값은 버림
- 구현: `firmware/lib/history` (native test_history), `src/storage/storage.cpp` (LittleFS)

---

## 7. 결정 사항

[docs/spec/decisions.md](docs/spec/decisions.md)로 옮김 (2026-12-03). 미결정 사항 없음.

| 분야 | 결정 ID |
|---|---|
| 화면 | DEC-UI-01~56 |
| 입력 장치 | DEC-HW-01 |
| Wi-Fi | DEC-NET-01 |
| 기록 | DEC-DATA-02 (옛 DEC-DATA-01) |
| 전압 | DEC-PWR-01 |
| 설정 모드 AP | DEC-SEC-01 |
| 시간 기준 | DEC-NET-02 |

- 옛 D-01~D-28·D-Q1~Q8의 새 ID는 [id-map.md](docs/spec/id-map.md) §2

---

## 8. 구현 현황 (2026-12-25, fw 0.4.1)

펌웨어 `firmware/`. 화면 좌표·색·글꼴은 시뮬레이터 `docs/ui/simulator.html`과 같게 맞춤.

- 검증: `pio test -e native` 391개 (lib마다 `test/test_<모듈>`) + `pio test -e render` 5개 통과 (c41a114)[^impl-tests]
- 빌드: `env:esp32` 성공, bin 1,247,840B = 앱 칸 68.0% (7c9bf72, [측정](docs/measurements/2026-12-04-firmware-size.md))[^impl-build]
- 실물: NodeMCU-32S에서 화면·터치·Wi-Fi·허브 연동 확인, 남은 항목은 [traceability.md](docs/spec/traceability.md)·[releases.md](docs/releases.md)[^impl-device]

### 8.1 모듈

| 모듈 | 하는 일 | 요구사항 | 테스트 |
|---|---|---|---|
| `lib/touch/touch_gesture` | 탭, 좌우·위아래 스와이프(50px), 위아래 끌기, 반복(0.5초 뒤 0.12초마다), 2초 누름. 누름 30ms·뗌 60ms 디바운스 | §5 | test_touch |
| `lib/ui/touch_layout.h` | 버튼·타일·줄·기간 버튼·기준 표·편집 상자의 터치 영역 (시뮬레이터 좌표) | §3 | test_menu |
| `lib/ui/menu` | 페이지 상태 머신 (메인·그래프(기간)·메뉴·센서 값·I2C 스캔·Wi-Fi(설정 모드)·경고 기준 표·편집·화면·취침 모드·CO2 보정·확인·고도·토큰·터치 보정·기기 정보·글자 크기 보기·시각 설정·점검 기록·기록 보기), 설정값 범위, 동작 요청 | REQ-UI-10~35 | test_menu |
| `lib/ui/sensor_functions` | 센서 기능 목록·막힘 판정·진행과 결과 문구·가열 건조 온습도 안내 (0.4.1) | §3.3 | test_menu, test_bridge |
| `lib/ui/log_view` | 기록 보기 쪽 요청·답 형식, 시각·내용 우리말 문구 (0.4.1) | §3.3 | test_ui, test_menu |
| `lib/ui/clock_edit` | 시각 설정 날짜 계산: 월말·윤년 넘김, 현지 ↔ UTC (0.4.1) | §3.3 | test_ui |
| `lib/ui/alert` | §4.2 기본 기준·근거 기관, 조건 4종, 히스테리시스 2%, 기준 검사(§3.4 저장 규칙), 조건 바꿀 때 값 옮기기, 항목별 한 칸·허용 범위 | REQ-UI-05~09·13·14, DEC-UI-21 | test_ui, test_menu |
| `lib/history` | 3단: 10초/1분/10분 점의 평균·최소·최대 (한 화면 60·60·144점, 보관 360·360·144점), 플래시 줄 형식(CRC), 시각 차이로 빈 구간 | REQ-UI-16·17, REQ-DATA-01~04, DEC-NET-02 | test_history |
| `lib/settings` | 설정 한 덩어리 TLV 직렬화(버전·CRC, 모르는 태그 건너뜀), 필드별 범위 검사, 쓰기 지연(3초 조용 + 최소 30초 간격, 토큰·허브 주소는 바로) | REQ-DATA-05·06 | test_settings |
| `lib/power_monitor` | 전압 1초 평균 × 분압비 × 보정 배율, 유효 범위 밖이면 NAN, 최저·최고, 경고 | REQ-PWR-04~07 | test_power |
| `lib/api` | HTTP API 경로·토큰(상수 시간 비교)·JSON(ArduinoJson 7.4.3)·설정 검사(하나라도 틀리면 안 바꿈)·FRC 202 | REQ-NET-08~12, REQ-SEC-01 | test_api |
| `lib/net_logic` | 설정 모드 AP 열기·10분 뒤 닫기, AP 비밀번호(숫자 8자리, 편향 없음)·Wi-Fi QR 문자열·1분 표시 타이머(DEC-SEC-01), 장비 ID(DEC-NET-04), 재연결 간격 10→120초, 이벤트 푸시 1회 재시도, 토큰 생성, 리셋 이유 이름, 포털 페이지(HTML 이스케이프) | REQ-NET-01~07·13, REQ-SEC-02 | test_net |
| `lib/bridge` | 드라이버 `sensors::Readings` → `ui::Snapshot` (값·상태·raw) | REQ-UI-23, REQ-SEN-14 | test_bridge |
| `src/display/` | 메인·상태바, 그래프(기간 버튼, 최소~최대 띠 + 평균선), 기준 표·편집, I2C 스캔, 센서 값 raw 열(머리줄 고정), Wi-Fi·설정 모드 안내, 화면·취침 모드, 터치 보정 안내, 기기 정보(리셋 이유·시각·팬 세정·공장 초기화) | §3 | 빌드만 |
| `lib/secure_store` | 비밀값 암호화 층: 형식(머리·nonce·태그), 저장마다 새 nonce, 변조·다른 키면 열기 실패. AEAD·키 공급원·난수는 주입 | REQ-SEC-05~07 | test_secure_store |
| `src/storage/` | NVS 설정(`secure_store` + AES-256-GCM(mbedtls), 키는 공장 MAC에서 유도, DEC-SEC-02)·부팅 기록·터치 보정, LittleFS 그래프 기록 | REQ-DATA-03·06, REQ-SEC-05 | 빌드만 |
| `src/power/voltage` | `analogReadMilliVolts` 16회 평균 (ADC1, 11dB), 늘 읽음 (`AQ_HAS_VSENSE` 기본 1), 안 쓰면 '센서 값 무시'로 가림 | REQ-PWR-04 | 빌드만 |
| `src/net/net` | Wi-Fi STA·AP(캡티브 포털), mDNS `aqmon-xxxx` `_aqmon._tcp` TXT `id`(DEC-NET-04), WebServer → `api::Service`, 이벤트 푸시(HTTPClient), 허브 시각 맞춤(settimeofday), ArduinoOTA(비밀번호 = API 토큰) | REQ-NET-01·07·13·14·16, REQ-SEC-04 | 빌드만 |
| `src/main.cpp` | SensorHub 연결(고도·오프셋 적용, 상태 변화 → 푸시), 설정 적용·저장, 1초 기록·판정, 메뉴 동작, BOOT 2초 = 터치 보정, 워치독(loop 5초), 시리얼 전압 보정 | 전체 | 빌드만 |

### 8.2 화면별

| 화면 | 된 것 | 남은 것 (실물) |
|---|---|---|
| 메인 | 구성 전체(2열 5행)/선택(온도·습도 + 고른 4줄, 알약 이름, REQ-UI-41), 경고·위험 글자색 (사용자 기준), 상태바 (Wi-Fi·허브 아이콘 → Wi-Fi·허브 연결 화면, 시계 → 메뉴, 5V), 이름·단위 왼쪽·값 오른쪽 | 글자 겹침·색 확인 |
| 그래프 | 10분/1시간/24시간, 단위·시간 눈금, 최소~최대 띠, 평균선, 눈금, 기준선, 좌우 = 시간 이동·위아래 = 항목 | 띠 색 대비, 위아래 스와이프가 저항막에서 잘 잡히는지 |
| 메뉴 | 일반 9줄 + 개발자 8줄 모두 동작, 제목 탭으로 전환, 끌어 스크롤 (위치 유지) | 저항막에서 스크롤·누름 구분 |
| 센서 값 | raw / 값 두 열, 머리줄 고정, 스크롤 | raw 순서 실물 확인 (SEN68 9워드) |
| I2C 상태/설정 (옛 I2C ID 스캔) | 0x44·0x62·0x6B 응답·식별, 예상 밖 주소, 복구 횟수, SDA·SCL 선 상태, 통신 속도 25·50·100 kHz | |
| 경고 기준 | 표 (항목·단위·경고·위험 4열 14px, 기본값과 다르면 `*`), 편집(조건 4종, −/+, 기본값으로, 저장 검사, 근거 기관) | |
| Wi-Fi | 연결 상태·SSID·IP·신호·MAC, [켬/끔] (0.4.0-dev), [다시 연결], [설정 모드] 2초 → AP 이름·비밀번호·QR(1분 표시, 탭하면 다시 1분)·주소·남은 시간, [설정 모드 끝내기] | 폰 캡티브 포털 실제 동작 |
| 화면 | 상시 켜기, 밝기(백라이트 고정이면 숨김), 유지 시간, 취침 모드(켜기·시작·끝·취침 밝기), 메인 화면 구성(전체/선택, 4줄 항목), NVS 저장 | 백라이트 전류 실측 후 `AQ_BACKLIGHT_PWM` 결정 |
| CO2 보정 | 확인 화면 [실행] 2초 → 드라이버 FRC (결과는 시리얼·`/api/info`) | 실외 420ppm으로 실제 FRC |
| 설치 고도 | 저장 → NVS + SCD41 적용 | |
| 온습도 출처 | 자동/SHT45/SEN68/SCD41, 정확도, NVS 저장 | SHT45 뺐다 꽂기 |
| 허브 연결 (옛 API 토큰) | 허브 연결 [켬/끔] (0.4.0-dev), 상태 다섯 가지 (9f49a7f), 표시, [허브 연결] 2초 → 2분 창·남은 시간·"허브에 연결됨" (`/api/pair`), [재생성] 2초 → 생성·NVS 저장·OTA 비밀번호 갱신·창 닫음 | 허브 연결 실물 확인 |
| 터치 보정 | [시작] → 4점 보정 → NVS | |
| 기기 정보 | 전압(무시 중이면 "--"), 리셋 이유, 시각(현지), 팬 세정, [공장 초기화] 2초 | 분압기 달고 '사용'으로 바꾼 뒤 멀티미터 보정 (`v5 4.98`) |
| 전압 그래프 | 전압 줄 → 1분/10분/1시간, 4.60V 선, 5V ↔ 3.3V, `GET /api/voltage` | 수십 mV 변화가 보이는지, 떠 있는 핀의 값, 끌기 |
| 측정 설정 | 간격·전압 경고 기준, 바로 적용 → NVS | 간격마다 전압 그래프가 달라지는지, 재부팅 뒤 유지 |
| 원격 제어 | [금지]·[허용], 동작 줄, [지금 멈추기] | 금지면 거절되는지, 멈춘 센서가 회색인지, 시간이 지나면 평소로 돌아오는지 |
| 화면 칩 | [재부팅해서 적용] → [유지] 또는 30초 뒤 되돌림 | 일부러 틀린 칩으로 바꿔 되돌아오는지 |
| 보정 | 열두 줄 오프셋, [저장] → NVS·적용 | 멀티미터 값과 맞춘 뒤 전압, 재부팅 뒤 유지 |
| 센서 값 무시 | 여섯 줄 사용/무시, NVS 저장, 값·경고·기록·API에서 뺌 | 재부팅 뒤 유지, 무시한 센서의 회색 점, 전압 '사용' |
| 시각 설정 | −/+, [저장]에서만 적용 | 허브 시각과 우선순위, 전원 껐다 켠 뒤 처음 값 |
| 점검 기록 | 상태 셋·버튼·[모두 삭제] 2초 | 실제 기록·삭제, 전원 껐다 켠 뒤 이어짐 |
| 기록 보기 | 종류·정렬·스크롤·회차 경계 | 기록이 많을 때 끄는 동안 끊김 |
| 글자 크기 보기 | 크기별 쓰임새·예시, 끌어 스크롤 | 실물 글자 모양·숫자 24pt 줄 넘침 |

### 8.3 실물에서 볼 것
- 터치 보정: 메뉴 › 터치 보정 또는 BOOT 2초. 보정 없으면 터치 위치가 어긋남
- 글자 크기·겹침 (특히 메인 18pt 값과 이름·단위, 기준 목록 "18~28* / 16~32", 기기 정보 리셋·팬 세정 줄 길이), 색 반전 여부
- 스와이프·끌기·2초 누름이 저항막에서 잘 구분되는지 (잡음 많으면 `touch_gesture` 임계값 조정)
- 설정 모드: 폰에서 `AQMON-xxxx` 접속 → 설정 페이지 자동으로 뜨는지, 저장 후 재시작·연결
- 재부팅 후 24시간 그래프가 이어지는지 (허브가 시각을 준 상태 / 주기 전 상태 둘 다)

---

## 각주

[^id-range]: 옛 범위: REQ-UI-01~39, DEC-UI-01~27 (2026-12-03). REQ-UI-90~97은 폐기 ID.
[^font-sizes]: 2026-12-05 전 규칙 (DEC-UI-36): 12·14·16 + 굵게 12·14, 12는 메뉴 안 머리줄·raw·안내에도 씀. 그 전: efontKR 10/12/14/16. 10은 그래프 눈금·기준 표·센서 값·I2C·기기 정보·Wi-Fi 안내에 썼음. 바꾼 뒤 펌웨어 앱 약 1% 줄어듦.
[^menu-old]: 옛 메뉴: 분류 없이 10줄이 한 화면 (REQ-UI-94). 분류 머리줄을 넣고 줄을 24px로 줄여 한 화면에 넣는 안은 온습도 출처가 더해져 스크롤로 바꿈.
[^thr-table]: 바뀐 이력: 5열 표 (조건 열 포함, 글자 10~12, REQ-UI-95) → 한 줄 목록 (DEC-UI-37, 2026-12-05) → 4열 표 14px (DEC-UI-38, 2026-12-05 사용자 "표 형식이 보기 좋은데"). 5열을 14px로 넣으면 값 칸이 약 42px라 범위 값 "4950~5000*"(70px)가 넘쳐 조건 열을 뺌.
[^changed-mark]: `src/display/screen_settings.cpp`가 `*`를 붙임. efontKR에 `•`가 없음 (§2). 옛 문구: 점(•).
[^spec]: 2026-12-03 식별자 체계 변경.
[^i2c-line]: 정상 = 외부 풀업 있음 (초록), 끊김 = 선이 떠 있음 (경고색), GND = 풀업에도 LOW, 납땜 브리지·GND 닿음 (빨강). 시리얼 `[i2c] 선: …`. 분류 `lib/sensors/bus.h` `classifyLine`. 손납땜 브리지로 SDA가 LOW에 붙어 버스 전체가 끊겼는데 본 펌웨어로는 원인이 안 보여서 더함 (33ce4c5·9f043e7).
[^beat-x]: 사용자 2026-12-25 "센서 연결이 안되서 못 띄우고 있는 값은 heartbeat 에 O 가 아니라 붉은 X 표로 바꾸자" (PM 전달). ~~한 번도 못 읽음 흐린 테두리 원~~, ~~읽다가 끊김 빨간 점~~ → 둘 다 붉은 X 하나로 (PM 판단: 빨간 표시는 X 하나만). 온습도는 실제 출처 센서를 따름 (SHT45가 없어도 SEN68 값을 보여 주면 X 아님). 이어서 "예열중이면 … 테두리만 파란 원으로 깜빡이게", "오류 이면 붉은 느낌표 ! 으로 해줄 수 있어? 어떤 오류인지 확인할 수 있게" → ~~예열 회색 점~~ → 파란 테두리, ~~오류·끊김도 X~~ → X는 없음만, 오류·값 멈춤은 !
[^i2c-rows]: 사용자 2026-12-25 "'I2C ID 스캔' 메뉴에 버스 복구와 SDA/SCL 정상 값이 일부 겹치는데, 각각 다른 줄로 나눠줘. 줄바꿈해서. 그리고 둘은 좌측 정렬해줘." (PM 전달). 전에는 "버스 복구 123회" (약 100px)와 "SDA 끊김 · SCL 끊김" (약 133px, 오른쪽 끝 232)이 같은 줄에서 겹침. 시뮬레이터에는 선 상태 줄이 없어 안 보였음 (54595ca에서 기기와 같게). 옛 칸: y 64 + 50i·높이 46, 장치 줄 222, 예상 밖 242.
[^i2c-speed-menu]: 사용자 2026-12-26 "'I2C ID 스캔' 메뉴를 'I2C 상태/설정' 으로 바꾸고, I2C 통신 속도 설정을 추가해줄 수 있어?" (SW PM 전달). 전에는 빌드 옵션 `AQ_I2C_HZ`로만 정함 (docs/sensors.md).
[^time-est]: 사용자 2026-12-26 "전원 on/off 후에 연결 시에 시간 공급을 못 받을 수도 있으니, 마지막 시간을 저장해뒀다가 사용할래? 업데이트 받으면 다시 엎어씌우고." (SW PM 전달)
[^updated]: 2026-12-03까지 구현한 것: 그래프 10분/1시간/24시간/30일 4단 기록 (30일은 0.3.2에서 삭제)·LittleFS, 경고 기준 표·편집, I2C ID 스캔, 센서 raw 열, 전압 ADC, 설정 NVS 저장, Wi-Fi 설정 모드, 터치 보정 메뉴, 취침 모드, 공장 초기화, 팬 세정 기록 (native 테스트 통과, 빌드 성공).
[^subset]: 외국어·드문 한글 SSID 등.
[^glyphs]: 대신 단위 `ug/m³`, 바꾼 값 표시 `*`, 뒤로 `<`, 목록 끝 `>`, 빼기 `-`. `³ ° · ≡ ↑ ↓`는 있음.
[^sprite]: 2026-12-04 본 보드로 결정. 옛 S3는 PSRAM 16비트.
[^fonts-js]: `docs/ui/gen_fonts.py`가 LovyanGFX에서 뽑아 `fonts.js`로 저장.
[^font-compare]: 처음에는 PC 글꼴을 240×320에 그려 확대해 글자 가장자리가 흐렸음. 이전 방식 샘플은 `docs/ui/before_pc/` (`python docs/ui/render_ui_images.py --mode=pc`, 시뮬레이터 패널의 "이전 방식").
[^wifi-icon]: 연결되면 초록, 끊기면 회색 + 굵은 빨간 사선 (DEC-UI-30).
[^hub-icon]: 초록 = 마지막 `/api/status` 폴링이 (최근 폴링 간격 × 2)와 2분 중 긴 시간 안.
[^hub-gray-old]: 0.3.x까지 허브 아이콘 회색 = "허브가 안 가져감" (DEC-UI-28). 끄기 설정이 생겨 2026-12-07 B11에서 빨간 빗금으로 바꿈.
[^digits]: 4자리 "1240"이 약 105px.
[^pill]: PV28-CW처럼 이름이 잘 보이게.
[^danger-off]: 값이 낮을 때 축이 너무 넓어지지 않게.
[^hold-label]: 라벨은 "유지 (초)". [-] x 100과 겹치지 않게 짧게.
[^leave]: 화면이 꺼지면 메인으로 가므로 화면 꺼짐도 포함.
[^factory]: 설정·기준·토큰·Wi-Fi·구독·기록 삭제. 터치·전압 보정은 남김.
[^token-keep]: [재생성] 2초와 공장 초기화 때만 바뀜.
[^mac]: STA MAC `48:AF:F3:6F:F9:D0`.
[^wifi-row-old]: f73f3a6 (2026-12-07 첫 구현): [켬/끔]이 "상태" 줄 오른쪽, 상태·SSID·IP·신호·MAC y 38~126, 안내 상자 y 144~210, 끊김 문구 "끊김 · 재시도 중". 실물에서 상태 글자와 버튼이 겹쳐 5d3938e에서 줄을 나눔.
[^moe]: 국내 대기·실내공기질 최상위 기관. 10개 항목 중 5개 항목 9개 값을 덮음.
[^moe-edu]: 환경부·WHO에 온습도 범위 기준이 없음. WHO는 겨울 하한 18°C만.
[^hold2s]: CO2 보정 실행, Wi-Fi 설정 모드, API 토큰 재생성·허브 연결, 공장 초기화.
[^link-wait]: Wi-Fi 20초 = 재시도 10초 × 2, 허브 120초 = 허브 연결 판정 창 최소값 (`HubLink::kMinWindowMs`). 평소 재부팅 때 빨강이 잠깐 번쩍이지 않게. "켜짐" = 연결을 기다리는 중이라는 해석은 PM이 정하고 사용자에게 알림 (2026-12-25).
[^temp-src-dec]: 사용자 2026-12-25 "'온습도 출처' 메뉴에는 소숫점 두 자리까지 표시해줄래?". 드라이버가 raw에서 바꾼 값 그대로 (해상도 SHT45·SCD41 약 0.003°C, SEN68 0.005°C·0.01%RH). 메인·그래프·API 자릿수는 그대로.
[^hub-box-old]: 2026-12-07~24 (5d3938e): "허브 켜짐 / Wi-Fi 꺼짐"은 회색, "설정 필요"·"켜짐"(대기) 없음.
[^wifi-text-old]: 2026-12-07~24: 꺼짐 (흐림) · 켜짐 / 연결 안 됨 · 켜짐 / 연결됨 · ~~켜짐 / 설정 없음~~. 메뉴 짧은 문구 (`wifiStatusShort`)는 ~~꺼짐 · 연결 안 됨 · 연결됨 · 설정 없음~~.
[^bl]: 모듈 LED 전류가 큰 경우. 핀은 `firmware/include/pins_nodemcu32s.h` `PIN_TFT_BL`. 옛 값: GPIO 13 (2026-12-03 문서).
[^hist-ram]: `src/main.cpp`가 `ps_malloc` 실패 시 `malloc`으로 잡음 (PSRAM 있는 옛 S3는 PSRAM). 옛 값: 항목 10개 × (60 + 144 + 180)점 × 평균·최소·최대 float = 약 46KB → PSRAM (2026-12-03). float일 때 `sizeof` 54,856B.
[^hist-wear]: 2026-12-06 계산 (DEC-DATA-02): 하루 쓰는 양 약 0.3MB (1분 묶음 190KB + 10분 19KB + 정리 다시 쓰기 약 95KB). LittleFS는 덧붙일 때 마지막 4KB 블록과 메타데이터를 새로 써서 보수적으로 하루 약 2.4MB → 384KB(블록 96개)에 고르게 나누면 블록당 하루 약 6번 지움. 플래시 10만 번 → 40년 이상. 파일 최대 합: `/h1.bin` 63,360 + `/h24.bin` 114,048 + `/h30.bin` 47,520 + 정리 임시 57,024 B = 약 282KB (384KB 안). 30일 삭제·24시간 보관 뒤 (0.3.3) 최대 180,576 B (DEC-DATA-07)
[^hist-part]: 옛 값: `default_8MB.csv`의 spiffs 영역 약 1.5MB (옛 S3). 2026-12-04 OTA 켜기(4단계)로 영역이 옮겨져 첫 부팅 때 포맷 → 그래프 기록 지워짐.
[^impl-tests]: 옛 값: 201개 (2026-12-03), 254개 (2026-12-04 리팩토링 뒤).
[^impl-build]: 앱 칸 = OTA app0 1,835,008B. 옛 값: esp32s3 빌드 플래시 78.1%, tfttest·nodemcu·i2cscan 빌드 성공 (2026-12-03).
[^impl-device]: 2026-12-03 이후 NodeMCU-32S `env:esp32`에서 실물 확인 진행, 2026-12-04 이 보드가 본 보드 (DEC-HW-14).
[^layout-entry-old]: 2026-12-06 fw 0.2.1 (fc63aa7, 백로그 B6) 전: 화면 설정 안에 **메인 화면 구성** 줄 (y 198~234, REQ-UI-41)이 있어 거기서 들어갔고, 뒤로는 [< 화면].
[^label-old]: 0.3.0까지: 오른쪽 끝 "-60", 점 단위로 멈추면 "-6.2", 맨 왼쪽 단위 글자 "분".
[^info-old]: 0.3.0까지: 아래 줄 9개, 간격 18px.
[^period-old]: 0.3.1까지 [10분][1시간][24시간][30일] 4개 55px. 30일 눈금 10일 간격, 4시간 × 180점, 점 간격 1.1px, 보관 = 한 화면이라 시간 이동 없음.
[^ram-old]: 0.3.1~0.3.2: 여유 RAM "70KB (전체 290KB)" 한 줄 + 이름 "24시간"(켠 뒤) 값 "최소 48 · 최대 70KB" 한 줄 (가장 긴 값 약 150px < 값 칸 158px).
[^info-heap-old]: 0.3.1까지 ESP.getFreeHeap / getHeapSize (IRAM 32비트 전용 힙 포함, 칩 SRAM 520KB 중 힙 몫). 이 값은 malloc·Wi-Fi가 실제로 쓸 수 있는 것보다 커서 0.3.1 메모리 부족을 놓침.
