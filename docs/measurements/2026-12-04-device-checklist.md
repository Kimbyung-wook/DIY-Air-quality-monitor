# 펌웨어 리팩토링: 기기에서 확인할 항목 (2026-12-04~)

리팩토링 단계마다 native 시험·빌드로 확인할 수 없는 것, 본 기기(NodeMCU-32S, env:esp32)에 올려야 알 수 있는 것을 모은다.
확인하면 줄 앞을 `[x]`로 바꾸고 날짜·결과를 적는다.

## B 안전망 시험

- 펌웨어 코드 변화 없음 (시험·static_assert만). 기기 확인 항목 없음
- 참고: `/api/info` 최악 크기 여유(1717 B)는 native(ArduinoJson 7.4.3, PC)에서 잰 값. ESP32도 같은 라이브러리라 같을 것으로 보지만 실기 응답 길이는 미확인

## C1 board.h

- 7개 env(esp32·esp32s3·esp32_i2cscan·esp32_tfttest·nodemcu·i2cscan·tfttest)의 코드·데이터 섹션이 리팩토링 전과 바이트 단위로 같음 → 동작 변화 없음. 기기 확인 항목 없음
