-- DIY 공기질 측정기 (ESP32-S3) SmartThings Edge LAN 드라이버
-- 기준: docs/spec/design.md DES-ST-01~04 (REQ-ST-01~14), docs/edge/
--   검색: mDNS _aqmon._tcp (실패 시 preference IP)
--   폴링: GET /api/status (기본 30초)
--   이벤트: 허브에 TCP 서버를 열고 POST /api/subscribe {host, port} 등록 → ESP32가 POST /push

local capabilities = require "st.capabilities"
local Driver = require "st.driver"
local log = require "log"

local convert = require "aq.convert"
local custom = require "aq.custom"
local client = require "aq.client"
local push_server = require "aq.push_server"
local discovery = require "aq.discovery"

local OFFLINE_AFTER_FAILS = 3          -- 연속 실패 몇 번이면 오프라인
local RESOLVE_AFTER_FAILS = 2          -- 연속 실패 몇 번이면 mDNS로 IP 다시 찾기
local RESUBSCRIBE_EVERY_S = 3600       -- 바뀐 게 없어도 이 주기로 다시 등록 (ESP32 NVS 초기화 대비)

-- 필드 이름
local F = {
  IP = "aq_ip", PORT = "aq_port",
  CHECKED = "aq_checked_addr",         -- /api/info로 장비 ID를 확인한 "ip:port" (바뀌면 다시 확인)
  TIMER = "aq_timer", FAILS = "aq_fails",
  SUB_KEY = "aq_sub_key", SUB_AT = "aq_sub_at",
}

------------------------------------------------------------------------
-- 주소·토큰

-- preference IP가 있으면 그것, 없으면 mDNS로 찾은 값
local function address(device)
  local ip, port = convert.parse_host_port(device.preferences.deviceIp, 80)
  if ip then return ip, port end
  return device:get_field(F.IP), device:get_field(F.PORT) or 80
end

local function token(device)
  local t = device.preferences.apiToken
  if type(t) == "string" then t = t:match("^%s*(.-)%s*$") end
  return t
end

------------------------------------------------------------------------
-- 이벤트 내보내기

local function cap_of(id)
  local ok, cap = pcall(function() return capabilities[custom.resolve(id)] end)
  if ok then return cap end
  return nil
end

local warned_missing = {}
local function emit_all(device, events)
  for _, e in ipairs(events) do
    local cap = cap_of(e.cap)
    local attr = cap and cap[e.attr]
    if attr then
      local arg = { value = e.value }
      if e.unit then arg.unit = e.unit end
      local ok, err = pcall(function() device:emit_event(attr(arg)) end)
      if not ok then log.warn(string.format("[aq] %s.%s 이벤트 실패: %s", e.cap, e.attr, tostring(err))) end
    elseif not warned_missing[e.cap] then
      warned_missing[e.cap] = true
      log.warn("[aq] capability 없음 (커스텀 등록·네임스페이스 확인): " .. custom.resolve(e.cap))
    end
  end
end

local function emit_status_text(device, text)
  emit_all(device, { { cap = "custom.sensorStatus", attr = "summary", value = text } })
end

------------------------------------------------------------------------
-- 이벤트 구독 (/api/subscribe)

local function subscribe(driver, device, hub_ip, force)
  local srv = driver.aq_server
  local ip, port = address(device)
  if not (srv and srv.port and hub_ip and ip) then return end
  local tok = token(device)
  if not tok or tok == "" then
    if not device:get_field("aq_warned_token") then
      device:set_field("aq_warned_token", true)
      log.warn("[aq] API 토큰이 없어 이벤트 구독을 건너뜀 (폴링만 동작). 설정에서 토큰 입력")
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
    log.warn("[aq] 구독 거부(401): API 토큰을 확인하세요")
    device:set_field(F.SUB_KEY, nil)
  else
    log.warn("[aq] 구독 실패: " .. tostring(err or (res and res.status)))
    device:set_field(F.SUB_KEY, nil)
  end
end

local function unsubscribe(device)
  local ip, port = address(device)
  local tok = token(device)
  if ip and tok and tok ~= "" then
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
  emit_all(device, convert.status_to_events(res.json))
  -- 허브 IP(연결의 로컬 주소)나 서버 포트가 바뀌었으면 다시 등록
  local sok, serr = pcall(subscribe, driver, device, res.local_ip, false)
  if not sok then log.error("[aq] 구독 오류: " .. tostring(serr)) end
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

local function on_push(driver, peer_ip, doc)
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
  local ok, err = pcall(push_server.start, driver, function(ip, doc) return on_push(driver, ip, doc) end)
  if not ok then log.error("[aq] push 서버 시작 오류 (폴링만 동작): " .. tostring(err)) end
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
  start_polling(driver, device)
end

-- 새 기기도 init이 불리므로 added에서는 따로 할 일 없음 (폴링을 두 번 시작하지 않게)
local function device_added(_, device)
  log.info("[aq] 기기 추가됨: " .. tostring(device.device_network_id))
end

local function info_changed(driver, device, _, args)
  local old = args and args.old_st_store and args.old_st_store.preferences or {}
  local p = device.preferences
  if old.pollInterval ~= p.pollInterval then start_polling(driver, device) end
  if old.deviceIp ~= p.deviceIp or old.apiToken ~= p.apiToken then
    device:set_field(F.SUB_KEY, nil)
    device:set_field("aq_warned_token", nil)
    device.thread:queue_event(function() poll(driver, device) end)
  end
end

local function device_removed(driver, device)
  local t = device:get_field(F.TIMER)
  if t then device.thread:cancel_timer(t) end
  pcall(unsubscribe, device)
end

local function refresh(driver, device)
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
