# 센서 데이터시트 목록

코드가 기준으로 삼는 센서 데이터시트의 판·받는 곳·검토 결과. 2026-12-03 받음·검토.

## 한눈에 보기

- 코드 주석의 `§`·`Table` 번호는 아래 [목록](#목록)의 판 (version) 기준
- PDF는 git에 넣지 않음 → 아래 주소에서 받아 이 폴더에 같은 이름으로 둠[^pdf]
- [예열 시간](#예열-시간-2026-12-06-검토-req-sen-17-dec-sen-10): 값별 예열·학습 시간과 근거 페이지 (SEN6x p.5·7·9, SCD4x p.3, SHT4x p.4·6, ZE07 p.3·6)
- [검토 결과](#검토-결과-2026-12-03): SEN68은 대기 시간 등 반영, SCD41·SHT45·ZE07은 주석 정리·추가
- ⚠ ZE07-CO RXD (핀 7)는 연결하지 않음 (DEC-HW-09)
- 센서별 연결·동작·보정·한계 정리는 [../sensors.md](../sensors.md)

## 목록

센서 4종의 데이터시트 파일·판·출처와 그것을 쓰는 코드.

| 센서 | 파일 | 판 | 받은 곳 | 쓰는 코드 |
|---|---|---|---|---|
| SEN68 (SEN6x) | `SEN6x_datasheet_v1.0_2026-10.pdf` | v1.0, 2026-10 | https://sensirion.com/media/documents/FAFC548D/6AC50BC5/PS_DS_SEN6x.pdf | `lib/sensors/sen68_driver`, `lib/sensors/fan_clean.h`, `lib/sensirion_data` |
| SCD41 (SCD4x) | `SCD4x_datasheet_v1.7_2025-04.pdf` | v1.7, 2025-04 | https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf | `lib/sensors/scd41_driver`, `lib/sensirion_data`, `lib/i2c_check` (변종) |
| SHT45 (SHT4x) | `SHT4x_datasheet_v7.3_2026-06.pdf` | v7.3, 2026-06 | https://sensirion.com/media/documents/33FD6951/6A7C10A0/HT_DS_Datasheet_SHT4x_V7.3.pdf | `lib/sensors/sht45_driver` |
| ZE07-CO | `ZE07-CO_manual.pdf` | v1.7, 2020-10-19 | https://manual.winsenelec.com/manuals/ze07-co.pdf[^winsen] | `lib/ze07`, `lib/sensors/ze07_driver` |

참고 (받지 않음)

- SCD4x Sensor Operation Guide (2026-10): https://sensirion.com/media/documents/9D6E378D/6AC75EB6/CD_AN_Sensor_Operation_Guide_D1.pdf
- SCD4x 저전력 운용 노트: https://sensirion.com/en/media/documents/077BC86F/62BF01B9/CD_AN_SCD4x_Low_Power_Operation_D1.pdf

## 예열 시간 (2026-12-06 검토, REQ-SEN-17, DEC-SEN-10)

| 센서 | 값 | 예열 (값 숨김) | 학습 (보이되 경고 안 함) | 데이터시트 근거 |
|---|---|---|---|---|
| SEN68 | PM1·2.5·4·10 | 30초 | — | SEN6x v1.0 Table 2 p.5 "Start-up time" 30 s (측정 시작 → 안정) |
| SEN68 | VOC 지수 | 60초 | 1시간 | Table 4 p.7 SRAW_VOC <60 s, VOC Index 사양까지 <1 h |
| SEN68 | NOx 지수 | 5분 | 6시간 | Table 4 p.7 SRAW_NOx <300 s, NOx Index 사양까지 <6 h |
| SEN68 | HCHO | 10분 | — | Table 7 p.9 "Start-up time" 10 min |
| SCD41 | CO2 | 유효 값 2개째까지 (약 65초) | — | SCD4x v1.7 Table 1 p.3 응답 τ63 60 s (예열 항목은 없음, 설계 선택) |
| SHT45 | 온도·습도 | 없음 | — | SHT4x v7.3 p.4·6 tPU 최대 1ms |
| ZE07-CO | CO | 부팅 뒤 3분 | — | 매뉴얼 v1.7 p.3 "Warm up time" 3 min, 새 모듈 5분 이상 p.6 Cautions 5 |

## 검토 결과 (2026-12-03)

센서별로 데이터시트와 코드를 맞춰 본 결과.

**SEN68**

- 반영 (커밋 87cb525): stop 대기 1000→1400ms (§4.8.2), 전원 후 통신 가능 typ 100ms, I2C 최대 100kHz (§4.4)
- 팬 세정 권장 주기는 데이터시트에 없음 → 7일은 프로젝트 기본값 (DEC-SEN-07)

**SCD41**

- 일치: 명령 코드·대기 시간 (Table 9), power-up 30ms (Table 7), data ready 하위 11비트, 변종 상위 4비트, 변환식
- 일치: FRC 절차 (§3.8.1)[^frc]
- ASC: 저전력 주기 모드도 '4시간 이상 연속 측정 누적 1주'로 동작 (§3.8) → 기간 기본값 그대로
- FRC 기준 범위는 데이터시트에 없음 → DEC-SEN-05 400~2000ppm 유지
- 주석의 절 번호만 고침

**SHT45**

- 일치: 명령 0xFD·0x89·0x94 (Table 8), tPU·tSR 최대 1ms, tMEAS,h 최대 8.3ms (Table 5), CRC (Table 7), 변환식·0~100% 자르기 권장 (§4.6)
- serial 읽기 처리 시간은 데이터시트에 없음 → 2ms 대기, 바쁘면 NACK → 재시도
- "확인 필요" 주석 정리

**ZE07-CO**

- 일치: 9600 8N1 (Table 3), 프레임·체크섬 (Table 4, §3), 농도 ×0.1ppm, 풀스케일 500ppm, 예열 3분
- 처음 쓰는 모듈은 5분 이상 예열 권장 (Cautions 5) → 주석 추가
- ⚠ **UART 전압**: **핀 7을 연결하지 않기로 함 (DEC-HW-09, 2026-12-03)**, GPIO 17은 비움[^rxd]

## 각주

[^pdf]: 제조사 저작물이라 `.gitignore`의 `docs/datasheets/*.pdf`로 뺌.
[^winsen]: winsen-sensor.com 주소는 403.
[^frc]: 3분 측정 → stop 500ms → FRC 400ms, 보정량 = word − 0x8000, 0xFFFF 실패.
[^rxd]: 모듈 RXD (핀 7)는 "0~3.0V" 입력. ESP32 TX (GPIO 17)는 대기 때 3.3V High. 펌웨어는 ZE07로 아무것도 보내지 않음.
