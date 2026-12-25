-- 값이 그대로여도 일정 시간마다 앱에 "갱신"으로 보이게 하는 판단 (순수 로직, 2026-12-25 사용자 "5분마다 갱신").
-- SmartThings는 같은 값의 이벤트를 상태 변화로 치지 않아 앱의 갱신 시각이 멈춰 보임
-- (CO·NOx처럼 하루 종일 같은 값). 같은 값이 REFRESH_S 넘게 이어지면 그 이벤트에 state_change = true를 붙임
-- (이벤트 metadata, developer.smartthings.com/docs/edge-device-drivers/capabilities.html#state-change).
--
-- 기록(state)은 capability·속성별: { value, unit, at = 마지막으로 "변화"를 보낸 시각 }
--   - 처음(드라이버 재시작 뒤): 표시 없이 보내고 시각만 기록 (플랫폼은 옛 값을 알고 있음)
--   - 값·단위가 바뀜: 지금처럼 그냥 보냄 (플랫폼이 변화로 침), 시각 갱신
--   - 같은 값, REFRESH_S 안: 지금처럼 표시 없이 보냄
--   - 같은 값, REFRESH_S 이상 지남: state_change = true, 시각 갱신 (폴링 주기가 더 길면 폴링마다)
--   - 시계가 뒤로 감: 표시 없이 보내고 시각을 지금으로
--   - 숨겼다 다시 보임(mark_pending): 첫 전송에 state_change = true
-- 값이 없는(null) 항목은 convert가 이벤트를 만들지 않으므로 여기 오지 않음 (REQ-ST-08)

local M = {}

M.REFRESH_S = 300

-- 5분 갱신에서 빼는 것: 상태 문구는 측정값이 아니고, 되풀이하면 상태 알림 자동화가 다시 돌 수 있음
M.EXEMPT = { ["custom.sensorStatus"] = true }

-- 반환: true면 state_change = true를 붙여 보냄
function M.force(state, cap, attr, value, unit, now)
  if M.EXEMPT[cap] then return false end
  local key = cap .. "." .. attr
  local rec = state[key]
  if rec and rec.pending then -- 숨겼다 다시 보이는 첫 값: 같은 값이어도 앱에 확실히 들어가게
    state[key] = { value = value, unit = unit, at = now }
    return true
  end
  if not rec or rec.value ~= value or rec.unit ~= unit or now < rec.at then
    state[key] = { value = value, unit = unit, at = now }
    return false
  end
  if now - rec.at >= M.REFRESH_S then
    rec.at = now
    return true
  end
  return false
end

-- 숨긴 동안 못 보낸 값: 다시 보일 때 첫 전송에 state_change를 붙이게 표시 (aq.presence)
function M.mark_pending(state, cap, attr)
  if M.EXEMPT[cap] then return end
  state[cap .. "." .. attr] = { pending = true }
end

return M
