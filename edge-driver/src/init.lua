-- DIY 공기질 측정기 (ESP32-S3) SmartThings Edge LAN 드라이버
-- 기준: docs/spec/design.md DES-ST-01~04 (REQ-ST-01~14), docs/edge/
--   검색: mDNS _aqmon._tcp (실패 시 preference IP)
--   폴링: GET /api/status (기본 30초)
--   이벤트: 허브에 TCP 서버를 열고 POST /api/subscribe {host, port} 등록 → ESP32가 POST /push
--   허브 연결(페어링): 토큰 preference가 비었고 받은 토큰도 없으면 폴링마다(최소 15초 간격) POST /api/pair
--     → 측정기에서 [허브 연결] 2초로 연 2분 창 안이면 토큰을 받아 저장 (REQ-ST-15~17, DEC-SEC-06)

local capabilities = require "st.capabilities"
local Driver = require "st.driver"
local log = require "log"

local convert = require "aq.convert"
local custom = require "aq.custom"
local client = require "aq.client"
local push_server = require "aq.push_server"
local discovery = require "aq.discovery"
local refresh = require "aq.refresh"
local presence = require "aq.presence"

local OFFLINE_AFTER_FAILS = 3          -- 연속 실패 몇 번이면 오프라인
local RESOLVE_AFTER_FAILS = 2          -- 연속 실패 몇 번이면 mDNS로 IP 다시 찾기
local RESUBSCRIBE_EVERY_S = 3600       -- 바뀐 게 없어도 이 주기로 다시 등록 (ESP32 NVS 초기화 대비)
-- 허브 연결 시도 간격 (REQ-ST-15). 창이 닫혀 있을 때의 403은 장치의 토큰 오답 제한(60초에 5번 넘으면 1분 잠김,
-- REQ-SEC-09)에 들어가므로 1분에 4번 이하로: 폴링 주기가 10초여도 15초마다만 시도
local PAIR_MIN_GAP_S = 15
-- 장치가 구독·시각을 잃었을 때 다시 구독하는 최소 간격 (REQ-ST-18). 허브 시계가 2024년 전이라
-- time을 못 보내는 경우 등에 폴링마다 요청하지 않게
local FORCE_RESUB_GAP_S = 60
local PAIR_BACKOFF_LOCKED_S = 60       -- 429 (오답 제한 잠김)
local PAIR_BACKOFF_UNSUPPORTED_S = 3600 -- 404·405: /api/pair가 없는 예전 펌웨어. 1시간 뒤 다시 확인
-- 숨김 프로필 바꾸기 요청을 같은 내용으로 다시 보내는 간격 (안 바뀌었으면 실패로 보고 다시, aq.presence)
local PROFILE_RETRY_S = 600

-- 필드 이름
local F = {
  IP = "aq_ip", PORT = "aq_port",
  CHECKED = "aq_checked_addr",         -- /api/info로 장비 ID를 확인한 "ip:port" (바뀌면 다시 확인)
  TIMER = "aq_timer", FAILS = "aq_fails",
  SUB_KEY = "aq_sub_key", SUB_AT = "aq_sub_at",
  PAIRED = "aq_paired_token",          -- /api/pair로 받은 토큰 (persist, REQ-ST-16)
  PAIR_NEXT = "aq_pair_next",          -- 다음 허브 연결 시도 가능 시각 (os.time)
  PAIR_NOTED = "aq_pair_noted",        -- 예전 펌웨어 안내 로그를 이미 남김
  UPTIME = "aq_uptime",                -- 지난 폴링의 장치 uptime_s (줄면 재시작)
  FORCE_AT = "aq_force_sub_at",        -- 마지막 강제 재구독 시각
  LAST_EV = "aq_last_ev",              -- capability·속성별 마지막 값·변화 시각 (aq.refresh, 메모리만)
  MISSING = "aq_missing",              -- 묶음별 null 시작 시각 (aq.presence, 바뀔 때만 persist)
  PROFILE_REQ = "aq_profile_req",      -- 마지막 프로필 바꾸기 요청 { name, at } (메모리만)
  PROFILE_SEEN = "aq_profile_seen",    -- 지난번 본 프로필 이름 (바뀌면 바로 폴링)
}

------------------------------------------------------------------------
-- 주소·토큰

-- preference IP가 있으면 그것, 없으면 mDNS로 찾은 값
local function address(device)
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
local function token(device)
  local t = pref_token(device)
  if t then return t, "pref" end
  local p = device:get_field(F.PAIRED)
  if type(p) == "string" and p ~= "" then return p, "paired" end
  return nil
