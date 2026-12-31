# SmartThings 직결 시험: 등록 안내 (실험)

- 대상: 시험용 기기 `aqmon-f9d0` 한 대 (직결 시험 펌웨어, USB `COM8`)
- 순서: PC에서 키 만들기 → 개발자 사이트 → PC에서 등록 → 기기에 넣기
- 표시: **[문서]** 공식 문서에서 확인 (2026-12-29) · **[추측]** 해 봐야 앎. 사이트 화면은 문서와 다를 수 있음

## 누르면 안 되는 것
- **Publish**, **Certification**, **Submit** (인증·출시 신청, 비용이 듦 [문서])
- **결제 정보(Billing) 입력**
- 사실과 다른 회사 정보나 "직원 또는 권한 있는 대리인" 확인란. 이것 없이 못 넘어가면 **거기서 멈추고 알려 주세요**

## 1. 키 만들기 (PC)

한 번만, 필요한 라이브러리:

```powershell
python -m pip install pyserial cryptography
```

이 문서가 있는 폴더의 위(저장소 맨 위)에서:

```powershell
python firmware/tools/st_register.py keys
```

- 화면에 나온 **Serial Number**와 **Public Key**를 2-4에서 씀
- 개인 키는 화면에 안 나옴. 암호화해 `C:\Users\<사용자>\.aqmon-st`에 보관

## 2. 개발자 사이트

1. **로그인**: https://developer.smartthings.com → Tools → SmartThings Console [문서]
   - SmartThings 앱과 **같은 삼성 계정**이어야 함 [문서]
   - 조직 가입: 콘솔 안내는 선택, 직결 안내는 필요하다고 함 → 개인 계정으로 되는지 [추측]
2. **제품 만들기**: 새 제품 → **Direct Connected Device** [문서]
   - 지역(Distribution regions)에 한국 포함. 기본은 전 세계 [문서]
   - 브랜드는 인증 신청 전에 필요 [문서]. 시험만 할 때도 요구하는지는 [추측]
   - 등록 안내 화면(Setup & Support Profile)도 만들어야 함 [문서]. 우리는 PC로 등록하므로 내용은 기본값이면 될 것 [추측]
3. **기기 프로필(Device Profile)**: `main`에 아래 표준 8개와 커스텀 3개. 펌웨어가 보내는 것과 같음

   | 값 | capability (모두 표준) |
   |---|---|
   | CO2 | `carbonDioxideMeasurement` |
   | CO | `carbonMonoxideMeasurement` |
   | PM1.0 | `veryFineDustSensor` |
   | PM2.5 | `fineDustSensor` |
   | PM10 | `dustSensor` |
   | HCHO | `formaldehydeMeasurement` |
   | 온도 | `temperatureMeasurement` |
   | 습도 | `relativeHumidityMeasurement` |

   - `healthCheck`는 자동으로 들어감. **지우지 말 것** [문서]
   - 커스텀 3개도 넣음 (2026-12-29부터 펌웨어가 보냄): `towerbrook05775.vocIndex`, `towerbrook05775.noxIndex`, `towerbrook05775.sensorStatus`
     - 네임스페이스를 만든 계정으로 로그인해야 목록에 보임 [문서]
     - 프로필에 없으면 서버가 이 셋만 거절. 표준 8개는 따로 보내 영향 없음 (SDK 문서 기준, 기기 확인 전)
     - 커스텀이 있으면 정식 인증(WWST) 대상이 아님 [문서]. 시험 기기로 쓰는 데는 상관없음
     - 등록한 뒤 프로필에 커스텀 3개를 더했을 때는 다시 등록하지 않아도 됨. 약 1시간 뒤부터 값이 들어옴 (2026-12-29 확인)
     - **빈칸과 앱 알림**: 값이 한 번도 안 온 칸이 있으면 앱에 NaN과 "상태 정보" 알림이 나옴 (2026-12-29 확인)
       - `dustSensor`는 PM10·PM2.5 두 칸이라 둘 다 보냄 (01df763)
       - 센서가 없는 기기(빵판 CO)는 그대로 둠 (사용자 2026-12-29). 숨기려면 CO를 뺀 프로필로 다시 등록해야 함. `visibleCondition`은 상세 화면에서 회색으로만 바뀜 (커뮤니티 답변, 시험 안 함)
       - 0으로 채우지 않음 (CO가 안전하다고 오해)
