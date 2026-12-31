// 화면 (main.cpp에서 분리, 리팩토링 2단계): 다시 그리기·백라이트·화면 켜고 끄기·값 갱신 점·OTA 안내 상자·되돌림 안내.
// 이 모듈이 주인인 것: 다시 그림 표시(dirty), 패널 깨어 있음·백라이트 값·켜기 램프, OTA 실패 상자 유지, 기기 정보 화면 값, 기록 보기 쪽.
//   loop: screenUpdate(now) (맨 끝). 상태가 바뀌면 어디서든 screenMarkDirty()
//   루프가 막히는 경로(OTA 콜백·터치 보정)에서 화면 켜기: screenWakeAndShowBlocking(draw)
//     깨움 → draw로 그림 → 패널 안정(120ms) → 백라이트. 이미 켜져 있으면 그리기만. 평소 화면은 screenUpdate가 램프로 같은 순서를 막지 않고 함
#pragma once

#include <stdint.h>

#include "net/net.h"

namespace app {

void screenBegin();  // setup: 전체 화면 버퍼 (4비트 16색 38.4KB, 실패하면 화면 안 그림)
void screenUpdate(uint32_t now);
void screenMarkDirty();
// 백라이트: 값이 바뀔 때만 보냄 (D7, 화면을 그릴 때마다 PWM을 다시 쓰지 않음)
void screenSetBacklight(uint8_t v);
// OTA 안내 상자 (B10, 0.3.4): net의 OTA 콜백 안에서 LCD에 바로 그림 (screen::drawOtaBox). 실패 상자는 1.5초 둔 뒤 원래 화면
void screenOta(netio::OtaEvent ev, int percent, int error);
// OTA 되돌림 안내 (사용자 2026-12-28): 되돌아온 뒤 첫 부팅에 한 번, 누르면 닫힘 (nullptr). nullptr = 없음
void screenSetRevertNotice(const char* version);
const char* screenRevertNotice();

bool screenWakeForBlocking();               // 꺼져 있었으면 깨우고 true
void screenShowAfterBlocking(bool was_off);  // 안정 시간 → 백라이트 다 켬
template <typename Draw>
void screenWakeAndShowBlocking(Draw draw) {
  const bool was_off = screenWakeForBlocking();
  draw();
  screenShowAfterBlocking(was_off);
}

}  // namespace app
