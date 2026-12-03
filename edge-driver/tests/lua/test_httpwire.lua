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

return T
