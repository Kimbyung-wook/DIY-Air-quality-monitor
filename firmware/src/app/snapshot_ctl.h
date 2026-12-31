// 스냅샷·그래프 기록·경고 단계 (main.cpp에서 분리, 리팩토링 2단계). 이 모듈이 주인인 것:
//   스냅샷 (1초에 한 번만 만들어 기록·경고 단계·화면·API·직결이 같이 씀, D7. 만드는 곳은 refreshSnapshot 하나)
//   그래프 기록 Recorder (점 버퍼 IRAM 먼저), 경고 단계 LevelTracker, 보정 전 값 (app::uncorrected), 여유 힙 24시간 최소·최대
// 화면용 screenSnapshot = 실제 값 + 데모 값(AQ_DEMO_VALUES, 응답 없는 센서 자리) + 설정 모드 AP 비밀번호 (화면에만, API에는 안 나감)
#pragma once

#include <stdint.h>

#include "alert.h"
#include "graph_history.h"
#include "snapshot.h"

namespace app {

// setup: 그래프 기록 만들기 + LittleFS에서 1시간·24시간 복원 (storage::historyBegin도 여기서)
void recorderBegin();
hist::Recorder* recorder();  // nullptr = 할당 실패
uint32_t recorderIramBytes();  // 점 버퍼 중 IRAM에 잡힌 바이트 (/api/info)
const ui::LevelTracker& levels();

// 1초 안이면 같은 스냅샷. force = 바로 새로 (기록 표본, 누르는 중이 아닐 때 상태가 바뀌어 다시 그릴 때)
const ui::Snapshot& refreshSnapshot(uint32_t now, bool force);
const ui::Snapshot& lastSnapshot();  // 마지막으로 만든 것 (만들지 않음)
ui::Snapshot collectForApi(uint32_t now);  // ApiBackend::CollectFn
void screenSnapshot(const ui::Snapshot& real, ui::Snapshot* out);

// loop: 1초마다 그래프 기록 표본·경고 단계·FRC 결과 로그
void sampleHistory(uint32_t now);
// loop: 팬 세정 기록 저장 (세정 직후, 일시를 거꾸로 채웠을 때, 가동 1시간마다. REQ-SEN-15)
void saveFanCleanIfDue();

}  // namespace app
