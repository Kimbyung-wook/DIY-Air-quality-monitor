# 옛 ID → 새 ID 대응표

- 2026-12-03 식별자 체계 변경 (DEC-SYS-01). 옛 ID는 `docs/requirements.md`(SYS·PWR·HW·NET·DATA-nn), `UI_DESIGN.md`(UI-nn, D-nn, D-Qn), 정제 초안(DEC-27·47·50~69), 질문(Q-nn)에서 왔다
- 새 문서: [requirements.md](requirements.md) · [design.md](design.md) · [decisions.md](decisions.md) · [traceability.md](traceability.md). 정제 과정은 [requirements-review.md](requirements-review.md)
- 코드 주석의 옛 ID는 펌웨어 통합 세션이 새 ID로 바꾼다 (Q-02 답). 아직 남은 주석은 이 표로 찾는다

## 1. 요구사항

| 기존 | 새 ID | 비고 |
|---|---|---|
| SYS-01 | REQ-SYS-01, REQ-SYS-02 | 측정 항목 / 실측 센서로 나눔 |
| SYS-02 | REQ-SYS-03 | |
| SYS-03 | REQ-SYS-04 | 시각은 허브에서 (DEC-NET-02) |
| SYS-04 | REQ-SYS-05 | |
| SYS-05 | REQ-SYS-06 | |
| PWR-01 | REQ-PWR-01, REQ-PWR-02 | 전원 종류 / 어댑터 용량 |
| PWR-02 | DES-PWR-01 | 시험 단계 급전 방법 → 설계 |
| PWR-03 | DES-PWR-02 (+ REQ-PWR-03) | LM1117은 방법. 요구는 "센서 전원 잡음" |
| PWR-04 | REQ-PWR-04, REQ-PWR-05, REQ-PWR-06, REQ-UI-01 | 측정 / 최저·최고 / 경고 / 표시 |
| PWR-90 (폐기) | REQ-PWR-90 (폐기 → REQ-PWR-01) | |
| HW-01 | REQ-HW-01 | |
| HW-02 | REQ-HW-02 | |
| HW-03 | DES-HW-01 (+ REQ-HW-03) | 케이스 초안 4는 설계 |
| HW-04 | DES-HW-02 (+ REQ-HW-06) | 180° 장착은 설계, 요구는 "화면 정방향" |
| HW-05 | REQ-HW-04 | |
| HW-06 | REQ-SEN-05, DES-SEN-02, DEC-SEN-03 | |
| HW-07 | REQ-SEN-13, REQ-SEN-15, DEC-SEN-07 | 제안(세정 안 함) → 자동 세정으로 결정 |
| HW-08 | REQ-SEN-08, REQ-SEN-09, REQ-SEN-10, DES-SEN-03 | |
| HW-09 | REQ-SEN-11, DES-SEN-04 | |
| HW-90 (폐기) | REQ-HW-90 (폐기 → REQ-HW-02) | |
| HW-91 (폐기) | REQ-HW-91 (폐기 → REQ-HW-02, REQ-UI-30) | |
| UI-01 | REQ-UI-01 | |
| UI-02 | REQ-UI-01 | UI-01과 합침 (상태바) |
| UI-03, UI-05, UI-06 | REQ-UI-02 | 격자와 배치 순서 하나로 |
| UI-04 (폐기) | REQ-UI-90 (폐기 → REQ-UI-03) | |
| UI-07 | REQ-UI-05 | |
| UI-08 | REQ-UI-09 | |
| UI-09 | REQ-UI-15 | |
| UI-10 | REQ-UI-16 | |
| UI-11 | REQ-UI-17 | |
| UI-12 | REQ-UI-18 | |
| UI-13 | REQ-UI-22, REQ-UI-25 | 메뉴 목록 / I2C 스캔 화면 |
| UI-14 | REQ-UI-23 | |
| UI-15 | REQ-UI-24 | |
| UI-16 | REQ-UI-27 | |
| UI-17 | REQ-UI-28 | |
| UI-18 | REQ-UI-03 | |
| UI-19 | REQ-UI-04 | |
| UI-20 | REQ-UI-10 | |
| UI-21, UI-23 | REQ-UI-19 | 기준선과 축 표시 하나로 |
| UI-22 | REQ-UI-12 | |
| UI-24 | REQ-UI-11 | |
| UI-25 | REQ-UI-08 | |
| UI-26 | REQ-UI-09 | UI-08과 합침 (기본값 근거) |
| UI-27 | REQ-UI-20 | |
| UI-28 (2026-12-03 추가) | REQ-UI-35 | 메뉴에서 터치 보정 |
| UI-29 (2026-12-03 추가) | REQ-UI-30 | 백라이트 고정이면 밝기 메뉴 숨김 |
| NET-01 | REQ-NET-01 | |
| NET-02 | REQ-NET-08~14, REQ-SEC-01 | API 목록 / 토큰 |
| NET-03 | REQ-SEC-05, REQ-SEC-06, REQ-SEC-07, DEC-SEC-02 | |
| NET-04 | REQ-NET-06, REQ-NET-07, REQ-ST-03, DEC-NET-04 | |
| NET-05 (2026-12-03 추가) | REQ-SYS-08, REQ-SYS-09 | 워치독 / 리셋 이유·횟수 기록 |
| DATA-01 | REQ-DATA-03 | |
| DATA-02 (폐기, NTP) | 폐기 → REQ-NET-16, DEC-NET-02 | |
| DATA-03 (2026-12-03 추가) | REQ-DATA-06 + DES (설정 저장 형식·쓰기 지연) | |

