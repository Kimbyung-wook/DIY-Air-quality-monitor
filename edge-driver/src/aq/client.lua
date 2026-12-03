-- 기기(ESP32) HTTP 클라이언트: cosock TCP 소켓 + httpwire.
-- 요청마다 연결을 새로 열고 닫음 (Connection: close). 연결된 소켓의 로컬 주소 = 허브 IP.

local cosock = require "cosock"
local socket = cosock.socket
local log = require "log"
local json = require "dkjson"
local wire = require "aq.httpwire"

local M = {}

M.TIMEOUT_S = 5
M.MAX_BYTES = 32768

-- 반환: res(표: status, headers, body, json, local_ip) 또는 nil, 오류 문자열
function M.request(ip, port, method, path, opts)
  opts = opts or {}
  local sock, err = socket.tcp()
  if not sock then return nil, "socket: " .. tostring(err) end
  sock:settimeout(M.TIMEOUT_S)
  local ok
  ok, err = sock:connect(ip, port)
  if not ok then
    sock:close()
    return nil, "connect: " .. tostring(err)
  end
  local local_ip = sock:getsockname()

  local headers = {}
  if opts.token and opts.token ~= "" then headers["X-Auth-Token"] = opts.token end
  local req = wire.build_request(method, ip, port, path, headers, opts.body)
  ok, err = sock:send(req)
  if not ok then
    sock:close()
    return nil, "send: " .. tostring(err)
  end

  local buf = ""
  local res
  while true do
    local data, rerr, partial = sock:receive(1024)
    data = data or partial
    if data and #data > 0 then buf = buf .. data end
    if #buf > M.MAX_BYTES then
      sock:close()
      return nil, "response too large"
    end
    local closed = (rerr == "closed")
    if rerr and not closed then
      sock:close()
      return nil, "receive: " .. tostring(rerr)
    end
    local perr
    res, perr = wire.parse_response(buf, closed)
    if res then break end
    if perr then
      sock:close()
      return nil, "parse: " .. perr
    end
    if closed then
      sock:close()
      return nil, "closed early"
    end
  end
  sock:close()

  res.local_ip = local_ip
  if res.body and (res.body:match("^%s*[{%[]")) then
    local doc, _, jerr = json.decode(res.body)
    if jerr then log.warn("[aq] JSON 해석 실패: " .. tostring(jerr)) end
    res.json = doc
  end
  return res
end

return M
