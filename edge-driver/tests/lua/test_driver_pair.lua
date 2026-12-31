-- init.lua 흐름 시험: 허브 연결 (페어링, REQ-ST-15~17)
local T = require "testlib"
local E = require("driver_env").start()
local driver = E.driver
local new_device, ok_responder, count, reset, has_log = E.new_device, E.ok_responder, E.count, E.reset, E.has_log
local with_clock = E.with_clock

local PAIRED_TOK = "0123456789abcdef0123456789abcdef"

T.case("허브 연결: 토큰 없으면 폴링마다(15초 간격) /api/pair, 403은 조용히, 200이면 저장·즉시 구독", function()
  reset()
  with_clock(1796256000, function(advance)
    local window_open = false
    E.responder = function(ip, port, method, path, opts)
      if path == "/api/pair" then
        T.eq(method, "POST"); T.is_nil(opts.token, "토큰 헤더 없이")
        if window_open then
          window_open = false
          return { status = 200, json = { token = PAIRED_TOK }, local_ip = E.hub_ip, headers = {} }
        end
        return { status = 403, json = { error = "closed" }, local_ip = E.hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    E.ids["192.168.0.80"] = "p1"
    local d = new_device("aqmon-p1", { deviceIp = "192.168.0.80", pollInterval = 10 })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(count("POST", "/api/pair"), 1)
    T.eq(count("POST", "/api/subscribe"), 0)
    T.eq(d.online_state, true)
    local nlogs = #E.logs
    advance(10); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 1, "15초 안에는 다시 안 함 (오답 제한 1분 5번 아래)")
    advance(5); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 2)
    T.eq(#E.logs, nlogs, "403은 로그 없음")
    window_open = true
    advance(15); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 3)
    T.eq(d.fields.aq_paired_token, PAIRED_TOK)
    T.truthy(has_log("[aq] 허브 연결(페어링) 완료"))
    T.eq(count("POST", "/api/subscribe"), 1, "받자마자 구독")
    T.eq(E.requests[#E.requests].opts.token, PAIRED_TOK)
    advance(60); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 3, "토큰이 있으면 더 시도 안 함")
  end)
end)

T.case("허브 연결: 404(예전 펌웨어)는 1시간 쉬고 안내 로그 한 번, 폴링은 그대로", function()
  reset()
  with_clock(1796256000, function(advance)
    E.responder = function(ip, port, method, path, opts)
      if path == "/api/pair" then return { status = 404, json = { error = "not found" }, headers = {} } end
      return ok_responder(ip, port, method, path, opts)
    end
    local d = new_device("aqmon-p2", { deviceIp = "192.168.0.81" })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    for _ = 1, 100 do advance(30); d.timers[1].fn() end -- 50분
    T.eq(count("POST", "/api/pair"), 1)
    T.eq(count("GET", "/api/status"), 101)
    T.eq(d.online_state, true)
    T.eq(d.fields.aq_fails, 0)
    local notes = 0
    for _, m in ipairs(E.logs) do if m:find("/api/pair", 1, true) then notes = notes + 1 end end
    T.eq(notes, 1, "안내 로그 한 번")
    for _ = 1, 20 do advance(30); d.timers[1].fn() end -- 60분 넘김
    T.eq(count("POST", "/api/pair"), 2)
    notes = 0
    for _, m in ipairs(E.logs) do if m:find("/api/pair", 1, true) then notes = notes + 1 end end
    T.eq(notes, 1, "다시 확인해도 로그 없음")
  end)
end)

T.case("허브 연결: 429는 1분 쉼, 토큰 preference가 있으면 시도 안 함", function()
  reset()
  with_clock(1796256000, function(advance)
    E.responder = function(ip, port, method, path, opts)
      if path == "/api/pair" then return { status = 429, json = { retry_after_s = 50 }, headers = {} } end
      return ok_responder(ip, port, method, path, opts)
    end
    local d = new_device("aqmon-p3", { deviceIp = "192.168.0.82" })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    advance(30); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 1)
    advance(30); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 2)
    local m = new_device("aqmon-p4", { deviceIp = "192.168.0.83", apiToken = "tok" })
    driver.lifecycle_handlers.init(driver, m)
    m.first()
    T.eq(count("POST", "/api/pair"), 2, "수동 입력 토큰이면 페어링 안 함")
  end)
end)

T.case("허브 연결: 받은 토큰이 401 → 지우고 다시 페어링, preference가 받은 토큰보다 우선", function()
  reset()
  with_clock(1796256000, function(advance)
    local good = "ffffffffffffffffffffffffffffffff"
    E.responder = function(ip, port, method, path, opts)
      if path == "/api/subscribe" then
        local st = (opts.token == good or opts.token == "manual") and 200 or 401
        return { status = st, headers = {}, local_ip = E.hub_ip }
      end
      if path == "/api/pair" then return { status = 200, json = { token = good }, local_ip = E.hub_ip, headers = {} } end
      return ok_responder(ip, port, method, path, opts)
    end
    local d = new_device("aqmon-p5", { deviceIp = "192.168.0.84" })
    d.fields.aq_paired_token = PAIRED_TOK -- 장치에서 재생성되어 더는 맞지 않는 토큰
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(E.requests[2].path ~= "/api/pair" and count("POST", "/api/subscribe") >= 1, true)
    T.truthy(has_log("허브 연결로 받은 토큰이 더는 맞지 않음"), "401 → 받은 토큰 지움")
    T.eq(count("POST", "/api/pair"), 1, "지운 뒤 같은 폴링에서 한 번 시도")
    T.eq(d.fields.aq_paired_token, good)
    T.eq(E.requests[#E.requests].path, "/api/subscribe")
    T.eq(E.requests[#E.requests].opts.token, good)
    advance(30); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 1)
    -- 앱에서 토큰을 직접 넣으면 그것을 씀, 틀려도 받은 토큰은 지우지 않음
    d.preferences = { deviceIp = "192.168.0.84", apiToken = "wrong" }
    driver.lifecycle_handlers.infoChanged(driver, d, "", { old_st_store = { preferences = { deviceIp = "192.168.0.84" } } })
    T.eq(E.requests[#E.requests].opts.token, "wrong")
    T.eq(d.fields.aq_paired_token, good)
    d.preferences = { deviceIp = "192.168.0.84", apiToken = "manual" }
    driver.lifecycle_handlers.infoChanged(driver, d, "", { old_st_store = { preferences = { deviceIp = "192.168.0.84", apiToken = "wrong" } } })
    T.eq(E.requests[#E.requests].opts.token, "manual")
  end)
end)

T.case("허브 연결: 응답 토큰 형식이 틀리면 저장 안 함", function()
  reset()
  E.responder = function(ip, port, method, path, opts)
    if path == "/api/pair" then return { status = 200, json = { token = "short" }, headers = {} } end
    return ok_responder(ip, port, method, path, opts)
  end
  local d = new_device("aqmon-p6", { deviceIp = "192.168.0.85" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  T.is_nil(d.fields.aq_paired_token)
  T.eq(count("POST", "/api/subscribe"), 0)
end)

E.finish()
return T
