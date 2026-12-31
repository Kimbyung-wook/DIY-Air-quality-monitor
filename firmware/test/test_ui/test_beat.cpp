// 값 갱신 점, 센서 오류 글자
#include <cstring>
#include <initializer_list>

#include "heartbeat.h"
#include "readings.h"
#include "ui_logic.h"
#include "ui_test_util.h"

namespace {

// 값 갱신 신호 (사용자 2026-12-25): 새로 읽은 순간만 0.3초 초록, 값을 못 내면 붉은 X, 기다림·예열·멈춤은 회색
ui::BeatIn okIn(uint32_t updated, uint32_t held_end = 0, bool held = false) {
  ui::BeatIn in;
  in.updated_ms = updated;
  in.state = ui::SensorState::Ok;
  in.held = held;
  in.held_end_ms = held_end;
  return in;
}

}  // namespace

void test_beat_state() {
  using ui::Beat;
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(10000), 10000, 1000));
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(10000), 10299, 1000));
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000), 10300, 1000));
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000), 15000, 1000));   // 1초 주기: 최소 5초까지는 기다림
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(10000), 15001, 1000));  // 값 멈춤 = 붉은 !
  // SCD41 저전력 30초: 90초까지 회색
  const uint32_t scd = ui::beatPeriodMs(ui::kScd41);
  TEST_ASSERT_EQUAL(30000u, scd);
  TEST_ASSERT_EQUAL(5000u, ui::beatPeriodMs(ui::kScd41, false));
  TEST_ASSERT_EQUAL(90000u, ui::beatStaleMs(ui::beatPeriodMs(ui::kSht45, true, 30000)));  // 측정 설정 30초
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(1000), 91000, scd));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(1000), 91001, scd));
  TEST_ASSERT_EQUAL(6000u, ui::beatStaleMs(ui::beatPeriodMs(ui::kSht45)));  // 2초 × 3
  // millis 넘침 (49.7일): 넘기 직전 읽음 → 넘은 뒤에도 방금 읽은 것으로
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(0xFFFFFF00u), 0x00000010u, 1000));
  // Ok인데 아직 값 없음: 준비 중 (파란 테두리)
  TEST_ASSERT_EQUAL(Beat::Warm, ui::beatJudge(okIn(0), 50000, 1000));
}

// 상태별 모양: 없음 X · 오류 ! · 예열·켠 직후 파란 테두리 (새 값이면 밝게)
void test_beat_down_and_wait() {
  using ui::Beat;
  ui::BeatIn in;
  in.state = ui::SensorState::Missing;
  in.settled = false;  // 부팅 뒤 10초 전: 드라이버가 아직 첫 초기화 중 → 준비 중
  TEST_ASSERT_EQUAL(Beat::Warm, ui::beatJudge(in, 3000, 1000));
  in.settled = true;   // SCD41 미연결 (지금 기기)
  TEST_ASSERT_EQUAL(Beat::Missing, ui::beatJudge(in, 12000, 30000));
  in.state = ui::SensorState::Error;  // 오류: 부팅 직후라도 !, 방금 읽은 값이 있어도 ! (SEN68 상태 비트 오류는 값 유지)
  in.settled = false;
  in.updated_ms = 2000;
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(in, 5000, 1000));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(in, 2100, 1000));
  in.state = ui::SensorState::Warmup;  // 예열: 첫 값 전 어두운 파랑 테두리
  in.updated_ms = 0;
  TEST_ASSERT_EQUAL(Beat::Warm, ui::beatJudge(in, 40000, 30000));
  in.updated_ms = 39900;               // 예열 중 방금 새 값 → 밝은 파랑 테두리
  TEST_ASSERT_EQUAL(Beat::WarmFlash, ui::beatJudge(in, 40000, 1000));
  TEST_ASSERT_EQUAL(Beat::Warm, ui::beatJudge(in, 40300, 1000));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(in, 39900 + 5001, 1000));  // 예열 중 읽기가 끊김 → !
  ui::BeatSettle s;
  TEST_ASSERT_FALSE(s.update(9999));
  TEST_ASSERT_TRUE(s.update(10000));
  TEST_ASSERT_TRUE(s.update(5));  // millis가 넘쳐도 그대로
  // 일부러 멈춘 동안은 예열·오류여도 회색 점 (SEN68 재부팅 중 예열로 바뀌어도)
  in.held = true;
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(in, 200000, 1000));
  in.state = ui::SensorState::Error;
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(in, 200000, 1000));
}

