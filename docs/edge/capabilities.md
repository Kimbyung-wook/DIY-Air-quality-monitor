# SmartThings capability 확인 결과 (2026-12-03)

> **어느 안**: 두 안 공통 (수작업 안 v2 / PCB 보드 안). [두 안 비교](../../README.md#두-안-한눈에)

Edge 드라이버가 측정값을 어느 capability·단위로 보내는지 정리한 문서. 공식 정의로 확인함.[^source]

## 한눈에 보기

- [표준 capability](#표준-capability-드라이버가-쓰는-것): PM1·PM2.5·PM10·CO2·CO·HCHO·온도·습도 + `refresh`
- [커스텀 capability](#커스텀-capability-edge-drivercapabilities): VOC 지수·NOx 지수·센서 상태 (계정 네임스페이스로 등록)
- [null·오류 처리 규칙](#null오류-처리-규칙-드라이버): null·NaN은 안 보냄, 1시간 넘게 없으면 앱에서 숨김, 범위 밖은 자름
- [같은 값 갱신](#같은-값-갱신): 같은 값도 5분마다 앱에 갱신
- 함정
  - 먼지 단위 `μ`는 U+03BC (micro sign U+00B5 아님)
  - 먼지 3종은 정수만
  - HCHO는 ppb 단위가 없음 → ppm 변환
  - PM4는 보내지 않음

## 표준 capability (드라이버가 쓰는 것)

측정값마다 표준 capability 하나 (PM2.5는 두 곳). 모두 `status: live`, `version: 1`.

| 측정값 (`/api/status` 키) | capability | 속성 | 값 형식 | 단위 (enum) | 드라이버 변환 |
|---|---|---|---|---|---|
| PM1 (`pm1`) | `veryFineDustSensor` | `veryFineDustLevel` | **정수** ≥ 0 | `μg/m^3` | 반올림 → 정수 |
| PM2.5 (`pm25`) | `fineDustSensor` | `fineDustLevel` | **정수** ≥ 0 | `μg/m^3` | 반올림 → 정수 |
| PM10 (`pm10`) | `dustSensor` | `dustLevel` | **정수** ≥ 0 | `μg/m^3` | 반올림 → 정수 |
| PM2.5 (`pm25`) | `dustSensor` | `fineDustLevel` | **정수** ≥ 0 | `μg/m^3` | dustSensor는 두 속성을 모두 가짐 → 같은 PM2.5 값 |
| CO2 (`co2_ppm`) | `carbonDioxideMeasurement` | `carbonDioxide` | number 0~1000000 | `ppm` | 정수로 반올림 |
| CO (`co_ppm`) | `carbonMonoxideMeasurement` | `carbonMonoxideLevel` | number 0~1000000 | `ppm` | 소수 1자리 |
| HCHO (`hcho_ppb`) | `formaldehydeMeasurement` | `formaldehydeLevel` | number 0~1000000 | `ppm`, `mg/m^3` (**ppb 없음**, 기본 ppm) | ppb ÷ 1000 → ppm, 소수 3자리 (1ppb 분해능) |
| 온도 (`temp_c`) | `temperatureMeasurement` | `temperature` | number −460~10000 | `C`, `F` | 소수 1자리, `C` |
| 습도 (`rh`) | `relativeHumidityMeasurement` | `humidity` | number 0~100 | `%` | 소수 1자리, 0~100으로 자름 |
| (명령) | `refresh` | 명령 `refresh` | | | 즉시 폴링 |

주의

- `μ`는 **그리스 문자 mu U+03BC** (UTF-8 `CE BC`), micro sign U+00B5가 아님
  - 정의의 enum 문자열을 코드 포인트로 확인함
  - 드라이버는 `"\u{3BC}g/m^3"`로 씀 (`src/aq/convert.lua`)
- 먼지 3종은 `integer` 형식 → 소수를 보내면 거부될 수 있어 반올림
- PM4 (`pm4`)에 맞는 표준 capability는 없음 → 보내지 않음
- VOC 지수는 `tvocMeasurement`에 넣지 않고 커스텀 capability로 보냄[^tvoc]
- `healthCheck`는 쓰지 않음 → LAN 드라이버는 `device:online()` / `device:offline()`으로 연결 상태 표시

## 커스텀 capability (`edge-driver/capabilities/`)

SmartThings 계정의 네임스페이스로 등록해야 함 (설치 절차 `install.md` 2단계).

- 정의 파일의 `name`에서 ID가 만들어짐 ("VOC Index" → `<ns>.vocIndex`)

| 파일 | ID | 속성 | 값 | 표시 |
|---|---|---|---|---|
| `vocIndex.json` | `<ns>.vocIndex` | `vocIndex` | 정수 0~500, 단위 없음 | 상세: "VOC 지수", 자동화 조건 numberField |
| `noxIndex.json` | `<ns>.noxIndex` | `noxIndex` | 정수 0~500, 단위 없음 | 상세: "NOx 지수", 자동화 조건 numberField |
| `sensorStatus.json` | `<ns>.sensorStatus` | `summary` | 문자열 ≤ 200자[^summary] | 상세: "센서 상태", 자동화 조건 textField |

- 각 `*.presentation.json`은 `capabilities:presentation:create`로 올리는 화면 정의
- SEN68 시작 직후 NOx 지수는 null (예열) → 드라이버는 null 값을 건너뜀, 앱에는 마지막 값이 남음 (다른 SEN68 값이 오는 동안은 안 숨김)

## null·오류 처리 규칙 (드라이버)

보낼 수 없는 값은 건너뛰고, 오류 여부는 `sensorStatus`로 봄.

- `/api/status`의 값이 `null`이거나 숫자가 아니면 (NaN·무한대 포함) 그 이벤트를 보내지 않음
  - SmartThings 속성에는 null을 넣을 수 없음 → 1시간까지는 앱에 마지막 값이 남음
- 묶음의 값이 모두 1시간 넘게 null이면 그 묶음을 앱에서 숨김 (REQ-ST-21, DEC-ST-08, CO2 칸 숨김 확인 2026-12-25, 다시 나타남은 미확인)
  - 묶음: CO2 / CO / 온습도 / SEN68 측정값 (먼지·HCHO·VOC·NOx)
  - 방법: 숨길 조합마다 만든 프로필 16개 중 하나로 바꿈 (`src/aq/presence.lua`, `profiles/`)
  - 하나라도 값이 오면 바로 다시 보임. 일부만 null이면 안 숨기고 그 값은 마지막 값이 남음
  - 기기가 아예 응답하지 않으면 숨기지 않고 오프라인으로 표시
- `status` 표에서 `"ok"`가 아닌 센서를 모아 `sensorStatus.summary`에 표시
- 범위 밖 값은 capability 범위로 자름 (습도 0~100, 지수 0~500, 먼지 ≥ 0)

## 같은 값 갱신

같은 값은 SmartThings가 변화로 치지 않아 앱의 갱신 시각이 멈춰 보임 → 드라이버가 5분마다 갱신으로 보냄 (REQ-ST-20, DEC-ST-07, 실물 확인 2026-12-25).

- 같은 값이 300초 이상 이어지면 그 폴링의 이벤트에 `state_change = true`를 붙임 (capability·속성별, `src/aq/refresh.lua`)
- 값이 바뀌면 바로 보내고 그때부터 다시 셈
- `sensorStatus`는 뺌 (상태 알림 자동화가 되풀이되지 않게)

## 각주

[^source]: 출처: SmartThings 공식 "Production Capabilities" 문서 (https://developer.smartthings.com/docs/devices/capabilities/capabilities-reference)의 각 capability JSON 정의 (`https://developer.smartthings.com/capabilities/<id>`).
[^tvoc]: `tvocMeasurement.tvocLevel` 단위는 `ppm`·`ppb`·`ug/m3` (농도). SEN68 VOC 지수는 농도가 아닌 상대 지수 (CLAUDE.md '한계' 참고).
[^summary]: "정상" 또는 "scd41: 오류, ze07: 예열 중". 펌웨어 상태 ok/missing/warmup/error → 정상/없음/예열 중/오류.