end

------------------------------------------------------------------------
-- 이벤트 내보내기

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
-- 값이 그대로여도 5분(refresh.REFRESH_S)마다 state_change = true로 보내 앱 갱신 시각이 멈추지 않게 (2026-12-25)
local function emit_all(device, events)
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

------------------------------------------------------------------------
-- 1시간 넘게 보고되지 않은 묶음 숨기기 (aq.presence, 2026-12-25)

-- 지금 프로필 이름: 묶음마다 첫 capability가 있는지로 판단
local function current_profile(device)
  local h = {}
  for _, g in ipairs(presence.GROUPS) do
    if not supports(device, g.caps[1]) then h[g.id] = true end
  end
  return presence.profile_name(h)
end

-- 폴링 성공 때만 부름 (기기 전체가 응답하지 않으면 지금처럼 오프라인, 숨기지 않음)
local function update_presence(device, doc)
  local now = os.time()
  local missing = device:get_field(F.MISSING)
  if type(missing) ~= "table" then missing = {} end
  if presence.update(missing, doc, now) then
    device:set_field(F.MISSING, missing, { persist = true }) -- 시작·끝에만 저장
  end
  local want = presence.profile_name(presence.hidden(missing, now))
  local cur = current_profile(device)
  if not presence.should_request(cur, want, device:get_field(F.PROFILE_REQ), now, PROFILE_RETRY_S) then return end
  device:set_field(F.PROFILE_REQ, { name = want, at = now })
  log.info(string.format("[aq] 프로필 %s → %s (1시간 넘게 보고 없는 값 숨김/다시 보임)", cur, want))
  local ok, err = pcall(function() device:try_update_metadata({ profile = want }) end)
  if not ok then log.warn("[aq] 프로필 바꾸기 실패 (나중에 다시): " .. tostring(err)) end
end

local function emit_status_text(device, text)
  emit_all(device, { { cap = "custom.sensorStatus", attr = "summary", value = text } })
end

------------------------------------------------------------------------
-- 이벤트 구독 (/api/subscribe)

local on_push -- 아래 push 수신에서 정의

-- push 서버가 없으면 (init 때 실패) 다시 시작. 구독은 서버 포트가 있어야 보낼 수 있음
local function ensure_server(driver)
  if driver.aq_server and driver.aq_server.port then return driver.aq_server end
  local ok, err = pcall(push_server.start, driver, function(ip, doc) return on_push(driver, ip, doc) end)
  if not ok then
    if not driver.aq_server_warned then
      driver.aq_server_warned = true
      log.error("[aq] push 서버 시작 오류 (폴링만 동작, 구독·허브 시각 전달 안 됨): " .. tostring(err))
    end
    return nil
  end
  return driver.aq_server
end

local function subscribe(driver, device, hub_ip, force)
  local srv = ensure_server(driver)
  local ip, port = address(device)
  if not (srv and srv.port and hub_ip and ip) then return end
  local tok, source = token(device)
  if not tok then
    if not device:get_field("aq_warned_token") then
      device:set_field("aq_warned_token", true)
      log.warn("[aq] API 토큰이 없어 이벤트 구독을 건너뜀 (폴링만 동작). "
        .. "측정기 메뉴 '허브 연결' 화면에서 [허브 연결] 2초, 또는 설정에서 토큰 입력")
    end
    return
  end
  local key = string.format("%s:%d->%s:%d", hub_ip, srv.port, ip, port)
  local now = os.time()
  if not force and device:get_field(F.SUB_KEY) == key
     and now - (device:get_field(F.SUB_AT) or 0) < RESUBSCRIBE_EVERY_S then
    return
  end
  local res, err = client.request(ip, port, "POST", "/api/subscribe",
    { token = tok, body = convert.subscribe_body(hub_ip, srv.port, now) })
  if res and res.status >= 200 and res.status < 300 then
    device:set_field(F.SUB_KEY, key)
    device:set_field(F.SUB_AT, now)
    local time_set = type(res.json) == "table" and res.json.time_set
    log.info(string.format("[aq] 이벤트 구독 등록: %s (허브 시각 %d, 장치 시각 맞춤 %s)", key, now, tostring(time_set)))
  elseif res and res.status == 401 then
    device:set_field(F.SUB_KEY, nil)
    if source == "paired" then
      -- 장치에서 토큰을 재생성함 → 받은 토큰을 지워 다시 허브 연결할 수 있게 (REQ-ST-17)
      device:set_field(F.PAIRED, nil, { persist = true })
      device:set_field(F.PAIR_NEXT, nil)
      device:set_field("aq_warned_token", nil)
      log.warn("[aq] 구독 거부(401): 허브 연결로 받은 토큰이 더는 맞지 않음 → 지움. "
        .. "측정기에서 [허브 연결] 2초를 다시 누르세요")
    else
      log.warn("[aq] 구독 거부(401): API 토큰을 확인하세요")
    end
  else
    log.warn("[aq] 구독 실패: " .. tostring(err or (res and res.status)))
    device:set_field(F.SUB_KEY, nil)
  end
