// 메뉴 › 센서 › 센서 기능 (0.4.1, 사용자 2026-12-25): 목록 줄·막힘 판정·상태 문구. 하드웨어 무관, native 시험 test_menu.
// 입력은 sensors::FunctionsView (main이 SensorHub에서 채움). 실행 요청은 ui::Action{RunSensorAction, sensor}로 나감
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "sensor_actions.h"
#include "snapshot.h"  // TempSource

namespace ui {

// 목록 줄 순서 (센서별: SEN68 2줄, SHT45 1줄, SCD41 4줄). layout::kFnGroupFirst·Page 순서와 같아야 함 (menu.h static_assert)
enum class FnRow : uint8_t { FanClean, Sen68Reset, Sht45Heat, SelfTest, Interval, Asc, FactoryReset, kCount };
constexpr int kFnRowCount = static_cast<int>(FnRow::kCount);

const char* fnRowLabel(FnRow r);                 // 목록 이름 = 하위 화면 제목
const char* fnGroupLabel(int group);             // 머리줄: SEN68·SHT45·SCD41
sensors::Action fnRowAction(FnRow r);            // 그 화면에서 실행하는 동작 (설정만 있는 줄은 None)

// 센서가 응답하는지 (줄을 흐리게 할지)
bool fnPresent(const sensors::FunctionsView& v, FnRow r);
// 줄을 눌러 들어갈 수 있는지: 센서 응답 있음, 또는 그 줄의 동작이 진행 중 (재부팅 중에는 잠깐 응답이 없음)
bool fnRowEnabled(const sensors::FunctionsView& v, FnRow r);
// [실행] 2초 누름을 받을지: available이고 진행 중인 동작이 없을 때만
bool fnCanRun(const sensors::FunctionsView& v, sensors::Action a);

const char* fanStateLabel(sensors::FanState s);  // 정상·속도 이상·멈춤·청소 중·모름

enum class FnTone : uint8_t { None, Busy, Good, Bad };
// 이 줄 동작의 진행·결과 한 줄. 보일 것이 없으면 None (buf = "")
//   진행 중 / 성공·실패 / 자가 진단은 정상·이상(센서가 준 값) / 가열 건조는 끝난 뒤 남은 시간 "남은 시간 4:32"
FnTone formatFnStatus(char* buf, size_t n, const sensors::FunctionsView& v, FnRow r);
// 버튼이 막힌 까닭. 막히지 않았거나 이 줄의 동작이 진행 중이면 nullptr
const char* fnBlockedText(const sensors::FunctionsView& v, FnRow r);

// 가열 건조 5분 동안 온습도를 어떻게 보이는지 (문구는 사용자가 정함, 2026-12-25).
//   mode = 온습도 출처 설정, source·usable = SHT45를 '없음'으로 놓고 bridge::pickTemperature를 부른 결과의 출처와 값이 있는지
struct HeatNote {
  const char* line1;
  const char* line2;  // nullptr = 한 줄
};
HeatNote heatDryNote(uint8_t mode, TempSource source, bool usable);

// 현지 날짜·시각 "12-24 03:10". epoch 0이면 "모름"
void formatLocalDateTime(char* buf, size_t n, uint32_t epoch, int tz_offset_min);

}  // namespace ui
