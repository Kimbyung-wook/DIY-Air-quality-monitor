// OTA 안내 상자 (백로그 B10, 0.3.4): OTA 중엔 loop가 ArduinoOTA.handle() 안에서 막혀 화면이 멈춤 →
// OTA 콜백(onStart/onProgress/onEnd/onError)에서 이 함수로 화면(g_lcd)에 바로 그림. 캔버스(스프라이트)를 거치지 않음
//
// 부르는 쪽 (main.cpp, 드라이버 세션):
//   onStart    : 화면이 꺼져 있으면 먼저 깨우기 (g_lcd.wakeup() + setBacklight(255), 백라이트 캐시를 맞추려고 main의 setBacklight로)
//                → drawOtaBox(g_lcd, OtaPhase::Start, 0)
//   onProgress : drawOtaBox(g_lcd, OtaPhase::Progress, done * 100 / total)  (10% 단위가 바뀔 때만 실제로 그림, 나머지는 바로 반환)
//   onEnd      : drawOtaBox(g_lcd, OtaPhase::Done, 100)  ("재부팅 중", 곧 재부팅)
//   onError    : drawOtaBox(g_lcd, OtaPhase::Failed, 0, err) (err = ArduinoOTA ota_error_t 0~4) → 1.5초쯤 기다린 뒤 다음 loop에서 화면 전체 다시 그리기 (g_dirty = true).
//                화면을 깨웠었다면 꺼짐 시간은 평소 규칙대로 (마지막 입력 기준)
// 한 번 그리기는 상자 영역만 (수 ms). Wi-Fi 수신 버퍼가 밀리지 않게 진행은 10% 단위로만
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

namespace screen {

enum class OtaPhase : uint8_t {
  Start,     // "펌웨어 업데이트 중" + 빈 막대
  Progress,  // 막대·% (10% 단위)
  Done,      // 100% + "재부팅 중"
  Failed,    // "업데이트 실패" (부르는 쪽이 잠깐 뒤 원래 화면 복귀)
};

// lcd = 화면 장치 (g_lcd). 색을 565로 주므로 화면 버퍼(4비트 팔레트)에는 쓰지 말 것. percent 0~100 (범위 밖은 자름).
// err = Failed일 때 오류 번호 (ArduinoOTA ota_error_t: 0 인증 · 1 시작 · 2 연결 · 3 수신 · 4 마무리, 그 밖 번호만). 다른 단계에선 무시
// 호출 안에서 바로 그림 (OTA 중엔 loop가 멈춰 다음 화면 갱신을 기다리면 안 보임). 진행은 10% 단위라 최대 약 12번, 한 번 수 ms
// 실제로 그렸으면 true (Progress에서 10% 단위가 그대로면 false)
bool drawOtaBox(lgfx::LovyanGFX& lcd, OtaPhase phase, int percent, int err = 0);

}  // namespace screen
