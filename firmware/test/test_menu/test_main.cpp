// 화면·메뉴 상태 머신(터치), 그래프 이력 단위 테스트 (native): pio test -e native -f test_menu
// 시험은 주제별 파일에 (menu_test_util.h의 목록)
#include "menu_test_util.h"

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  runNavigationTests();
  runGraphTests();
  runNetTests();
  runSensorPageTests();
  runAdjustPageTests();
  runSystemPageTests();
  runClockLogPageTests();
  return UNITY_END();
}
