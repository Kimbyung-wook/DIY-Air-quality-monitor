local T = require "testlib"
local w = require "aq.httpwire"

T.case("GET 요청 조립", function()
  local r = w.build_request("GET", "192.168.0.20", 80, "/api/status", {}, nil)
  T.eq(r, "GET /api/status HTTP/1.1\r\nHost: 192.168.0.20\r\nConnection: close\r\nAccept: application/json\r\n\r\n")
end)

T.case("POST 요청: 토큰·본문 길이, 포트 표기", function()
  local body = '{"host":"1.2.3.4","port":5}'
  local r = w.build_request("POST", "10.0.0.5", 8080, "/api/subscribe", { ["X-Auth-Token"] = "abc" }, body)
  T.truthy(r:find("POST /api/subscribe HTTP/1.1\r\n", 1, true))
  T.truthy(r:find("Host: 10.0.0.5:8080\r\n", 1, true))
  T.truthy(r:find("X-Auth-Token: abc\r\n", 1, true))
  T.truthy(r:find("Content-Length: " .. #body .. "\r\n", 1, true))
  T.eq(r:sub(-#body), body)
end)

T.case("DELETE 본문 없음 → Content-Length: 0", function()
  local r = w.build_request("DELETE", "h", 80, "/api/subscribe", {}, nil)
  T.truthy(r:find("Content-Length: 0\r\n", 1, true))
end)

T.case("Content-Length 응답", function()
  local raw = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 7\r\n\r\n{\"a\":1}"
  local res = w.parse_response(raw, false)
  T.eq(res.status, 200); T.eq(res.body, '{"a":1}'); T.eq(res.headers["content-type"], "application/json")
end)

T.case("덜 온 응답은 nil, 닫히면 오류", function()
  local raw = "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n{\"a\""
  local res, err = w.parse_response(raw, false)
  T.is_nil(res); T.is_nil(err)
  res, err = w.parse_response(raw, true)
  T.is_nil(res); T.eq(err, "incomplete body")
  T.is_nil((w.parse_response("HTTP/1.1 200 OK\r\nContent-", false)))
end)

T.case("길이 정보 없는 응답은 닫힐 때 받은 만큼", function()
  local raw = "HTTP/1.0 200 OK\r\n\r\nhello"
  T.is_nil((w.parse_response(raw, false)))
  T.eq(w.parse_response(raw, true).body, "hello")
end)

T.case("chunked 응답", function()
  local raw = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\n{\"a\"\r\n3\r\n:1}\r\n0\r\n\r\n"
  local res = w.parse_response(raw, false)
  T.eq(res.body, '{"a":1}')
  T.is_nil((w.parse_response(raw:sub(1, -8), false)), "끝 청크 전")
end)

T.case("401 응답, 상태줄 오류", function()
  T.eq(w.parse_response("HTTP/1.1 401 Unauthorized\r\nContent-Length: 0\r\n\r\n").status, 401)
  local res, err = w.parse_response("garbage\r\n\r\n", true)
  T.is_nil(res); T.eq(err, "bad status line")
end)

T.case("LF만 쓰는 헤더도 해석", function()
  local res = w.parse_response("HTTP/1.1 200 OK\nContent-Length: 2\n\nok", false)
  T.eq(res.body, "ok")
end)

T.case("/push 요청 해석", function()
  local body = '{"event":"sensor_error","value":"scd41","ts":12345}'
  local raw = "POST /push HTTP/1.1\r\nHost: 192.168.0.10:39500\r\nContent-Type: application/json\r\nContent-Length: "
    .. #body .. "\r\n\r\n" .. body
  local req = w.parse_request(raw)
  T.eq(req.method, "POST"); T.eq(req.path, "/push"); T.eq(req.body, body)
  T.is_nil((w.parse_request(raw:sub(1, -5))), "본문 덜 옴")
  T.is_nil((w.parse_request("POST /push HTTP/1.1\r\nContent-Len")), "헤더 덜 옴")
end)

T.case("요청 크기 제한·잘못된 요청줄", function()
  local _, err = w.parse_request(string.rep("x", w.MAX_REQUEST + 1))
  T.eq(err, "too large")
  _, err = w.parse_request("HELLO\r\n\r\n")
  T.eq(err, "bad request line")
end)

T.case("응답 조립", function()
  local r = w.build_response(200, "OK", '{"ok":true}')
  T.eq(r, 'HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 11\r\nConnection: close\r\n\r\n{"ok":true}')
end)

-- 가짜 소켓: luasocket receive 흉내. 가진 바이트보다 많이 달라고 하면 실제 소켓처럼 시간 제한까지
-- 기다렸다 timeout을 냄 → waits로 셈 (예전 receive(512)가 짧은 요청에서 3초 늦던 원인)
local function fake_sock(data)
  local s = { data = data, pos = 1, waits = 0, calls = 0 }
  s.recv = function(pattern)
    s.calls = s.calls + 1
    local rest = s.data:sub(s.pos)
    if pattern == "*l" then
      local i = rest:find("\n", 1, true)
      if not i then
        s.waits = s.waits + 1
        s.pos = #s.data + 1
        return nil, "timeout", rest
      end
      s.pos = s.pos + i
      return (rest:sub(1, i - 1):gsub("\r", ""))
    end
    if #rest < pattern then
      s.waits = s.waits + 1
      s.pos = #s.data + 1
      return nil, "timeout", rest
    end
    s.pos = s.pos + pattern
    return rest:sub(1, pattern)
  end
  return s
end

local PUSH_BODY = '{"event":"sensor_error","value":"scd41","ts":12345}'
local PUSH = "POST /push HTTP/1.1\r\nHost: 192.168.0.8:35417\r\nContent-Type: application/json\r\nContent-Length: "
  .. #PUSH_BODY .. "\r\nConnection: close\r\n\r\n" .. PUSH_BODY

T.case("read_request: 짧은 push 요청을 기다림 없이 바로 읽음", function()
  T.truthy(#PUSH < 512, "512바이트보다 짧은 요청")
  local s = fake_sock(PUSH)
  local req, err = w.read_request(s.recv)
  T.is_nil(err)
  T.eq(req.method, "POST"); T.eq(req.path, "/push"); T.eq(req.body, PUSH_BODY)
  T.eq(s.waits, 0, "시간 제한까지 기다린 횟수")
  T.eq(s.pos, #PUSH + 1, "요청 바이트를 정확히 다 읽음")
end)

T.case("read_request: 본문 없는 GET", function()
  local s = fake_sock("GET /push HTTP/1.1\r\nHost: x\r\n\r\n")
  local req = w.read_request(s.recv)
  T.eq(req.method, "GET"); T.eq(req.body, ""); T.eq(s.waits, 0)
end)

T.case("read_request: LF만 쓰는 요청", function()
  local s = fake_sock("POST /push HTTP/1.1\nContent-Length: 2\n\n{}")
  local req = w.read_request(s.recv)
  T.eq(req.body, "{}"); T.eq(s.waits, 0)
end)

T.case("read_request: 뒤에 더 온 바이트는 읽지 않음", function()
  local s = fake_sock(PUSH .. "GARBAGE")
  T.eq(w.read_request(s.recv).body, PUSH_BODY)
  T.eq(s.data:sub(s.pos), "GARBAGE")
end)

T.case("read_request: Content-Length 없는 POST → 오류(400)", function()
  local s = fake_sock("POST /push HTTP/1.1\r\nHost: x\r\n\r\n{}")
  local req, err = w.read_request(s.recv)
  T.is_nil(req); T.eq(err, "no content-length"); T.eq(s.waits, 0)
end)

T.case("read_request: 잘못된·음수·소수 Content-Length", function()
  for _, v in ipairs({ "abc", "-1", "1.5" }) do
    local req, err = w.read_request(fake_sock("POST /push HTTP/1.1\r\nContent-Length: " .. v .. "\r\n\r\n").recv)
    T.is_nil(req, v); T.eq(err, "bad content-length", v)
  end
end)

T.case("read_request: 너무 큼 (본문 길이·머리)", function()
  local req, err = w.read_request(fake_sock("POST /push HTTP/1.1\r\nContent-Length: 9000\r\n\r\n").recv)
  T.is_nil(req); T.eq(err, "too large")
  req, err = w.read_request(fake_sock("POST /push HTTP/1.1\r\nX: " .. string.rep("a", 9000) .. "\r\n\r\n").recv)
  T.is_nil(req); T.eq(err, "too large")
end)

T.case("read_request: 머리·본문이 덜 오면 시간 초과 오류", function()
  local req, err = w.read_request(fake_sock("POST /push HTTP/1.1\r\nContent-Le").recv)
  T.is_nil(req); T.eq(err, "head: timeout")
  req, err = w.read_request(fake_sock("POST /push HTTP/1.1\r\nContent-Length: 10\r\n\r\n{\"a\"").recv)
  T.is_nil(req); T.eq(err, "body: timeout (4/10)")
end)

T.case("read_request: 빈 요청·잘못된 요청줄", function()
  local req, err = w.read_request(fake_sock("\r\n").recv)
  T.is_nil(req); T.eq(err, "empty request")
  req, err = w.read_request(fake_sock("HELLO\r\n\r\n").recv)
  T.is_nil(req); T.eq(err, "bad request line")
end)

return T