end

local function unsubscribe(device)
  local ip, port = address(device)
  local tok = token(device)
  if ip and tok then
    client.request(ip, port, "DELETE", "/api/subscribe", { token = tok })
  end
end

------------------------------------------------------------------------
-- 폴링

local function on_poll_fail(driver, device, why)
  local fails = (device:get_field(F.FAILS) or 0) + 1
  device:set_field(F.FAILS, fails)
  log.warn(string.format("[aq] %s 폴링 실패 %d회: %s", device.label or "", fails, tostring(why)))
  if fails == RESOLVE_AFTER_FAILS and not convert.parse_host_port(device.preferences.deviceIp) then
    local id = discovery.id_of(device)
    if id then
      local ip, port = discovery.resolve(id)
      if ip and ip ~= device:get_field(F.IP) then
        log.info("[aq] mDNS로 새 IP 찾음: " .. ip)
        device:set_field(F.IP, ip, { persist = true })
        device:set_field(F.PORT, port, { persist = true })
      end
    end
  end
  if fails >= OFFLINE_AFTER_FAILS then device:offline() end
end

-- 이 주소에 있는 장비가 맞는지 /api/info device_id로 확인 (주소가 바뀔 때만).
-- 반환: true(맞음·확인 불가 → 계속), false(다른 장비·중복 → 이번 폴링 중단)
local function check_identity(driver, device, ip, port)
  local addr = ip .. ":" .. port
  if device:get_field(F.CHECKED) == addr then return true end
  local res = client.request(ip, port, "GET", "/api/info")
  local id = res and res.status == 200 and type(res.json) == "table"
    and convert.normalize_id(res.json.device_id)
  if not id then
    -- 예전 펌웨어(device_id 없음)거나 /api/info 실패 → 막지 않고 다음 주소 변경 때 다시
    log.warn("[aq] /api/info에서 device_id를 못 읽음 (" .. addr .. ")")
    return true
  end
  local expected = convert.id_from_dni(device.device_network_id)
  if expected and expected ~= id then
    on_poll_fail(driver, device, string.format("%s에 다른 장비(%s)가 있음, 기대 %s", addr, id, expected))
    return false
  end
  if not expected then
    -- 수동 기기: 같은 장비가 이미 다른 기기로 있으면 중복
    for _, other in ipairs(driver:get_devices()) do
      if other ~= device and discovery.id_of(other) == id then
        log.warn(string.format("[aq] 중복: %s는 이미 '%s'(%s)로 등록된 장비", addr, tostring(other.label), id))
        emit_status_text(device, "중복: " .. id .. " 장비는 이미 등록됨. 이 기기를 삭제하세요")
        device:offline()
        return false
      end
    end
    device:set_field(discovery.FIELD_ID, id, { persist = true })
  end
  device:set_field(F.CHECKED, addr, { persist = true })
  log.info(string.format("[aq] 장비 ID 확인: %s = %s", addr, id))
  return true
end

-- 저장된 IP가 없을 때 (검색 직후 드라이버가 재시작돼 aq_pending을 잃은 경우 등)
-- DNI의 장비 ID로 mDNS에서 IP를 찾아 저장. 반환: ip, port 또는 nil
local function resolve_missing_ip(device)
  if convert.parse_host_port(device.preferences.deviceIp) then return nil end
  local id = discovery.id_of(device)
  if not id then return nil end
  local ok, ip, port = pcall(discovery.resolve, id)
  if not ok then
    log.warn("[aq] mDNS IP 찾기 오류: " .. tostring(ip))
    return nil
  end
  if not ip then return nil end
  port = port or 80
  log.info(string.format("[aq] 저장된 IP 없음 → mDNS로 찾음: %s = %s:%d", id, ip, port))
  device:set_field(F.IP, ip, { persist = true })
  device:set_field(F.PORT, port, { persist = true })
  return ip, port
end

------------------------------------------------------------------------
-- 허브 연결 (페어링, REQ-ST-15~17, DEC-SEC-06)

local function valid_token(t)
  return type(t) == "string" and #t == 32 and t:match("^%x+$") ~= nil