4. **시험 기기 등록**: 제품의 Actions → Manage Test Devices → Register Test Devices → Manually input [문서]
   - 1에서 나온 Serial Number, Public Key 붙여 넣기
5. **설정 파일 받기**: 제품 상태가 ready가 되면 Actions → **Download Onboarding Config** [문서]
   - `onboarding_config.json`을 다운로드 폴더에 그대로 둠
6. **PAT 만들기**: https://account.smartthings.com/tokens → Generate new token [문서]
   - 권한: **Devices, Device Profiles, Locations** (삼성 도구 안내 [문서]). 각 묶음 안의 항목은 모두 고르는 편이 안전 [추측]
   - **24시간만 유효** [문서], 만든 직후 한 번만 보임 → 등록 직전에 만들 것
   - 채팅·메모에 붙여 넣지 말 것

## 3. 등록 (PC)

```powershell
python firmware/tools/st_register.py register
```

- 설정 파일 확인 → PAT 붙여 넣기 (화면에 안 보임, 저장 안 함) → 위치 → 방 → 이름 → `yes`
- 끝나면 PAT는 사이트에서 지워도 됨

## 4. 기기에 넣기

USB를 꽂고 다른 시리얼 모니터는 닫은 뒤:

```powershell
python firmware/tools/st_register.py install
```

- 어느 기기인지 확인하려고 **한 번 재부팅**. `aqmon-f9d0`이 아니면 아무것도 넣지 않음
- 다른 포트면 `--port COM5`처럼 직접 적기 (COM7은 거부)
- 끝나면 기기 재부팅 → 개발자 메뉴 › 통신 › **연결 방식** → **직결**

## 손 케이스 (aqmon-2d70)
- 같은 순서, 명령마다 `--device 2d70`을 붙임: `python firmware/tools/st_register.py --device 2d70 keys` → `register` → `install` (기본 포트 `COM14`)
- 키와 등록 상태는 빵판과 따로 보관 (`.aqmon-st/aqmon-2d70`)
- 개발자 사이트에서는 새 제품을 만들지 않고 **같은 제품에 시험 기기만 하나 더** 등록. 설정 파일도 그대로 씀

## 막히면
- 같은 명령을 다시 실행하면 이어서 함. 지금 단계 보기: `python firmware/tools/st_register.py`
- `401`: PAT가 틀렸거나 24시간이 지남 → 새로 만들기
- MQTT 접속 거부: 2-4의 시리얼·공개 키, PC 시각 확인
- 등록 결과를 못 받음: 앱에 기기가 생겼으면 **앱에서 지운 뒤** 다시 실행
- 앱에 기기가 안 보임: 앱의 개발자 모드 켜기 [문서]

## 근거
- [기기 등록](https://developer.smartthings.com/docs/devices/direct-connected/register-your-device) · [시험](https://developer.smartthings.com/docs/devices/direct-connected/test-your-device-app) · [콘솔](https://developer.smartthings.com/docs/certification/console) · [출시·비용](https://developer.smartthings.com/docs/devices/direct-connected/publish)
- [PAT](https://developer.smartthings.com/docs/getting-started/authorization-and-permissions) · [커스텀 capability](https://developer.smartthings.com/docs/devices/capabilities/custom-capabilities) · [삼성 PC 등록 도구](https://github.com/SmartThingsCommunity/st-device-sdk-c/tree/main/tools/manual_onboarding)
