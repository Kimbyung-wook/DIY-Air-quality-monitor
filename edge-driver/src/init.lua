-- DIY 공기질 측정기 (ESP32) SmartThings Edge LAN 드라이버
-- 기준: docs/spec/design.md DES-ST-01~04 (REQ-ST-01~14), docs/edge/
--   검색: mDNS _aqmon._tcp (실패 시 preference IP)
--   폴링: GET /api/status (기본 30초)
--   이벤트: 허브에 TCP 서버를 열고 POST /api/subscribe {host, port} 등록 → ESP32가 POST /push
--   허브 연결(페어링): 토큰 preference가 비었고 받은 토큰도 없으면 폴링마다(최소 15초 간격) POST /api/pair
--     → 측정기에서 [허브 연결] 2초로 연 2분 창 안이면 토큰을 받아 저장 (REQ-ST-15~17, DEC-SEC-06)
-- 이 파일은 이벤트 연결과 조립만. 나머지는 src/aq/ (서로 물지 않는 순서):
--   store → emit, subscription → pairing → poll → init

local capabilities = require "st.capabilities"
local Driver = require "st.driver"
local log = require "log"

local convert = require "aq.convert"
local client = require "aq.client"
local discovery = require "aq.discovery"
local store = require "aq.store"
local emit = require "aq.emit"
local subscription = require "aq.subscription"
local pairing = require "aq.pairing"

local F = store.F

local OFFLINE_AFTER_FAILS = 3          -- 연속 실패 몇 번이면 오프라인
local RESOLVE_AFTER_FAILS = 2          -- 연속 실패 몇 번이면 mDNS로 IP 다시 찾기
-- 장치가 구독·시각을 잃었을 때 다시 구독하는 최소 간격 (REQ-ST-18). 허브 시계가 2024년 전이라
-- time을 못 보내는 경우 등에 폴링마다 요청하지 않게
local FORCE_RESUB_GAP_S = 60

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
        emit.status_text(device, "중복: " .. id .. " 장비는 이미 등록됨. 이 기기를 삭제하세요")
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

-- 장치가 구독·시각을 잃었는지 (REQ-ST-18): 재시작(uptime_s 감소), hub_registered=false, time_synced=false.
-- 맞으면 이번 폴링에서 강제로 다시 구독. 이유 문자열 또는 nil
local function resubscribe_reason(device, status)
  local up = tonumber(status.uptime_s)
  local last = device:get_field(F.UPTIME)
  device:set_field(F.UPTIME, up)
  if not store.token(device) then return nil end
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
  local ip, port = store.address(device)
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
  local pok_, perr_ = pcall(emit.update_presence, device, res.json)
  if not pok_ then log.error("[aq] 숨김 판단 오류: " .. tostring(perr_)) end
  emit.all(device, convert.status_to_events(res.json))
  -- 허브 IP(연결의 로컬 주소)나 서버 포트가 바뀌었으면 다시 등록
  local why = resubscribe_reason(device, res.json)
  if why then
    device:set_field(F.FORCE_AT, os.time())
    log.info("[aq] 다시 구독: " .. why)
  end
  local sok, serr = pcall(subscription.subscribe, driver, device, res.local_ip, why ~= nil)
  if not sok then log.error("[aq] 구독 오류: " .. tostring(serr)) end
  -- 토큰이 없으면 허브 연결 시도 (폴링 한 번에 많아야 한 번)
  local pok, perr = pcall(pairing.try, driver, device, ip, port, res.local_ip)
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

local function on_push(driver, peer_ip, doc)
  for _, device in ipairs(driver:get_devices()) do
    local ip = store.address(device)
    if ip == peer_ip then
      log.info(string.format("[aq] push %s: %s", peer_ip, tostring(doc.event)))
      local text = convert.push_description(doc)
      if text then emit.status_text(device, text) end
      -- 값·상태는 바로 한 번 폴링해서 맞춤
      device.thread:queue_event(function() poll(driver, device) end)
      return true
    end
  end
  log.warn("[aq] 모르는 기기에서 push: " .. tostring(peer_ip))
  return false
end

subscription.set_push_handler(on_push)

------------------------------------------------------------------------
-- 수명 주기

local function device_init(driver, device)
  -- push 서버·IP 찾기가 실패해도 폴링은 반드시 시작 (폴링이 IP 복구·온라인 표시를 맡음)
  subscription.ensure_server(driver)
  local ok, err
  local pending = driver.aq_pending and driver.aq_pending[device.device_network_id]
  if pending then
    device:set_field(F.IP, pending.ip, { persist = true })
    device:set_field(F.PORT, pending.port, { persist = true })
    driver.aq_pending[device.device_network_id] = nil
  elseif not store.address(device) then
    ok, err = pcall(resolve_missing_ip, device)
    if not ok then log.error("[aq] init IP 찾기 오류: " .. tostring(err)) end
  end
  device:set_field(F.SUB_KEY, nil) -- init 때는 항상 다시 등록
  device:set_field(F.PROFILE_SEEN, emit.current_profile(device))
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
  local prof = emit.current_profile(device)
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
    device:set_field(F.WARNED, nil)
    device:set_field(F.PAIR_NEXT, nil)
    device.thread:queue_event(function() poll(driver, device) end)
  end
end

local function device_removed(driver, device)
  local t = device:get_field(F.TIMER)
  if t then device.thread:cancel_timer(t) end
  pcall(subscription.unsubscribe, device)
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