end

-- 토큰 preference도 받은 토큰도 없을 때 한 번 POST /api/pair. 받으면 저장하고 바로 구독.
-- 403(창 닫힘)은 정상 대기 상태라 로그를 남기지 않음. 404·405(예전 펌웨어)는 1시간 쉼, 안내 로그 한 번
local function try_pair(driver, device, ip, port, hub_ip)
  if token(device) then return end
  local now = os.time()
  if now < (device:get_field(F.PAIR_NEXT) or 0) then return end
  device:set_field(F.PAIR_NEXT, now + PAIR_MIN_GAP_S)
  local res = client.request(ip, port, "POST", "/api/pair", { body = "{}" })
  if not res then return end -- 연결 오류: 폴링 쪽에서 셈, 다음 기회에
  if res.status == 200 then
    local t = type(res.json) == "table" and res.json.token
    if valid_token(t) then
      device:set_field(F.PAIRED, t, { persist = true })
      device:set_field("aq_warned_token", nil)
      device:set_field(F.SUB_KEY, nil)
      log.info("[aq] 허브 연결(페어링) 완료")
      subscribe(driver, device, hub_ip, true)
    else
      log.warn("[aq] /api/pair 응답에 올바른 토큰이 없음")
    end
  elseif res.status == 404 or res.status == 405 then
    device:set_field(F.PAIR_NEXT, now + PAIR_BACKOFF_UNSUPPORTED_S)
    if not device:get_field(F.PAIR_NOTED) then
      device:set_field(F.PAIR_NOTED, true)
      log.info("[aq] 측정기 펌웨어에 허브 연결(/api/pair)이 없음: 설정에서 API 토큰을 입력하거나 펌웨어 업데이트")
    end
  elseif res.status == 429 then
    device:set_field(F.PAIR_NEXT, now + PAIR_BACKOFF_LOCKED_S)
  elseif res.status ~= 403 then
    device:set_field(F.PAIR_NEXT, now + PAIR_BACKOFF_LOCKED_S)
    log.warn("[aq] 허브 연결 응답 " .. tostring(res.status))
  end
end

-- 장치가 구독·시각을 잃었는지 (REQ-ST-18): 재시작(uptime_s 감소), hub_registered=false, time_synced=false.
-- 맞으면 이번 폴링에서 강제로 다시 구독. 이유 문자열 또는 nil
local function resubscribe_reason(device, status)
  local up = tonumber(status.uptime_s)
  local last = device:get_field(F.UPTIME)
  device:set_field(F.UPTIME, up)
  if not token(device) then return nil end
  if up and last and up < last then return "장치 재시작" end
  local reason
  if status.hub_registered == false then reason = "장치에 구독 없음"
  elseif status.time_synced == false then reason = "장치 시각 없음" end
  if not reason then return nil end
  local now = os.time()
  if now - (device:get_field(F.FORCE_AT) or -FORCE_RESUB_GAP_S) < FORCE_RESUB_GAP_S then return nil end
  return reason
end

local function poll(driver, device)
  local ip, port = address(device)
  if not ip then
    ip, port = resolve_missing_ip(device)
  end
  if not ip then
    log.warn("[aq] 기기 IP 없음 (mDNS로도 못 찾음): 설정에서 기기 IP를 입력하세요")
    device:offline()
    return
  end
  local res, err = client.request(ip, port, "GET", "/api/status")
  if not res then return on_poll_fail(driver, device, err) end
  if res.status ~= 200 or type(res.json) ~= "table" then
    return on_poll_fail(driver, device, "HTTP " .. tostring(res.status))
  end
  if not check_identity(driver, device, ip, port) then return end
  device:set_field(F.FAILS, 0)
  device:online()
  local pok_, perr_ = pcall(update_presence, device, res.json)
  if not pok_ then log.error("[aq] 숨김 판단 오류: " .. tostring(perr_)) end
  emit_all(device, convert.status_to_events(res.json))
  -- 허브 IP(연결의 로컬 주소)나 서버 포트가 바뀌었으면 다시 등록
  local why = resubscribe_reason(device, res.json)
  if why then
    device:set_field(F.FORCE_AT, os.time())
    log.info("[aq] 다시 구독: " .. why)
  end
  local sok, serr = pcall(subscribe, driver, device, res.local_ip, why ~= nil)
  if not sok then log.error("[aq] 구독 오류: " .. tostring(serr)) end
  -- 토큰이 없으면 허브 연결 시도 (폴링 한 번에 많아야 한 번)
  local pok, perr = pcall(try_pair, driver, device, ip, port, res.local_ip)
  if not pok then log.error("[aq] 허브 연결 오류: " .. tostring(perr)) end