## 2. 결정 (옛 번호 → DEC-<영역>-nn)

UI_DESIGN의 미결정 D-Q1~Q7은 D-15·16·21~25로 이미 결정됐고, D-Q8은 D-20. 초안 문서·펌웨어 주석의 **"DEC-47"은 DEC-NET-02** (허브 시각).

| 옛 ID | 새 ID | 결정 요약 |
|---|---|---|
| D-01 | DEC-HW-01 | 입력은 터치만. 엔코더·PIR·조도 센서 제외 |
| D-02 | DEC-UI-01 | 메인 2열 5행, 배치는 UI_DESIGN §3.1 |
| D-03 | DEC-UI-02 | 값은 크게, 이름은 단위 위에 작게 (온도·습도 포함) |
| D-04 | DEC-UI-03 | PM4는 메인에 없음 (센서 값 화면에만) |
| D-05 | DEC-UI-04 | 경고 주황, 위험 빨강 글자색 (온도·습도 포함) |
| D-06 | DEC-UI-05 | 그래프 화면은 그래프만. 기준 값은 왼쪽 축에 색 글자 + 점선 |
| D-07 | DEC-UI-06 | 그래프 기간 1시간/24시간/30일, 평균선 + 최소~최대 띠 |
| D-08 | DEC-UI-07 | 기준 설정은 표(항목/단위/경고/위험/조건), 조건 초과·미만·범위 내·범위 외 |
| D-09 | DEC-UI-08 | 기준 기본값은 공식 자료, 근거 기관을 작게 표시 |
| D-10 | DEC-UI-09 | 근거 기관 순서: 1순위 환경부, 2순위 WHO |
| D-11 | DEC-NET-01 | Wi-Fi 설정은 폰으로 설정 모드 AP(캡티브 포털) 접속 |
| D-12 | DEC-DATA-01 | 24시간·30일 기록은 플래시(LittleFS `/h24.bin`·`/h30.bin`) 저장, 1시간은 RAM |
| D-13 | DEC-PWR-01 | 전압은 5V 레인 + 센서 3.3V 레일 둘 다 재고, 메인 상태바에는 5V만 |
| D-14 | DEC-UI-10 | 되돌리기 어려운 동작은 2초 누름 + 진행 막대 |
| D-15 (D-Q1) | DEC-UI-11 | CO2 위험 기준 2000ppm 초과 (독일 연방환경청) |
| D-16 (D-Q2) | DEC-UI-12 | 습도 경고 상한 70%, 위험 상한 80% |
| D-17 | DEC-UI-13 | 화면 그림은 픽셀 UI 시뮬레이터 PNG로 |
| D-18 | DEC-UI-14 | 시뮬레이터는 실물 펌웨어 글꼴 비트맵(efontKR·FreeSansBold)을 그대로 씀 |
| D-19 | DEC-UI-15 | efontKR에 없는 `µ • ‹ › −` 대신 `u * < > -` |
| D-20 | DEC-UI-16 | 메인 값 글꼴 FreeSansBold18pt7b |
| D-21 (D-Q3) | DEC-UI-17 | 온도·습도 경고 근거는 교육부 학교보건법 시행규칙 |
| D-22 (D-Q4) | DEC-UI-18 | 공식 기준 없는 칸(PM1, VOC, NOx 위험, 온도 위험, 습도 위험 하한)은 제안값으로 확정 |
| D-23 (D-Q5) | DEC-UI-19 | PM2.5·PM10 경고는 환경부 실내 유지기준, 위험은 예보 '매우나쁨' |
| D-24 (D-Q6) | DEC-UI-20 | CO 경고 10ppm, 위험 25ppm (환경부 실내 기준) |
| D-25 (D-Q7) | DEC-UI-21 | 경고·위험 복귀 히스테리시스 2% |
| D-26 | DEC-SEC-01 | 설정 모드 AP는 WPA2 + 열 때마다 새 무작위 숫자 8자리 (저장 안 함), 화면에 비밀번호·Wi-Fi QR 1분 표… |
| D-27 | DEC-NET-02 | 시각은 SmartThings 허브가 `/api/subscribe`의 `time`(UTC epoch)으로 줌. 인터넷 NTP… |
| D-28 | DEC-UI-22 | 플래시 절약: efontKR 24·16 굵게·10 굵게 안 씀 |
| 초안 DEC-27·DEC-47 | DEC-NET-02 | 시각은 SmartThings 허브가 `/api/subscribe`의 `time`(UTC epoch)으로 줌. 인터넷 NTP… |
| 초안 DEC-50 | DEC-SEN-01 | 센서 SEN68(PM·VOC·NOx·HCHO) + SCD41(CO2) + SHT45(온습도) + ZE07-CO(CO) |
| 초안 DEC-51 | DEC-SEN-02 | SCD41은 알리 모듈 구매 + 진품 검증 5단계 (0x62, 변종, single-shot, 실외 420ppm, 입김). … |
| 초안 DEC-52 | DEC-PWR-02 | 배터리(B안: bq24074 + U3V16F5 + TPS63020 + MAX17048 + 18650) 대신 USB 5V 유… |
| 초안 DEC-53 | DEC-PWR-03 | 센서 레일 LM1117-3.3 TO-220, 출력 캡 10µF 탄탈 + 470µF 전해 (ESR 0.3~22Ω 조건) |
| 초안 DEC-54 | DEC-PWR-04 | 시험 단계는 ESP32 보드 USB 포트로 전체 급전 (보드 5V 핀을 출력으로). SS34·AO3400 안 씀, USB-… |
| 초안 DEC-55 | DEC-HW-02 | 2.4" SPI 터치 TFT 240×320. 컨트롤러 ILI9341/ST7789를 부팅 때 RDDID·RDDST로 자동 판… |
| 초안 DEC-56 | DEC-HW-03 | TFT를 180° 돌려 장착 (헤더 위), 펌웨어 `AQ_TFT_ROTATION` 기본 2, 터치 좌표도 같이 회전 |
| 초안 DEC-57 | DEC-HW-04 | 케이스 세로 초안 4 (`docs/old/case-layout/case-layout-v4.svg`) |
| 초안 DEC-58 | DEC-UI-23 | 디스플레이 라이브러리 LovyanGFX 1.3.0 + PSRAM 스프라이트 + efontKR 한글 |
| 초안 DEC-59 | DEC-NET-03 | 허브 연동: 30초 폴링 + 센서 오류·복구만 즉시 푸시 (subscribe/push) |
| 초안 DEC-60 | DEC-SEN-03 | SCD41 저전력 주기 30초, ASC 기간은 기본값(초기 44h·표준 156h), 고도·ASC는 부팅마다 보내고 센서에 … |
| 초안 DEC-61 | DEC-SEN-04 | SEN68 측정을 끄지 않음. 예외: 자동 팬 세정 동안 약 10초 (DEC-SEN-07) |
| 초안 DEC-62 | DEC-NET-04 | 장비 ID = 공장 MAC 끝 4자리 소문자 hex. mDNS `aqmon-xxxx`, AP `AQMON-XXXX`, TX… |
| 초안 DEC-63 | DEC-SEC-02 | NVS 비밀값 AES-GCM 암호화, 키는 칩 고유값(eFuse 공장 MAC)에서 유도 (가림 수준). 키 공급원은 분리해… |
| 초안 DEC-64 | DEC-ST-01 | 드라이버 HTTP는 cosock TCP로 직접 구현 (`httpwire.lua`, chunked 지원) |
| 초안 DEC-65 | DEC-ST-02 | HCHO는 ppb → ppm 변환해 `formaldehydeMeasurement` |
| 초안 DEC-66 | DEC-ST-03 | VOC·NOx 지수는 커스텀 capability (0~500, 단위 없음) |
| 초안 DEC-67 | DEC-HW-05 | 백라이트: LED 핀 전류가 약 10mA 이하면 GPIO 13 PWM 직결, 크면 3.3V 고정 (밝기 조절 불가, `AQ… |
| 초안 DEC-68 | DEC-HW-06 | I2C 외부 풀업 없이 먼저 연결, 불안정할 때만 4.7kΩ 추가. 100kHz로 시작해 안정되면 400kHz |
| 초안 DEC-69 | DEC-HW-07 | e-paper 대신 컬러 TFT |
| HW-06 | DEC-SEN-03 | SCD41 저전력 주기 30초, ASC 기간은 기본값(초기 44h·표준 156h), 고도·ASC는 부팅마다 보내고 센서에 … |
| HW-07 | DEC-SEN-07 | SEN68 팬 세정은 센서 자체 세정 명령으로 장치가 자동 수행 (기본 7일, 1~30일 설정, 측정 약 10초 멈춤, 전… |
| NET-03 | DEC-SEC-02 | NVS 비밀값 AES-GCM 암호화, 키는 칩 고유값(eFuse 공장 MAC)에서 유도 (가림 수준). 키 공급원은 분리해… |
| NET-04 | DEC-NET-04 | 장비 ID = 공장 MAC 끝 4자리 소문자 hex. mDNS `aqmon-xxxx`, AP `AQMON-XXXX`, TX… |
| Q-01·02 답 | DEC-SYS-01 | 식별자 체계 REQ·DES·DEC·VER·Q, 영역 9개(SYS·SEN·PWR·HW·UI·NET·SEC·ST·DATA), … |
| Q-03 답 | DEC-NET-02 | 시각은 SmartThings 허브가 `/api/subscribe`의 `time`(UTC epoch)으로 줌. 인터넷 NTP… |
| Q-04 답 | DEC-NET-05 | 허브 연결 판정: 마지막 폴링이 (최근 폴링 간격 × 2)와 2분 중 긴 시간 안 |
| Q-05 답 | DEC-SEC-03 | API 토큰은 [재생성] 2초와 공장 초기화 때만 바뀜. Wi-Fi 변경 때 유지 |
| Q-06·Q-18 답 | DEC-UI-24 | 공장 초기화는 기기 정보 화면 [공장 초기화] 2초. 터치·전압 보정값은 남김 |
| Q-07 답 | DEC-SEC-04 | OTA 비밀번호 = API 토큰 (토큰 없으면 OTA 안 엶) |
| Q-08·Q-19 답 | DEC-UI-25 | 조도 기반 밝기 곡선 폐기. 취침 모드는 시간대(메뉴, 10분 단위) + 취침 밝기(기본 10%)로 다시 정의. 취침 중에… |
| Q-09 답 | DEC-ST-04 | 드라이버는 경고 기준 알림을 하지 않음. 알림은 SmartThings 앱 자동화로 |
| Q-10 답 | DEC-SEN-05 | FRC 기준 범위 400~2000ppm (드라이버 내부 하한 350은 그대로 둠) |
| Q-11 답 | DEC-SEN-06 | 화면·API 값은 각 센서 최신값, 그래프만 1분 평균 |
| Q-12·Q-20 답 | DEC-SEN-07 | SEN68 팬 세정은 센서 자체 세정 명령으로 장치가 자동 수행 (기본 7일, 1~30일 설정, 측정 약 10초 멈춤, 전… |
| Q-13 답 | DEC-SYS-02 | 수용 기준 수치: 온습도 ±0.5°C·±3%RH, 전압 ±2%, 5V 1A 어댑터에서 ≥4.75V, 조립 뒤 RSSI 저하… |
| Q-14 답 | DEC-HW-08 | 케이스 치수는 요구사항으로 두지 않고 설계(DES-HW-01)에서 관리 |
| Q-15 답 | DEC-UI-26 | 메인 펌웨어 메뉴에 터치 보정 (BOOT 2초도) |
| Q-16 답 | DEC-UI-27 | 메인 값 1초마다 갱신 |
| Q-17 답 | DEC-NET-06 | Wi-Fi 끊김: 측정·화면·기록 계속, 자동 재연결 (10→120초), 상태바 표시 |
| Q-21 답 | DEC-SEC-05 | 토큰 오답 제한: 1분에 5번 넘게 틀리면 1분 동안 인증 요청 거부 |
| UI-28 | DEC-UI-26 | 메인 펌웨어 메뉴에 터치 보정 (BOOT 2초도) |

## 3. 폐기 항목

| 폐기 | 대체 | 날짜 |
|---|---|---|
| REQ-PWR-90 배터리·충전 (bq24074, U3V16F5, TPS63020, MAX17048, 18650) | REQ-PWR-01 | 2026-12-02 |
| REQ-HW-90 로터리 엔코더 EC11 (그 전 택트 버튼) | REQ-HW-02 | 2026-12-02 |
| REQ-HW-91 PIR(AM312) 화면 켜기, 조도(VEML7700) 밝기·취침 | REQ-HW-02, REQ-UI-28, REQ-UI-30 | 2026-12-02 |
| REQ-UI-90 온도·습도 이름 없이 | REQ-UI-03 | 2026-12-02 |
| REQ-ST-90 드라이버 경고 기준 알림 | 없음 (앱 자동화) | 2026-12-03 |
| (설정) 조도 기반 밝기 곡선 | REQ-UI-30 (수동 밝기), REQ-UI-38·39 (시간 기반 취침) | 2026-12-03 |
| (규칙) Wi-Fi 초기화 때 토큰 재생성 | REQ-SEC-03 | 2026-12-03 |
| (결정) AMS1117 모듈 → LM1117 TO-220 | DEC-PWR-03 | 2026-12-02 |
| (결정) SS34 다이오드, AO3400 백라이트 스위치 | DEC-PWR-04, DEC-HW-05 | 2026-12-02 |
| (결정) mDNS 고정 이름 `aqmonitor.local` | DEC-NET-04 | 2026-12-03 |
| (결정) 2.0" ST7789 Waveshare | DEC-HW-02 | 2026-11-22 |
| (이벤트) `motion`, USB 탈착 푸시 | REQ-NET-13 (센서 오류·복구만) | 2026-12-02 |
| (설정) USB 연결 시 상시 켜기 (배터리 전제) | REQ-UI-29 상시 켜기 옵션 | 2026-12-02 |
| 케이스 초안 1~3 | DES-HW-01 (초안 4) | 2026-12-02 |
