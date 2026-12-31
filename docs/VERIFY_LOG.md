# 확인 기록

- 실제 대상(보드·환경 등)에서 확인한 결과를 모은 곳. 요구사항 상태 칸의 "확인"은 이 기록이 근거
- 행은 고치지 않고 더함. 같은 식별자·대상을 다시 보면 새 행. 순서는 날짜순
- 칸 규칙
  - 날짜: `YYYY-MM-DD`, 모르면 `이전`
  - 대상: 설정 `targets.names`의 정식 이름 하나
  - REQ: 식별자 하나, 또는 `, `로 여러 개
  - 결과: `통과`, `부분`, `실패` 중 하나. 일부만 봤으면 `부분`
  - 범위·근거: 자유(무엇을 봤나, 버전·ID·누가)

## 기록

| 날짜 | 대상 | REQ | 범위 | 결과 | 근거 |
|---|---|---|---|---|---|
| 2026-12-03 | Hub v3 | REQ-ST-01 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 앱 주변 기기 검색으로 `aqmon-f9d0` 생성 (traceability.md에서 옮김) |
| 2026-12-03 | Hub v3 | REQ-ST-04 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, logcat 30초 간격 폴링 (traceability.md에서 옮김) |
| 2026-12-03 | Hub v3 | REQ-ST-05 | 실물 | 부분 | 2026-12-03, NodeMCU-32S·Hub v3, devices:status에 CO2·온도·PM2.5 값. 나머지 capability·CO는 미확인, ZE07 미연결 (traceability.md에서 옮김) |
| 2026-12-03 | Hub v3 | REQ-ST-07 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 센서 상태 "ze07: 없음" (traceability.md에서 옮김) |
| 2026-12-03 | Hub v3 | REQ-ST-14 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 구독 등록 뒤 장치 time_synced true. push 서버 reuseaddr 수정 70b57eb 뒤 (traceability.md에서 옮김) |
| 2026-12-03 | Hub v3 | REQ-ST-15 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 사용자: 토큰 비우고 [허브 연결] 2초 → 페어링 성공 (traceability.md에서 옮김) |
| 2026-12-03 | Hub v3 | REQ-ST-16 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 사용자 페어링 성공 (traceability.md에서 옮김) |
| 2026-12-03 | Hub v3 | REQ-ST-18 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 펌웨어 업로드 재부팅 44초 뒤 hub_registered·time_synced true (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-NET-15 | 실물 | 통과 | 2026-12-03, NodeMCU-32S, `/api/info` hub_online true (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-SEC-11 | 실물 | 통과 | 2026-12-03, NodeMCU-32S, 사용자 페어링 성공 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-SEC-12 | 실물 | 부분 | 2026-12-03, NodeMCU-32S, [허브 연결] 2초로 열림·토큰 전달 확인. 2분 만료·화면 떠남 닫힘은 미확인 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-01 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 앱 주변 기기 검색으로 `aqmon-f9d0` 생성 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-02 | 실물 | 부분 | 2026-12-03, NodeMCU-32S, 기기 IP preference 입력으로 폴링 동작. IP 입력 필요 기기 생성 경로는 미확인 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-04 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, logcat 30초 간격 폴링 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-05 | 실물 | 부분 | 2026-12-03, NodeMCU-32S·Hub v3, devices:status에 CO2·온도·PM2.5 값. 나머지 capability·CO는 미확인, ZE07 미연결 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-07 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 센서 상태 "ze07: 없음" (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-14 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 구독 등록 뒤 장치 time_synced true. push 서버 reuseaddr 수정 70b57eb 뒤 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-15 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 사용자: 토큰 비우고 [허브 연결] 2초 → 페어링 성공 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-16 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 사용자 페어링 성공 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-ST-18 | 실물 | 통과 | 2026-12-03, NodeMCU-32S·Hub v3, 펌웨어 업로드 재부팅 44초 뒤 hub_registered·time_synced true (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-SEN-12 | 실물 | 부분 | 2026-12-03, NodeMCU-32S, `esp32_tfttest` I2C 스캔 SCD41 시리얼 586DD9073BA9·변종 SCD41 (0x1441). 본 펌웨어 I2C 화면·`/api/info` 표시는 미확인 (2026-12-05 사용자 승인, project-log bring-up 기록) |
| 2026-12-03 | NodeMCU-32S | REQ-UI-01 | 실물 | 통과 | 2026-12-03, NodeMCU-32S, 사용자: 상태바 아이콘·시계·전압, 시계 → 메뉴 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-UI-03 | 실물 | 부분 | 2026-12-03, NodeMCU-32S, 사용자: 24pt 값이 이름과 겹침 → 기준선 정렬로 고침(20f6345), 고친 뒤 선택 모드 온습도 타일 "잘 보여". 전체 모드 10칸은 고친 뒤 따로 확인 안 함 (traceability.md에서 옮김) |
| 2026-12-03 | NodeMCU-32S | REQ-UI-41 | 실물 | 통과 | 2026-12-03, NodeMCU-32S, 사용자: 선택 모드 "잘 보여" (traceability.md에서 옮김) |
| 2026-12-04 | NodeMCU-32S | REQ-NET-14 | 실물 | 통과 | 2026-12-04, NodeMCU-32S, OTA 두 번 성공(app 칸 번갈아), boot_count 18→19→20, 설정·허브 연결 유지. 첫 업로드는 USB로 4개 이미지, docs/firmware-upload.md (traceability.md에서 옮김) |
| 2026-12-04 | NodeMCU-32S | REQ-SEC-04 | 실물 | 통과 | 2026-12-04, NodeMCU-32S, 틀린 토큰으로 OTA 업로드 → 인증 오류, 기기 계속 동작. 빈 토큰·재생성 뒤 옛 토큰은 미확인 (traceability.md에서 옮김) |
| 2026-12-05 | NodeMCU-32S | REQ-SEN-03 | 실물 | 부분 | 2026-12-05, NodeMCU-32S fw 0.2.0-dev (0709c05·f0b0182 빌드), Claude API GET만: SHT45 배선 불안정 → link nack 증가·status sht45 missing → `temp_source` sen68 (20.1°C·59.7%), 사용자가 배선 고친 뒤 sht45 ok·`temp_source` sht45 (23.5°C·54.8%). 메인 "SEN68" 표시·SCD41 대체·고정 모드 미확인 |
| 2026-12-05 | NodeMCU-32S | REQ-DATA-08 | 실물 | 부분 | 2026-12-05, NodeMCU-32S f0b0182 빌드 (그래프 보관 늘림) 부팅 뒤 `/api/info` `free_heap` 69,180 B → 여유 힙 60KB 이상 통과 (전 약 103KB). 보관 범위 실물 미확인 |
| 2026-12-05 | NodeMCU-32S | REQ-SEC-01 | 실물 | 부분 | 2026-12-05, NodeMCU-32S, Claude: `POST /api/settings` 토큰 없이 → 401. 틀린 토큰·맞는 토큰은 안 씀 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-23 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.2.0 (dbeca96), 사용자: 센서 값 화면 값/단위 분리, raw·변환 값 (2026-12-05 SEN68·SCD41 온습도 줄 빠짐은 0.2.0에서 고침) |
| 2026-12-06 | NodeMCU-32S | REQ-UI-25 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.2.0, 사용자: I2C ID 스캔 [다시 스캔] 눌림 색·"n번째 스캔" (화면 자체는 2026-12-05 "잘 나옴") |
| 2026-12-06 | NodeMCU-32S | REQ-UI-26 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.2.0, 사용자: 기기 정보 "전체 5V"·여유 RAM (전체) 병기 등. 전압 현재·최저·최고 값은 분압기 미연결이라 못 봄 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-50 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.2.0, 사용자: 화면 설정 글자 16·−/+ 값 숫자 글꼴. 다른 메뉴 화면 14px 이상·알약 강조는 따로 안 봄 |
| 2026-12-06 | NodeMCU-32S | REQ-SEN-17 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.2.0, 사용자: "예열 m:ss" 표시, Claude: API scd41 warmup. USB 재연결 때 HCHO 10분·NOx 5분 예열, 그래프·기록 제외는 미확인 |
| 2026-12-06 | NodeMCU-32S | REQ-DATA-09 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.2.0, Claude: `free_heap` 66,936 / `heap_total` 301,132 B (60KB 이상), 재부팅 뒤 `/h24.bin` 29개 복원·깨진 것 0. 1시간 기록 재부팅 뒤 유지·보관 범위 미확인 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-51 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.2.0, 사용자: 그래프 가로 끌기 = 손가락 따라 시간 이동 (DEC-UI-43) |
| 2026-12-06 | NodeMCU-32S | REQ-UI-46 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.2.0, 사용자: 그래프 위아래 스와이프로 항목 전환 |
| 2026-12-06 | NodeMCU-32S | REQ-SEN-17 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.2.0, 사용자: 전원 차단 후 재연결 때 SEN68 예열 표시 (HCHO·NOx 등). 그래프·기록 제외는 따로 안 봄 |
| 2026-12-06 | NodeMCU-32S | REQ-SEN-01 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.2.1 (SHT45 측정 대기 15ms, 8e6aef5), Claude: 부팅 로그 20초 `[E]` 0줄 (Wire Error 263 없음), `link.sht45` ok 12·nack 0 → 2초 온습도 읽기 정상. 다른 센서 주기는 따로 안 잼 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-52 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.2.1 (fc63aa7), 사용자: 메뉴 '화면' 분류의 "메인 화면 구성" 정상 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-53 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.0, 사용자: "메인 복귀 잘 됨" (기본 30초). 예외 화면(Wi-Fi 설정 모드·허브 연결 창)·편집 값 버림·복귀 시간 변경은 따로 안 봄 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-54 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.3.0, 사용자: "쪽 넘기기 잘 됨" |
| 2026-12-06 | NodeMCU-32S | REQ-DATA-09 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.0, Claude: `free_heap` 67,164 / `heap_total` 300,980 B (60KB 이상). 30일 고정 칸 점(DEC-DATA-04)·1시간 기록 재부팅 유지는 미확인 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-26 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.1, 사용자: 기기 정보 여유 힙 24시간(켠 뒤) 최소·최대 줄 통과 (B9). 전압 줄은 분압기 미연결로 여전히 못 봄 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-51 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.1, 사용자: 그래프 시간 글자 "-HH:MM" 통과. 관성(0.3.0)은 기록이 짧아 아직 |
| 2026-12-06 | NodeMCU-32S | REQ-DATA-10 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.1, Claude: `free_heap` 59,684 / `heap_total` 301,988 B, `free_heap_min_24h` 59,684·`max_24h` 62,412 (부팅 직후). 힙 하한 미정 (옛 60KB보다 1.8KB 적음), 60분·6시간 보관 끌기·재부팅 유지는 미확인 |
| 2026-12-06 | NodeMCU-32S | REQ-NET-14 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.3.2 (USB 16:47 장입 뒤), 사용자: OTA 성공 (16:50 software 재부팅). PC Windows 방화벽 인바운드 TCP 3233 규칙 + `--host_port=3233` (c404db7). 0.3.1은 OTA 실패 (8비트 힙 부족, DEC-SYS-03) |
| 2026-12-06 | NodeMCU-32S | REQ-DATA-11 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.2, Claude: `free_heap` 65,000 (8비트 힙), `heap_max_block` 59,380, `hist_iram_bytes` 43,200, 5분 관찰 `watchdog_count` 36 그대로·`net.http_fail` 0 (0.3.1은 약 2분마다 task_wdt 재부팅: 40분에 boot 45→65·watchdog 12→32). OTA 1회 성공. 24시간 최소 40KB·보관 끝까지 끌기 미확인 |
| 2026-12-06 | NodeMCU-32S | REQ-NET-14 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.3.3, 사용자: OTA로 장입 성공 (`fw` "0.3.3") |
| 2026-12-06 | NodeMCU-32S | REQ-DATA-12 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.3, Claude: `free_heap` 81,084 / `heap_total` 272,592 B (8비트 힙), `free_heap_min_boot` 72,288, `heap_max_block` 73,716, `watchdog_count` 36 그대로, `net.http_fail` 0 → 힙 40KB 부팅 직후 충족, OTA 1회 성공. 24시간 최소·보관 끝까지 끌기 미확인 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-26 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.3, 사용자: 기기 정보 RAM 두 줄 "가용/전체"·"Min/Max" 통과 ("잘 나와", DEC-UI-47). 전압 줄은 분압기 미연결로 여전히 못 봄 |
| 2026-12-06 | NodeMCU-32S | REQ-UI-55 | 실물 | 부분 | 2026-12-06, NodeMCU-32S, 사용자: 0.3.4가 받는 쪽인 두 번째 OTA에서 안내 상자 잘 나옴 (0.3.3 → 0.3.4 첫 OTA는 받는 쪽이 0.3.3이라 상자 없음, 정상). 화면 꺼진 상태 OTA·틀린 토큰 때 화면 그대로·실패 상자는 미확인 |
| 2026-12-06 | NodeMCU-32S | REQ-NET-14 | 실물 | 통과 | 2026-12-06, NodeMCU-32S fw 0.3.4, 사용자: OTA 장입 두 번 성공, Claude: `/api/info` `fw` "0.3.4", `free_heap` 81,252, `watchdog_count` 36 그대로 |
| 2026-12-06 | NodeMCU-32S | REQ-NET-17 | 실물 | 부분 | 2026-12-06, NodeMCU-32S, Claude: 0.3.1 약 2분마다 task_wdt 재부팅 (watchdog 12→32) → 0.3.2 5분 관찰 `watchdog_count` 36 그대로·`net.http_fail` 0, 0.3.3·0.3.4도 36 그대로. 메모리 부족 상황 시험·24시간 관찰 미확인 |
| 2026-12-06 | NodeMCU-32S | REQ-NET-17 | 실물 | 부분 | 2026-12-06, NodeMCU-32S fw 0.3.4 + Edge ecb1058, 사용자·Claude: 허브 푸시 쪽 확인. 고치기 전 허브 push 포트 curl 첫 응답 약 3.04초 (4회), `net` push_ok 0·push_fail 16 → 드라이버 재설치 (포트 35417 → 47297, 기기가 약 1분 안에 새 포트 받음) → curl 첫 응답 0.028~0.158초 (4회), SHT45 뽑았다 꽂음 → push_ok 0 → 2, push_fail 16 그대로. 메모리 부족 상황 시험·24시간 관찰 미확인 |
| 2026-12-07 | NodeMCU-32S | REQ-UI-56 | 실물 | 부분 | 2026-12-07, NodeMCU-32S fw 0.4.0-dev (USB 장입, 주변 Wi-Fi·허브 없음), 사용자: 상태바 끔 = 회색, 켬인데 연결 불능 = 빨간 빗금 통과 ("잘 되는데"). 5d3938e 뒤 Wi-Fi·API 토큰 화면 겹침 없음, 새 문구 표시. 연결 = 초록은 미확인 |
| 2026-12-07 | NodeMCU-32S | REQ-NET-18 | 실물 | 부분 | 2026-12-07, NodeMCU-32S fw 0.4.0-dev, 사용자·PM: 화면 [켬/끔] 동작, 시리얼에서 Wi-Fi 끔 → 10초마다 하던 연결 시도 멈춤 ("[wifi] 끔 (설정)"), EN 재부팅 뒤 끔 유지. 다시 켬 → 연결 복귀·끔 상태 설정 모드는 미확인 (Wi-Fi 없음) |
| 2026-12-07 | NodeMCU-32S | REQ-NET-19 | 실물 | 부분 | 2026-12-07, NodeMCU-32S fw 0.4.0-dev, 사용자: API 토큰 화면 허브 [켬/끔]·상태 상자 문구 확인. 허브 요청 503 → 앱 오프라인, 다른 LAN 도구(RPi) 정상은 미확인 (허브 없음) |
| 2026-12-08 | Hub v3 | REQ-ST-19 | 실물 | 통과 | 드라이버 2026-12-07T15:18:28 (main 321b198), 측정기 꺼진 상태에서 앱 주변 기기 검색 → 새 기기 0개, `aqmon-manual` 없음. logcat에 `mDNS로 측정기를 못 찾음: 기기 추가 안 함`만 (사용자·PM 세션 확인) |
| 2026-12-23 | NodeMCU-32S | REQ-HW-01, REQ-HW-06 | 실물 | 부분 | 2026-12-23, 새 NodeMCU-32S `aqmon-2d70` + 새 TFT 모듈, fw 0.4.0-dev `env:esp32_st7789` (03d9039). RDDID 0xFFB38181 → 판별 불가, ST7789 고정으로 방향 정상, `AQ_TFT_INVERT_FLIP=1`로 흰 배경 → 정상, 터치 보정 뒤 동작 (사용자 "1번 반전 잘 됐고", "터치도 잘 되는걸 확인했어"). 케이스 장착 방향은 미확인, RDDID 실패 원인 미확인 (DEC-HW-26) |
| 2026-12-24 | NodeMCU-32S | REQ-SEN-10 | 실물 | 부분 | 2026-12-23~24, `aqmon-2d70` fw 0.4.0-dev `env:esp32_st7789_ota` (a9cf2ee, I2C 50kHz). 센서 3개 연결 때 NACK·CRC 오류가 이어져도 버스 복구로 계속 동작 (178초에 복구 17번), 50kHz로 오류는 줄지 않음. SEN68만 연결하면 오류 0 (사용자 "SEN68 만 연결하고 SHT45와 SCD41 은 연결 제외하니까 잘 되네."). 원인 (SHT45·SCD41 또는 W17·W18 배선) 미확인, 24시간 시험 진행 중 |
| 2026-12-25 | NodeMCU-32S | REQ-SYS-07 | 실물 | 부분 | 2026-12-24 09:34 ~ 12-25 09:26 (23시간 52분), `aqmon-2d70` fw 0.4.0-dev `env:esp32_st7789_ota` (I2C 50kHz), **SEN68 + ZE07만 연결** (SCD41·SHT45 뺌). SEN68 81,682번·ZE07 77,995번 성공, 통신 오류·버스 복구·재시작·응답 끊김 0, 남은 메모리 79.5 → 78.9KB (마지막 6~7시간 일정). 전압은 안 잼. 센서 전체 24시간 시험은 남음 (SHT45 더한 시험 12-25 09:40부터 진행 중) (사용자 "앞으로 약 24시간동안 켜둘테니, 로그를 계속 수집해서 분석해줘. 전압은 계측할 수 없는데 나머지에 대해서 오류들을 검토해줘", PM 분석 d20d053, [docs/measurements/2026-12-25-soak-24h.md](measurements/2026-12-25-soak-24h.md)) |
| 2026-12-25 | Hub v3 | REQ-ST-20 | 실물 | 통과 | 드라이버 8a4651b (12-25 09:14 허브 설치), 기기 `aqmon-2d70`. 값이 그대로인 CO 0.5·NOx 1이 SmartThings 기기 기록에 09:20:16, 09:25:15 같은 값으로 다시 기록됨 (PM 확인) |
| 2026-12-25 | Hub v3 | REQ-ST-21 | 실물 | 부분 | 드라이버 0830b3d (12-25 09:25 허브 설치), 기기 `aqmon-2d70` (SCD41 뺀 상태). 10:35 SmartThings CLI 조회: capability 목록에 `carbonDioxideMeasurement` 없음, 미세먼지·CO·HCHO·온습도·VOC·NOx·센서 상태는 남고 10:35:42까지 갱신 (PM 확인). 미확인: SCD41 다시 연결 때 칸 복귀, 프로필 바뀐 뒤 설정값·자동화 유지, 숨겨진 정확한 시각 |
| 2026-12-25 | NodeMCU-32S | REQ-UI-68 | 실물 | 통과 | `aqmon-2d70` fw 0.4.1-955b (ST7789). 사용자: 꺼진 화면 터치로 켤 때 "번쩍임은 없어졌어." 이전 화면 ILI9341은 미확인, 사용자 보고 (PM 전달) |
| 2026-12-25 | NodeMCU-32S | REQ-SEN-18 | 실물 | 부분 | `aqmon-2d70` fw 0.4.1-955b, SCD41 미연결. 사용자 '지금 청소' 3회: 세 번 모두 약 12초 뒤 측정 재개, SHT45 NACK 0·선 이상 0. 재부팅·가열 건조·SCD41 동작 미확인, 근거 기기 기록 `measurements/2026-12-25-soak-041-i2c.jsonl` (PM 분석) |
| 2026-12-25 | NodeMCU-32S | REQ-SEN-21 | 실물 | 부분 | `aqmon-2d70`. af5a957: 미연결 0x62 ping 직후 오판으로 0.5초에서 안 돌아옴 → 955b454 고침 뒤 팬 청소 때 0.5초 → 끝난 30초 뒤 60초 복귀. 실제 통신 문제 때 전환 미확인, 근거 기기 기록 `/api/i2c_log` (PM 분석) |
| 2026-12-25 | NodeMCU-32S | REQ-UI-64 | 실물 | 통과 | `aqmon-2d70` fw 0.4.1-955b, 11:57 사용자가 메뉴 재부팅 2회 "재부팅 내가 2회 수행했어. 디스플레이 확인하려구" 기록 `reset_reason` software. OTA 중 막음은 기기에서 안 해 봄 |
| 2026-12-25 | NodeMCU-32S | REQ-UI-66 | 실물 | 부분 | `aqmon-2d70` fw 0.4.1-3d5f (ST7789). 붉은 X·파란 원·초록 점·회색 점, 3d5f682로 색 뒤바뀜 고친 뒤 사용자 "화면 잘 되는 것을 확인했어" 붉은 !는 아직 못 봄 |
| 2026-12-26 | NodeMCU-32S | REQ-SYS-07 | 실물 | 부분 | 2026-12-25 12:56:39 ~ 12-26 09:10:51 (20시간 14분), `aqmon-2d70` fw 0.4.1-3d5f `env:esp32_st7789_ota` (I2C 50kHz), **SEN68 + SHT45 + ZE07** (SCD41 뺌). 30초마다 2,429회 기록 (빠짐 0): SEN68 69,323번·SHT45 36,114번·ZE07 66,147번 성공, 통신 오류·깨진 프레임·재시작·응답 끊김 0, I2C 점검 1,214회 모두 정상, 남은 메모리 74.1 → 73.6KB (4시간 뒤 일정). 24시간 전에 끝남: 사용자가 SCD41을 끼려고 전원을 끔 (사용자 2026-12-26 "이전 데이터만 가지고 데이터 분석을 마무리 하자"). 다시 켤 때 워치독 재시작 1회 (12-26 09:12, 부팅 79, 원인 미확인). 남은 것: SCD41 포함 24시간. 상세 [2026-12-26-power-soak-report.md](measurements/2026-12-26-power-soak-report.md) |
| 2026-12-26 | NodeMCU-32S | REQ-SEN-10 | 실물 | 부분 | `aqmon-2d70` fw 0.4.1-3d5f, SDA·SCL 핀 사이를 벌린 뒤 (사용자 "SDA 핀 땜 근처 핀이 SCL 쪽으로 좀 기울어 있어서 사이를 벌려둔 것 뿐이야"). 벌린 뒤 네 센서 연결 41분 (12-26 09:12~09:53, 0.4.1-3d5f), SCD41 81회 측정 성공, NACK·CRC·버스 복구·선 LOW 0 (전에는 178초에 버스 복구 17번). 유력한 원인 = 땜 자리 간헐 접촉, 확정 아님 (펌웨어·선 위치도 바뀜, 24시간 전). PM 분석 |
| 2026-12-26 | NodeMCU-32S | REQ-SEN-18 | 실물 | 부분 | `aqmon-2d70` fw 0.4.1-3d5f, SCD41 연결. 메뉴 SCD41 자가 진단 1회 (09:31) 완료, 실패 없음. 재부팅·가열 건조·공장 초기화·간격·ASC는 미확인. PM 분석 |
| 2026-12-26 | NodeMCU-32S | REQ-UI-69 | 실물 | 부분 | `aqmon-2d70` fw 0.4.1-0638 (OTA). 사용자 "순서 1,2,3,4 잘 됨.": 시작과 메뉴 상태, 중지·재시작·종료, 기록 보기 종류·순서·스와이프. 미확인: 기록이 수백 건일 때 스와이프, 삭제 (2초 누름) |
| 2026-12-26 | NodeMCU-32S | REQ-UI-70 | 실물 | 부분 | `aqmon-2d70` fw 0.4.1-0638 (OTA). 사용자: 시각 설정 열기 (순서 4). 미확인: 저장 뒤 시각, 전원을 뺀 뒤 시각 모름, 허브 우선 |
| 2026-12-26 | NodeMCU-32S | REQ-DATA-13 | 실물 | 부분 | `aqmon-2d70` fw 0.4.1-0638 (OTA). PM: OTA 재시작 두 번을 넘어 같은 회차로 이어짐, 43건을 `GET /api/log` 두 쪽으로 모두 받음 (0638db0 뒤). 미확인: 다른 장소에서 전원 넣고 사용, 가득 참 |
| 2026-12-28 | NodeMCU-32S | REQ-NET-22 | 실물 | 부분 | `aqmon-f9d0` (빵판, ILI9341) fw 0.4.1-f145 (= main b829bbd), 모두 OTA. b130 → f145: 확인 전으로 켜져 60초 뒤 확정. 확정 못 하게 만든 시험판 c78f (메모리 기준 400KB): 켠 지 3분 뒤 재시작 → f145로 복귀, `/api/info` `ota` slot app0·pending false·reverted "0.4.1-c78f+". 힙 64~66KB·최대 블록 34.8KB. 미확인: 화면 안내 상자, 한 번만 나오는지, Wi-Fi 없는 곳에서 확정, ST7789 (aqmon-2d70). [측정](measurements/2026-12-28-ota-guard-device.md) |
| 2026-12-29 | NodeMCU-32S | REQ-NET-23 | 실물 | 부분 | `aqmon-f9d0` (빵판) fw 0.4.1-ac9b (OTA 12-28 23:35), 9.0시간: PC가 약 2분마다 time.kriss.re.kr과 기기 단조 시계를 비교 (291회, 빠짐 0). 실측 −7.89 ppm ±0.04, 기기가 배운 값 −7.9 ppm (오차 2.0), 처음 배움 6.0시간, 빨리 배우기 끝 7.8시간. 재부팅·센서 통신 오류 0. 미확인: 오프라인 여러 날, 전원을 껐다 켠 뒤, 손 케이스. [측정](measurements/2026-12-29-clock-drift.md) |
| 2026-12-29 | NodeMCU-32S | REQ-SYS-07 | 실물 | 부분 | `aqmon-2d70` 손 케이스 조립 상태, fw 0.4.1-5a7d, **네 센서 (SCD41 포함)**. 12-26 14:57 ~ 12-29 08:37 **65.7시간** 연속 (부팅 89), 센서 통신 오류·센서 재시작·SDA/SCL 이상 0, 워치독·저전압 재시작 없음, 최소 여유 메모리 68.3KB, Wi-Fi 끊김 3번. 기준 대조: 가동시간 끊김 없음 충족, 메모리 여유 감소 없음은 추세 기록 없음 → 부분. 사용자 "좋아. I2C 문제는 HW 적으로 해결 된 것으로 보이네." [측정](measurements/2026-12-29-handcase-log.md) |
| 2026-12-29 | NodeMCU-32S | REQ-HW-01 | 실물 | 부분 | `aqmon-2d70` fw 0.4.1-ac9b 통합 펌웨어 `env:esp32`, 시리얼 기록에 "판별 ST7789" (0x8181 판별, 0b3419a). 화면을 눈으로 본 확인은 아직. SW PM 전달 |
| 2026-12-30 | NodeMCU-32S | REQ-SYS-07 | 실물 | 부분 | 직결 실험판 0.4.2-b813 (연결 방식 직결), 두 기기 `aqmon-2d70` 손 케이스·`aqmon-f9d0` 빵판, 12-29 20:01 ~ 12-30 14:18 **18.3시간**: 서버에 값이 안 온 가장 긴 시간 77초·67초, 재시작 2번씩 (리셋 이유 poweron, PC USB 전원으로 봄, 스스로 재연결), 센서 통신 오류 0 (06:23 뒤 7.9시간), 메모리 누수 없음 (손 케이스 약 10시간 새 최저 없음), 남는 메모리 68~75·73~74KB. 24시간 연속 아님 → 부분. 직결 자체는 REQ-NET-24 행. [측정](measurements/2026-12-30-st-direct-overnight.md) |
| 2026-12-30 | NodeMCU-32S | REQ-NET-23 | 실물 | 부분 | `aqmon-2d70` 손 케이스 직결 실험판 0.4.2-b813: NTP 표본으로 8시간 배운 값 −12.7 ppm (하루 1.1초 느림, 앞 추정 약 −3 ppm은 틀림), 빵판 `aqmon-f9d0` −7.9 ppm 유지. 미확인: 여러 날 시각 정확도, 전원을 껐다 켠 뒤. [측정](measurements/2026-12-30-st-direct-overnight.md) |
| 2026-12-30 | NodeMCU-32S | REQ-NET-24 | 실물 | 부분 | 직결 실험판 0.4.2-b813, 두 기기 (`aqmon-2d70`·`aqmon-f9d0`) 18.3시간: 서버 기록 기기마다 약 5,000건, 값이 안 온 가장 긴 시간 77초·67초 (바뀐 값만·항목마다 60초라 60초 안팎은 정상), PC USB 전원으로 재시작 2번씩 뒤 스스로 재연결. 2026-12-31 빵판 기기 메뉴로 Wi-Fi 끔·켬: 72초 응답 없음 → 약 60초에 서버에 값, 재부팅 없음, 다시 연결 때 최저 힙 41.4KB. 미확인: 공유기 자체를 껐다 켠 재연결, 여러 날. 0.5.0-9143 두 기기 OTA 확정 (SW PM 전달). [측정](measurements/2026-12-30-st-direct-overnight.md) |
| 2026-12-30 | NodeMCU-32S | REQ-NET-25 | 실물 | 부분 | 두 기기를 자동 방식으로 바꾸고 재부팅 (14:48~15:06): 30초 안에 허브 연결, 17분 50초 허브 유지, 직결 시작 0번 (10분 뒤 직결로 넘어가던 버그 6d41b9a 고침 확인). 미확인: 허브가 없어졌을 때 10분 뒤 직결로, 허브가 돌아오면 되돌아감. [측정](measurements/2026-12-30-st-direct-overnight.md) |
| 2026-12-31 | NodeMCU-32S | REQ-NET-05 | 실물 | 부분 | `aqmon-f9d0` 기기 메뉴로 Wi-Fi 끔·켬 (공유기는 그대로): 허브 방식 (자동) 약 12초 끊김 → 25초 안 허브 재연결, 직결 72초 → 약 60초에 서버, 둘 다 재부팅 없음. 미확인: 공유기 자체를 껐다 켠 재연결 (공유기는 끌 수 없음, 사용자 2026-12-30). [측정](measurements/2026-12-30-st-direct-overnight.md) |

## 이력

- 2026-12-05: 처음 만듦(doc-sync init)
- 2026-12-05: REQ-SEN-03·REQ-DATA-08·REQ-SEC-01 실물 결과 더함 (device-checklist 2026-12-05 PM 확인 절)
- 2026-12-06: fw 0.2.0 실물 결과 더함 (REQ-UI-23·25·26·50, REQ-SEN-17, REQ-DATA-09, device-checklist 2026-12-06 절)
- 2026-12-06: 같은 날 추가 확인 (REQ-UI-51·46 통과, REQ-SEN-17 재연결 예열)
- 2026-12-06: fw 0.2.1 SHT45 15ms 수정 실물 확인 (REQ-SEN-01)
- 2026-12-06: fw 0.2.1 메뉴 '화면' 분류 이동 사용자 확인 (REQ-UI-52)
- 2026-12-06: fw 0.3.0 실물 결과 (REQ-UI-53·54, REQ-DATA-09 힙)
- 2026-12-06: fw 0.3.1 실물 결과 (REQ-UI-26·51, REQ-DATA-10)
- 2026-12-06: fw 0.3.2 실물 결과 (REQ-NET-14 OTA, REQ-DATA-11 힙·워치독)
- 2026-12-06: fw 0.3.3 실물 결과 (REQ-NET-14 OTA, REQ-DATA-12 힙)
- 2026-12-06: fw 0.3.3 RAM 두 줄 사용자 확인, fw 0.3.4 실물 결과 (REQ-UI-26·55, REQ-NET-14)
- 2026-12-06: REQ-NET-17 (송신 제한 시간, 사용자 결정으로 새 REQ) 실물 결과
- 2026-12-06: Edge push 지연 수정(ecb1058) 실물 결과 (REQ-NET-17 허브 푸시)
- 2026-12-07: fw 0.4.0-dev B11 실물 결과 (REQ-UI-56, REQ-NET-18·19, Wi-Fi·허브 없는 곳)
- 2026-12-08: Edge 검색에서 빈 수동 기기 안 만듦 (REQ-ST-19, DEC-ST-06) 실물 결과
- 2026-12-23: 이번 화면 (ST7789) 기기 aqmon-2d70 실물 결과 (REQ-HW-01·06, DEC-HW-26)
- 2026-12-24: aqmon-2d70 I2C 50kHz 관찰 (REQ-SEN-10, DEC-HW-06)
- 2026-12-25: 24시간 시험 SEN68 + ZE07만 (REQ-SYS-07 부분), Edge 5분 갱신 실물 확인 (REQ-ST-20)
- 2026-12-28: OTA 자동 복구 60초 확정·3분 복귀 aqmon-f9d0 (REQ-NET-22 부분)
- 2026-12-29: 시계 밀림 배운 값 ↔ NTP 실측 (REQ-NET-23 부분), 손 케이스 네 센서 65.7시간 오류 0 (REQ-SYS-07 부분, I2C 하드웨어로 해결), 통합 펌웨어 ST7789 판별 시리얼 (REQ-HW-01 부분)
- 2026-12-30~31: 직결 (실험판 0.4.2-b813) 밤샘 18.3시간 (REQ-SYS-07 부분), 손 케이스 NTP 밀림 −12.7 ppm (REQ-NET-23 부분). 자동 방식 두 기기 허브 17분 50초 유지·직결 시작 0, 빵판 직결 Wi-Fi 72초 끊김 → 약 60초 재연결, 허브 방식 Wi-Fi 12초 끊김 → 25초 안 재연결 (기기 메뉴로 Wi-Fi 끔·켬). 직결·연결 방식 요구사항은 사용자 확인 전이라 표 행 없음. 0.5.0-9143 두 기기 OTA 확정 (SW PM 전달). 확인 안 함: 허브가 없어졌을 때 자동 → 직결과 되돌아오기, 공유기 자체를 껐다 켠 재연결, 여러 날 시각 정확도
- 2026-12-31: 요구사항 승인 (사용자 "넣어 주세요") 뒤 REQ-NET-24·25 (부분)·REQ-NET-05 (부분, 메뉴로 Wi-Fi 끔·켬) 행 더함. 앞 줄의 "표 행 없음"은 그때 사실
- 2026-12-25: Edge 오래된 값 숨김 CO2 칸 사라짐 (REQ-ST-21 부분)
- 2026-12-25: 켤 때 번쩍임 없음 (REQ-UI-68, ST7789), 메뉴 팬 지금 청소 3회 (REQ-SEN-18 부분), I2C 점검 60초 복귀 (REQ-SEN-21 부분, 955b454 뒤)
- 2026-12-25: 이번 ST7789 모듈 J1 열림·TFT VCC = NodeMCU VIN (5V) 확인 (사용자, DEC-PWR-07. 12-05 확인은 어느 화면이었는지 기록 없음. REQ-PWR-01은 조립 전이라 기록 표 행 없음), 화면 켜짐·꺼짐 전류 (DES-HW-05)
- 2026-12-25: 메뉴 재부팅 2회 (REQ-UI-64), 갱신 신호 새 모양 (REQ-UI-66 부분, 0.4.1-3d5f)
- 2026-12-26: 24시간 시험 SEN68 + SHT45 + ZE07 20시간 14분 오류 0 (REQ-SYS-07 부분, SCD41 빼고, 다시 켤 때 워치독 재시작 1회 원인 미확인)
- 2026-12-26: 손으로 만든 측정기 사진 (사용자, HW PM 확인, 도면 b75cc98). 수용 기준을 잰 것이 아니라 표 행은 안 더함. 확인: SHT45·SEN6x 보드 세운 배치 (DEC-HW-27), QT 연결 (레인 → SHT45 위·SEN6x 보드 위, SHT45 아래 → SCD41), SCD41 모듈 글자 GND (사각)·VDD·SCL·SDA대로 납땜. 확인 못 함: QT① 레인 칸 번호, 접은 상태, 감은 선 두께 (SEN68 면 B·ZE07 캔 둘레)
- 2026-12-26: SDA·SCL 핀 사이 벌린 뒤 네 센서 41분 I2C 오류 0 (REQ-SEN-10 부분, 원인 후보 땜 자리), SCD41 자가 진단 1회 (REQ-SEN-18 부분)
- 2026-12-26: 점검 기록·기록 보기·시각 설정 0.4.1-0638 (REQ-UI-69·70, REQ-DATA-13 부분)
