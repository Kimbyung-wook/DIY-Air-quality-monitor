-- 기기에 저장하는 필드 이름과, 그 필드·설정에서 읽는 주소·토큰.
-- 필드 이름은 바꾸지 말 것: 허브에 영구 저장된 값(IP, 받은 토큰 등)을 잃어 기기를 다시 연결해야 함

local convert = require "aq.convert"

local M = {}

M.F = {
  IP = "aq_ip", PORT = "aq_port",
  CHECKED = "aq_checked_addr",         -- /api/info로 장비 ID를 확인한 "ip:port" (바뀌면 다시 확인)
  TIMER = "aq_timer", FAILS = "aq_fails",
  SUB_KEY = "aq_sub_key", SUB_AT = "aq_sub_at",
  PAIRED = "aq_paired_token",          -- /api/pair로 받은 토큰 (persist, REQ-ST-16)
  WARNED = "aq_warned_token",          -- 토큰 없음 안내 로그를 이미 남김
  PAIR_NEXT = "aq_pair_next",          -- 다음 허브 연결 시도 가능 시각 (os.time)
  PAIR_NOTED = "aq_pair_noted",        -- 예전 펌웨어 안내 로그를 이미 남김
  UPTIME = "aq_uptime",                -- 지난 폴링의 장치 uptime_s (줄면 재시작)
  FORCE_AT = "aq_force_sub_at",        -- 마지막 강제 재구독 시각
  LAST_EV = "aq_last_ev",              -- capability·속성별 마지막 값·변화 시각 (aq.refresh, 메모리만)
  MISSING = "aq_missing",              -- 묶음별 null 시작 시각 (aq.presence, 바뀔 때만 persist)
  PROFILE_REQ = "aq_profile_req",      -- 마지막 프로필 바꾸기 요청 { name, at } (메모리만)
  PROFILE_SEEN = "aq_profile_seen",    -- 지난번 본 프로필 이름 (바뀌면 바로 폴링)
}

local F = M.F

-- preference IP가 있으면 그것, 없으면 mDNS로 찾은 값
function M.address(device)
  local ip, port = convert.parse_host_port(device.preferences.deviceIp, 80)
  if ip then return ip, port end
  return device:get_field(F.IP), device:get_field(F.PORT) or 80
end

local function pref_token(device)
  local t = device.preferences.apiToken
  if type(t) == "string" then t = t:match("^%s*(.-)%s*$") end
  if t == "" then return nil end
  return t
end

-- 실제로 쓰는 토큰 (REQ-ST-16): preference가 있으면 그것, 없으면 허브 연결로 받은 토큰.
-- 두 번째 값: "pref" / "paired" / nil
function M.token(device)
  local t = pref_token(device)
  if t then return t, "pref" end
  local p = device:get_field(F.PAIRED)
  if type(p) == "string" and p ~= "" then return p, "paired" end
  return nil
end

return M
