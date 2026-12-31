-- 이벤트 구독: 허브의 push 서버를 띄우고 장치에 POST /api/subscribe {host, port, time} 등록 (허브 시각도 여기서 전달)

local log = require "log"
local convert = require "aq.convert"
local client = require "aq.client"
local push_server = require "aq.push_server"
local store = require "aq.store"

local F = store.F
local RESUBSCRIBE_EVERY_S = 3600       -- 바뀐 게 없어도 이 주기로 다시 등록 (ESP32 NVS 초기화 대비)

local M = {}

-- push를 받을 함수 on_push(driver, peer_ip, doc). 받으면 폴링해야 하는데 폴링이 이 모듈을 쓰므로,
-- 서로 require로 물지 않게 init.lua가 넣어 줌. 드라이버가 돌기 전에 넣어야 함
local on_push
function M.set_push_handler(fn) on_push = fn end

-- push 서버가 없으면 (init 때 실패) 다시 시작. 구독은 서버 포트가 있어야 보낼 수 있음
function M.ensure_server(driver)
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

function M.subscribe(driver, device, hub_ip, force)
  local srv = M.ensure_server(driver)
  local ip, port = store.address(device)
  if not (srv and srv.port and hub_ip and ip) then return end
  local tok, source = store.token(device)
  if not tok then
    if not device:get_field(F.WARNED) then
      device:set_field(F.WARNED, true)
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
      device:set_field(F.WARNED, nil)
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

function M.unsubscribe(device)
  local ip, port = store.address(device)
  local tok = store.token(device)
  if ip and tok then
    client.request(ip, port, "DELETE", "/api/subscribe", { token = tok })
  end
end

return M
