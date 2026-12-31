// 화면 표시 로직 단위 테스트 (native): pio test -e native
// 시험은 주제별 파일에 (ui_test_util.h의 목록)
#include "ui_test_util.h"

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  runBeatTests();
  runAlertTests();
  runScreenTests();
  runFormatTests();
  runLinkTests();
  runGraphScaleTests();
  runClockLogTests();
  return UNITY_END();
}
