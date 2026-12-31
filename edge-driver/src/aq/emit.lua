-- 값을 SmartThings 이벤트로 보내기 + 1시간 넘게 보고되지 않은 묶음 숨기기.
-- 판단은 aq.refresh(5분 갱신, DEC-ST-07)와 aq.presence(숨기기, DEC-ST-08), 여기는 기기에 적용만

local capabilities = require "st.capabilities"
local log = require "log"
local custom = require "aq.custom"
local refresh = require "aq.refresh"
local presence = require "aq.presence"
local store = require "aq.store"

local F = store.F
-- 숨김 프로필 바꾸기 요청을 같은 내용으로 다시 보내는 간격 (안 바뀌었으면 실패로 보고 다시, aq.presence)
local PROFILE_RETRY_S = 600

local M = {}

local function cap_of(id)
  local ok, cap = pcall(function() return capabilities[custom.resolve(id)] end)
  if ok then return cap end
  return nil
end

-- 지금 프로필에 이 capability가 있는지 (숨김 프로필이면 없음). 확인할 수 없으면 있다고 봄
local function supports(device, cap_id)
  if type(device.supports_capability_by_id) ~= "function" then return true end
  local ok, yes = pcall(device.supports_capability_by_id, device, custom.resolve(cap_id))
  return not ok or yes ~= false
end

local warned_missing = {}
-- 값이 그대로여도 5분(refresh.REFRESH_S)마다 state_change = true로 보내 앱 갱신 시각이 멈추지 않게
function M.all(device, events)
  local last = device:get_field(F.LAST_EV)
  if not last then
    last = {}
    device:set_field(F.LAST_EV, last)
  end
  local now = os.time()
  for _, e in ipairs(events) do
    local cap = cap_of(e.cap)
    local attr = cap and cap[e.attr]
    if attr and not supports(device, e.cap) then
      -- 숨긴 묶음: 보내지 않고, 다시 보일 때 첫 값에 state_change를 붙이게 (aq.presence)
      refresh.mark_pending(last, e.cap, e.attr)
    elseif attr then
      local arg = { value = e.value }
      if e.unit then arg.unit = e.unit end
      local meta = refresh.force(last, e.cap, e.attr, e.value, e.unit, now) and { state_change = true } or nil
      local ok, err = pcall(function() device:emit_event(attr(arg, meta)) end)
      if not ok then log.warn(string.format("[aq] %s.%s 이벤트 실패: %s", e.cap, e.attr, tostring(err))) end
    elseif not warned_missing[e.cap] then
      warned_missing[e.cap] = true
      log.warn("[aq] capability 없음 (커스텀 등록·네임스페이스 확인): " .. custom.resolve(e.cap))
    end
  end
end

function M.status_text(device, text)
  M.all(device, { { cap = "custom.sensorStatus", attr = "summary", value = text } })
end

-- 지금 프로필 이름: 묶음마다 첫 capability가 있는지로 판단
function M.current_profile(device)
  local h = {}
  for _, g in ipairs(presence.GROUPS) do
    if not supports(device, g.caps[1]) then h[g.id] = true end
  end
  return presence.profile_name(h)
end

-- 폴링 성공 때만 부름 (기기 전체가 응답하지 않으면 지금처럼 오프라인, 숨기지 않음)
function M.update_presence(device, doc)
  local now = os.time()
  local missing = device:get_field(F.MISSING)
  if type(missing) ~= "table" then missing = {} end
  if presence.update(missing, doc, now) then
    device:set_field(F.MISSING, missing, { persist = true }) -- 시작·끝에만 저장
  end
  local want = presence.profile_name(presence.hidden(missing, now))
  local cur = M.current_profile(device)
  if not presence.should_request(cur, want, device:get_field(F.PROFILE_REQ), now, PROFILE_RETRY_S) then return end
  device:set_field(F.PROFILE_REQ, { name = want, at = now })
  log.info(string.format("[aq] 프로필 %s → %s (1시간 넘게 보고 없는 값 숨김/다시 보임)", cur, want))
  local ok, err = pcall(function() device:try_update_metadata({ profile = want }) end)
  if not ok then log.warn("[aq] 프로필 바꾸기 실패 (나중에 다시): " .. tostring(err)) end
end

return M
