-- 허브 쪽 이벤트 수신 서버: ESP32가 POST /push 로 센서 오류 등을 즉시 보냄.
-- 드라이버 하나에 서버 하나 (모든 기기 공용). 보낸 쪽 IP로 기기를 찾음.

local cosock = require "cosock"
local socket = cosock.socket
local log = require "log"
local json = require "dkjson"
local wire = require "aq.httpwire"

local M = {}

-- on_push(peer_ip, doc) → true(기기 찾음) / false
function M.start(driver, on_push)
  if driver.aq_server then return driver.aq_server end
  local server, err = socket.tcp()
  if not server then
    log.error("[aq] push 서버 소켓 실패: " .. tostring(err))
    return nil
  end
  -- reuseaddr는 넣지 않음: 허브 cosock은 timeout·keepalive·tcp-nodelay만 받아 setoption이 오류를 던지고,
  -- 그러면 서버가 안 떠 구독(허브 시각 포함)이 전혀 안 됨 (2026-12-03 실물). 포트 0 bind라 필요도 없음
  local ok
  ok, err = server:bind("0.0.0.0", 0) -- 포트는 허브가 고름 (재시작마다 바뀔 수 있음 → 재등록)
  if ok then ok, err = server:listen(8) end
  if not ok then
    log.error("[aq] push 서버 bind/listen 실패: " .. tostring(err))
    server:close()
    return nil
  end
  local _, port = server:getsockname()
  local state = { sock = server, port = math.tointeger(tonumber(port)) }
  driver.aq_server = state
  log.info(string.format("[aq] push 서버 포트 %s", tostring(state.port)))

  local function handle(client)
    client:settimeout(3)
    local peer_ip = client:getpeername()
    local buf, req = "", nil
    while true do
      local data, rerr, partial = client:receive(512)
      data = data or partial
      if data and #data > 0 then buf = buf .. data end
      local perr
      req, perr = wire.parse_request(buf)
      if req or perr or rerr then
        if perr then log.warn("[aq] push 요청 해석 실패: " .. perr) end
        break
      end
    end
    local code, reason, body = 400, "Bad Request", '{"ok":false}'
    if req and req.method == "POST" and req.path == "/push" then
      local doc = json.decode(req.body)
      if type(doc) == "table" and on_push(peer_ip, doc) then
        code, reason, body = 200, "OK", '{"ok":true}'
      else
        code, reason = 404, "Not Found"
      end
    elseif req then
      code, reason = 404, "Not Found"
    end
    client:send(wire.build_response(code, reason, body))
    client:close()
  end

  cosock.spawn(function()
    while true do
      local client, aerr = server:accept()
      if client then
        cosock.spawn(function() handle(client) end, "aq push client")
      else
        log.warn("[aq] push accept 실패: " .. tostring(aerr))
        if aerr == "closed" then break end
      end
    end
  end, "aq push server")
  return state
end

return M
