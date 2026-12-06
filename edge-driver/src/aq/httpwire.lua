-- 아주 작은 HTTP/1.1 메시지 조립·해석 (소켓 없음, 순수 로직).
-- Edge 내장 HTTP 라이브러리 대신 cosock TCP 소켓에 직접 쓰기 위한 것 (DEC-ST-01, docs/spec/decisions.md).

local M = {}

local function lower_headers(lines)
  local h = {}
  for _, line in ipairs(lines) do
    local k, v = line:match("^([^:]+):%s*(.-)%s*$")
    if k then h[k:lower()] = v end
  end
  return h
end

-- 헤더 부분과 나머지를 나눔. 헤더가 아직 다 안 왔으면 nil
local function split_head(buf)
  local i, j = buf:find("\r\n\r\n", 1, true)
  local sep_len = 4
  if not i then
    i, j = buf:find("\n\n", 1, true)
    sep_len = 2
    if not i then return nil end
  end
  local head = buf:sub(1, i - 1)
  local rest = buf:sub(i + sep_len)
  local lines = {}
  for line in (head .. "\n"):gmatch("(.-)\r?\n") do lines[#lines + 1] = line end
  return lines, rest
end

-- chunked 본문 디코드. 끝(0 청크)까지 왔으면 본문, 아니면 nil
function M.decode_chunked(data)
  local out = {}
  local pos = 1
  while true do
    local line_end = data:find("\r\n", pos, true)
    if not line_end then return nil end
    local size_hex = data:sub(pos, line_end - 1):match("^%s*(%x+)")
    if not size_hex then return nil, "bad chunk size" end
    local size = tonumber(size_hex, 16)
    pos = line_end + 2
    if size == 0 then return table.concat(out) end
    if #data < pos + size + 1 then return nil end
    out[#out + 1] = data:sub(pos, pos + size - 1)
    pos = pos + size + 2 -- 청크 뒤 CRLF
  end
end

-- 요청 조립
function M.build_request(method, host, port, path, headers, body)
  local t = {}
  t[#t + 1] = string.format("%s %s HTTP/1.1", method, path)
  t[#t + 1] = "Host: " .. host .. ((port and port ~= 80) and (":" .. port) or "")
  t[#t + 1] = "Connection: close"
  t[#t + 1] = "Accept: application/json"
  for k, v in pairs(headers or {}) do t[#t + 1] = k .. ": " .. v end
  if body then
    t[#t + 1] = "Content-Type: application/json"
    t[#t + 1] = "Content-Length: " .. #body
  elseif method == "POST" or method == "PUT" or method == "DELETE" then
    t[#t + 1] = "Content-Length: 0"
  end
  return table.concat(t, "\r\n") .. "\r\n\r\n" .. (body or "")
end

-- 응답 해석. closed=true면 연결이 끝났으니 길이 정보가 없어도 받은 만큼을 본문으로.
-- 반환: { status = 200, reason = "OK", headers = {...}, body = "..." } 또는 nil(아직 덜 옴), 오류 문자열
function M.parse_response(buf, closed)
  local lines, rest = split_head(buf)
  if not lines then
    if closed then return nil, "incomplete headers" end
    return nil
  end
  local code, reason = (lines[1] or ""):match("^HTTP/%d%.%d%s+(%d%d%d)%s*(.*)$")
  if not code then return nil, "bad status line" end
  table.remove(lines, 1)
  local h = lower_headers(lines)
  local body
  if (h["transfer-encoding"] or ""):lower():find("chunked", 1, true) then
    local b, err = M.decode_chunked(rest)
    if err then return nil, err end
    if not b then
      if closed then return nil, "incomplete chunked body" end
      return nil
    end
    body = b
  elseif h["content-length"] then
    local n = tonumber(h["content-length"])
    if not n then return nil, "bad content-length" end
    if #rest < n then
      if closed then return nil, "incomplete body" end
      return nil
    end
    body = rest:sub(1, n)
  else
    if not closed then return nil end
    body = rest
  end
  return { status = tonumber(code), reason = reason, headers = h, body = body }
end

-- 요청 해석 (허브 쪽 /push 서버). 반환: { method, path, headers, body } 또는 nil(덜 옴), 오류
M.MAX_REQUEST = 8192
function M.parse_request(buf)
  if #buf > M.MAX_REQUEST then return nil, "too large" end
  local lines, rest = split_head(buf)
  if not lines then return nil end
  local method, path = (lines[1] or ""):match("^(%u+)%s+(%S+)%s+HTTP/%d%.%d$")
  if not method then return nil, "bad request line" end
  table.remove(lines, 1)
  local h = lower_headers(lines)
  local n = tonumber(h["content-length"] or "0")
  if not n then return nil, "bad content-length" end
  if #rest < n then return nil end
  return { method = method, path = path, headers = h, body = rest:sub(1, n) }
end

-- 소켓에서 요청 하나 읽기 (허브 /push 서버).
-- recv(pattern)은 luasocket receive와 같은 약속: "*l" → 줄(LF·CR 뺌), 숫자 n → n바이트,
-- 실패면 nil, 오류("timeout"·"closed"), 받은 부분.
-- 머리는 줄 단위로 빈 줄까지, 본문은 Content-Length만큼만 받음 → 연결을 닫지 않는 짧은 요청도
-- 바로 처리됨 (예전에는 receive(512)가 512바이트나 시간 제한(3초)을 기다려 늘 3초 늦었음, 2026-12-06).
-- 반환: parse_request와 같은 표, 또는 nil, 오류
function M.read_request(recv)
  local head = {}
  local size = 0
  while true do
    local line, err = recv("*l")
    if not line then return nil, "head: " .. tostring(err) end
    line = line:gsub("\r$", "")
    size = size + #line + 2
    if size > M.MAX_REQUEST then return nil, "too large" end
    if line == "" then
      if #head == 0 then return nil, "empty request" end
      break
    end
    head[#head + 1] = line
  end
  local method, path = head[1]:match("^(%u+)%s+(%S+)%s+HTTP/%d%.%d$")
  if not method then return nil, "bad request line" end
  table.remove(head, 1)
  local req = { method = method, path = path, headers = lower_headers(head) }
  local cl = req.headers["content-length"]
  -- 본문이 있는 메서드는 Content-Length 필수 (chunked 요청은 받지 않음)
  if not cl and (req.method == "POST" or req.method == "PUT") then
    return nil, "no content-length"
  end
  local n = 0
  if cl then
    n = tonumber(cl)
    if not n or n < 0 or n ~= math.floor(n) then return nil, "bad content-length" end
  end
  if size + n > M.MAX_REQUEST then return nil, "too large" end
  local body = ""
  if n > 0 then
    local data, err, partial = recv(n)
    if not data then
      return nil, "body: " .. tostring(err) .. " (" .. #(partial or "") .. "/" .. n .. ")"
    end
    body = data
  end
  req.body = body
  return req
end

function M.build_response(code, reason, body)
  body = body or ""
  return string.format(
    "HTTP/1.1 %d %s\r\nContent-Type: application/json\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s",
    code, reason, #body, body)
end

return M