end

local function start_polling(driver, device)
  local old = device:get_field(F.TIMER)
  if old then device.thread:cancel_timer(old) end
  local interval = convert.poll_interval(device.preferences.pollInterval)
  local timer = device.thread:call_on_schedule(interval, function() poll(driver, device) end, "aq poll")
  device:set_field(F.TIMER, timer)
  device.thread:call_with_delay(1, function() poll(driver, device) end, "aq first poll")
  log.info(string.format("[aq] %s 폴링 %d초", device.label or "", interval))
end

------------------------------------------------------------------------
-- push 수신

function on_push(driver, peer_ip, doc)
  for _, device in ipairs(driver:get_devices()) do
    local ip = address(device)
    if ip == peer_ip then
      log.info(string.format("[aq] push %s: %s", peer_ip, tostring(doc.event)))
      local text = convert.push_description(doc)
      if text then emit_status_text(device, text) end
      -- 값·상태는 바로 한 번 폴링해서 맞춤
      device.thread:queue_event(function() poll(driver, device) end)
      return true
    end
  end
  log.warn("[aq] 모르는 기기에서 push: " .. tostring(peer_ip))
  return false
end

------------------------------------------------------------------------
-- 수명 주기

local function device_init(driver, device)
  -- push 서버·IP 찾기가 실패해도 폴링은 반드시 시작 (폴링이 IP 복구·온라인 표시를 맡음)
  ensure_server(driver)
  local ok, err
  local pending = driver.aq_pending and driver.aq_pending[device.device_network_id]
  if pending then
    device:set_field(F.IP, pending.ip, { persist = true })
    device:set_field(F.PORT, pending.port, { persist = true })
    driver.aq_pending[device.device_network_id] = nil
  elseif not address(device) then
    ok, err = pcall(resolve_missing_ip, device)
    if not ok then log.error("[aq] init IP 찾기 오류: " .. tostring(err)) end
  end
  device:set_field(F.SUB_KEY, nil) -- init 때는 항상 다시 등록
  device:set_field(F.PROFILE_SEEN, current_profile(device))
  start_polling(driver, device)
end

-- 새 기기도 init이 불리므로 added에서는 따로 할 일 없음 (폴링을 두 번 시작하지 않게)
local function device_added(_, device)
  log.info("[aq] 기기 추가됨: " .. tostring(device.device_network_id))
end

local function info_changed(driver, device, _, args)
  local old = args and args.old_st_store and args.old_st_store.preferences or {}
  local p = device.preferences
  -- 숨김 프로필이 바뀌어 다시 보이는 값이 있으면 바로 한 번 폴링해서 채움 (기기 설정·폴링 타이머는 그대로)
  local prof = current_profile(device)
  if device:get_field(F.PROFILE_SEEN) ~= prof then
    local before = device:get_field(F.PROFILE_SEEN)
    device:set_field(F.PROFILE_SEEN, prof)
    if before then
      log.info("[aq] 프로필 바뀜: " .. before .. " → " .. prof)
      device.thread:queue_event(function() poll(driver, device) end)
    end
  end
  if old.pollInterval ~= p.pollInterval then start_polling(driver, device) end
  if old.deviceIp ~= p.deviceIp or old.apiToken ~= p.apiToken then
    device:set_field(F.SUB_KEY, nil)
    device:set_field("aq_warned_token", nil)
    device:set_field(F.PAIR_NEXT, nil)
    device.thread:queue_event(function() poll(driver, device) end)
  end
end

local function device_removed(driver, device)
  local t = device:get_field(F.TIMER)
  if t then device.thread:cancel_timer(t) end
  pcall(unsubscribe, device)
end

-- 새로고침: 즉시 폴링 + 구독을 다시 등록 (토큰이 아직 맞는지 바로 확인, 받은 토큰이 틀리면 지우고 다시 허브 연결)
local function refresh(driver, device)
  device:set_field(F.SUB_KEY, nil)
  device:set_field(F.PAIR_NEXT, nil)
  poll(driver, device)
end

local driver = Driver("aq-monitor", {
  discovery = discovery.handler,
  lifecycle_handlers = {
    init = device_init,
    added = device_added,
    infoChanged = info_changed,
    removed = device_removed,
  },
  capability_handlers = {
    [capabilities.refresh.ID] = {
      [capabilities.refresh.commands.refresh.NAME] = refresh,
    },
  },
})

log.info("[aq] 공기질 측정기 드라이버 시작")
driver:run()