// 오류 종류 고정 문구: 원인별·SEN68 비트 우선순위·값 멈춤·정상이면 없음
void test_fault_text() {
  using ui::Beat;
  using ui::FaultKind;
  using ui::SensorState;
  TEST_ASSERT_EQUAL_STRING("응답 없음", ui::faultText(SensorState::Error, FaultKind::Nack, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("CRC 오류", ui::faultText(SensorState::Error, FaultKind::Crc, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("시간 초과", ui::faultText(SensorState::Error, FaultKind::Timeout, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("신호 없음", ui::faultText(SensorState::Error, FaultKind::NoSignal, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("수신 오류", ui::faultText(SensorState::Error, FaultKind::BadData, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("오류", ui::faultText(SensorState::Error, FaultKind::None, 0, Beat::Fault));
  // SEN68 상태 비트: 팬 오류(4)가 가장 먼저, 그다음 PM(11)·가스(7)·HCHO(10)·온습도(6)·팬 속도(21)
  const uint32_t all = (1ul << 4) | (1ul << 6) | (1ul << 7) | (1ul << 10) | (1ul << 11) | (1ul << 21);
  TEST_ASSERT_EQUAL_STRING("팬 오류", ui::faultText(SensorState::Error, FaultKind::Status, all, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("PM 오류", ui::faultText(SensorState::Error, FaultKind::Status, all & ~(1ul << 4), Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("가스 오류", ui::faultText(SensorState::Error, FaultKind::Status, (1ul << 7) | (1ul << 6), Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("HCHO 오류", ui::faultText(SensorState::Error, FaultKind::Status, 1ul << 10, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("온습도 오류", ui::faultText(SensorState::Error, FaultKind::Status, 1ul << 6, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("팬 속도 이상", ui::faultText(SensorState::Error, FaultKind::Status, 1ul << 21, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("상태 오류", ui::faultText(SensorState::Error, FaultKind::Status, 1ul << 9, Beat::Fault));
  // 정상·예열인데 값 멈춤
  TEST_ASSERT_EQUAL_STRING("값 멈춤", ui::faultText(SensorState::Ok, FaultKind::None, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("값 멈춤", ui::faultText(SensorState::Warmup, FaultKind::None, 0, Beat::Fault));
  // 정상으로 돌아오면 사라짐, 없음은 문구 없음 (X·"응답 없음"이 따로)
  TEST_ASSERT_NULL(ui::faultText(SensorState::Ok, FaultKind::None, 0, Beat::Idle));
  TEST_ASSERT_NULL(ui::faultText(SensorState::Missing, FaultKind::None, 0, Beat::Missing));
  // 글자 폭: I2C 스캔 오른쪽 자리 (이름 끝 약 x 115 ~ 228) 안
  for (const char* t : {"온습도 오류", "HCHO 오류", "가스 오류", "수신 오류"})
    if (textWidthPx(t, 14) > 108) TEST_FAIL_MESSAGE(t);
  // 센서 값 화면 머리줄: 점 + 알약 (x 16, 폭 = 글자 + 14) + 6 ~ 오른쪽 끝 234 안 (센서별로 나올 수 있는 문구)
  struct Head { const char* pill; std::initializer_list<const char*> texts; };
  const Head heads[] = {
      {"SEN68 · I2C 0x6B", {"팬 오류", "PM 오류", "가스 오류", "HCHO 오류", "온습도 오류", "팬 속도 이상", "상태 오류",
                            "응답 없음", "CRC 오류", "시간 초과", "값 멈춤"}},
      {"SCD41 · I2C 0x62", {"응답 없음", "CRC 오류", "시간 초과", "값 멈춤"}},
      {"SHT45 · I2C 0x44", {"응답 없음", "CRC 오류", "시간 초과", "값 멈춤"}},
      {"ZE07-CO · UART1", {"신호 없음", "수신 오류", "값 멈춤"}},
  };
  for (const Head& h : heads)
    for (const char* t : h.texts)
      if (16 + textWidthPx(h.pill, 14) + 14 + 6 + textWidthPx(t, 14) > 234) TEST_FAIL_MESSAGE(t);
}

// 일부러 멈춤 (SEN68 팬 청소·재부팅, SHT45 가열 뒤, SCD41 동작): 멈춘 동안 회색, 끝난 뒤부터 멈춤 기준을 다시 셈
void test_beat_held_fan_clean() {
  using ui::Beat;
  // 마지막 읽기 10000, 멈춤 10500~22500
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000, 0, true), 20000, 1000));  // 멈춤 중: 10초 지나도 회색
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000, 22500), 22500, 1000));    // 끝난 순간
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000, 22500), 27500, 1000));    // 끝난 뒤 5초까지
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(10000, 22500), 27501, 1000));
  // 멈춘 뒤 새 값이 오면 그 값부터 (예전 끝 시각은 무시)
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(23000, 22500), 23100, 1000));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(23000, 22500), 28001, 1000));
  // 멈춤 중에도 새 값을 읽으면 깜빡임
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(20000, 0, true), 20100, 1000));
  // SHT45 가열 뒤 5분: 값을 안 쓰는 동안 회색, 끝난 뒤 6초 넘게 새 값 없으면 !
  const uint32_t sht = ui::beatPeriodMs(ui::kSht45);
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(1000, 0, true), 1000 + 300000, sht));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(1000, 301000), 301000 + 6001, sht));
  // 멈춤 끝 기억
  ui::BeatHold h;
  bool held[ui::kSensorCount] = {};
  held[ui::kScd41] = true;
  h.update(held, 5000);
  TEST_ASSERT_EQUAL_UINT32(0, h.end_ms[ui::kScd41]);
  held[ui::kScd41] = false;
  h.update(held, 7000);
  TEST_ASSERT_EQUAL_UINT32(7000, h.end_ms[ui::kScd41]);
  h.update(held, 9000);
  TEST_ASSERT_EQUAL_UINT32(7000, h.end_ms[ui::kScd41]);
  TEST_ASSERT_EQUAL_UINT32(0, h.end_ms[ui::kSen68]);
}

void test_item_sensor() {
  TEST_ASSERT_EQUAL(ui::kSen68, ui::itemSensor(ui::kPm25, ui::TempSource::Sht45));
  TEST_ASSERT_EQUAL(ui::kSen68, ui::itemSensor(ui::kHcho, ui::TempSource::Sht45));
  TEST_ASSERT_EQUAL(ui::kScd41, ui::itemSensor(ui::kCo2, ui::TempSource::Sht45));
  TEST_ASSERT_EQUAL(ui::kZe07, ui::itemSensor(ui::kCo, ui::TempSource::Sht45));
  // 온습도는 지금 출처를 따라감
  TEST_ASSERT_EQUAL(ui::kSht45, ui::itemSensor(ui::kTemp, ui::TempSource::Sht45));
  TEST_ASSERT_EQUAL(ui::kSen68, ui::itemSensor(ui::kRh, ui::TempSource::Sen68));
  TEST_ASSERT_EQUAL(ui::kScd41, ui::itemSensor(ui::kTemp, ui::TempSource::Scd41));
  TEST_ASSERT_EQUAL(ui::kSht45, ui::itemSensor(ui::kTemp, ui::TempSource::None));
  TEST_ASSERT_EQUAL(-1, ui::itemSensor(ui::kItemCount, ui::TempSource::Sht45));
}

void runBeatTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_beat_state);
  RUN_TEST(test_beat_down_and_wait);
  RUN_TEST(test_fault_text);
  RUN_TEST(test_item_sensor);
  RUN_TEST(test_beat_held_fan_clean);
}
