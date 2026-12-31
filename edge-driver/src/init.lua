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

local discovery = require "aq.discovery"
local store = require "aq.store"
local emit = require "aq.emit"
local subscription = require "aq.subscription"
local poll = require "aq.poll"

local F = store.F

subscription.set_push_handler(poll.on_push)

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
    ok, err = pcall(poll.resolve_missing_ip, device)
    if not ok then log.error("[aq] init IP 찾기 오류: " .. tostring(err)) end
  end
  device:set_field(F.SUB_KEY, nil) -- init 때는 항상 다시 등록
  device:set_field(F.PROFILE_SEEN, emit.current_profile(device))
  poll.start(driver, device)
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
      device.thread:queue_event(function() poll.run(driver, device) end)
    end
  end
  if old.pollInterval ~= p.pollInterval then poll.start(driver, device) end
  if old.deviceIp ~= p.deviceIp or old.apiToken ~= p.apiToken then
    device:set_field(F.SUB_KEY, nil)
    device:set_field(F.WARNED, nil)
    device:set_field(F.PAIR_NEXT, nil)
    device.thread:queue_event(function() poll.run(driver, device) end)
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
  poll.run(driver, device)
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
