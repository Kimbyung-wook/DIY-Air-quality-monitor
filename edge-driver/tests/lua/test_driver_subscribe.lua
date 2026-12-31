-- init.lua 흐름 시험: 구독 등록·재등록과 push 수신
local T = require "testlib"
local E = require("driver_env").start()
local driver = E.driver
local new_device, status_body, ok_responder, count, reset = E.new_device, E.status_body, E.ok_responder, E.count, E.reset
local has_log, NS = E.has_log, E.NS

T.case("같은 주소면 재등록 안 함, 허브 IP가 바뀌면 재등록", function()
  reset()
  local d = new_device("aqmon-a", { apiToken = "tok", deviceIp = "192.168.0.21" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  d.timers[1].fn()
  T.eq(count("POST", "/api/subscribe"), 1)
  E.hub_ip = "192.168.0.11"
  d.timers[1].fn()
  E.hub_ip = "192.168.0.10"
  T.eq(count("POST", "/api/subscribe"), 2)
  T.truthy(E.requests[#E.requests].opts.body:find('{"host":"192.168.0.11","port":39500,"time":', 1, true))
end)

T.case("1시간 지나면 같은 주소라도 재등록하며 새 허브 시각을 보냄", function()
  reset()
  local real_time = os.time
  local fake_now = 1796256000
  os.time = function() return fake_now end
  local ok, err = pcall(function()
    local d = new_device("aqmon-t", { apiToken = "tok", deviceIp = "192.168.0.25" })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(E.requests[#E.requests].opts.body, '{"host":"192.168.0.10","port":39500,"time":1796256000}')
    fake_now = fake_now + 3599
    d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 1, "1시간 전")
    fake_now = fake_now + 1
    d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 2, "1시간")
    T.eq(E.requests[#E.requests].opts.body, '{"host":"192.168.0.10","port":39500,"time":1796259600}')
  end)
  os.time = real_time
  if not ok then error(err, 0) end
end)

T.case("허브 시계가 2024년 전이면 time 없이 등록", function()
  reset()
  local real_time = os.time
  os.time = function() return 1000 end
  local ok, err = pcall(function()
    local d = new_device("aqmon-u", { apiToken = "tok", deviceIp = "192.168.0.26" })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(E.requests[#E.requests].opts.body, '{"host":"192.168.0.10","port":39500}')
  end)
  os.time = real_time
  if not ok then error(err, 0) end
end)

T.case("서버 포트가 바뀌어도 재등록", function()
  reset()
  local d = new_device("aqmon-b", { apiToken = "tok", deviceIp = "192.168.0.22" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  driver.aq_server.port = 40000
  d.timers[1].fn()
  driver.aq_server.port = 39500
  T.eq(count("POST", "/api/subscribe"), 2)
end)

T.case("구독 401 → 다음 폴링에서 다시 시도", function()
  reset()
  E.responder = function(ip, port, method, path, opts)
    if path == "/api/subscribe" then return { status = 401, headers = {} } end
    return ok_responder(ip, port, method, path, opts)
  end
  local d = new_device("aqmon-c", { apiToken = "bad", deviceIp = "192.168.0.23" })
  driver.lifecycle_handlers.init(driver, d)
  d.first(); d.timers[1].fn()
  T.eq(count("POST", "/api/subscribe"), 2)
end)

T.case("토큰 없으면 구독 안 함, 폴링은 됨", function()
  reset()
  local d = new_device("aqmon-d", { deviceIp = "192.168.0.24" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  T.eq(count("POST", "/api/subscribe"), 0)
  T.eq(d.online_state, true)
end)

T.case("push 서버가 init 때 실패하면 폴링 때 다시 시작해 구독 (2026-12-03 실물: reuseaddr 오류로 구독 안 됨)", function()
  reset()
  local ps = package.loaded["aq.push_server"]
  local real_start = ps.start
  local fail = true
  ps.start = function(drv, cb)
    if fail then error("deserialize error: unknown variant `reuseaddr`") end
    return real_start(drv, cb)
  end
  local saved_server = driver.aq_server
  driver.aq_server, driver.aq_server_warned = nil, nil
  local ok, err = pcall(function()
    local d = new_device("aqmon-ps", { deviceIp = "192.168.0.71", apiToken = "tok" })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(d.online_state, true, "폴링은 됨")
    T.eq(count("POST", "/api/subscribe"), 0)
    d.timers[1].fn()
    local errors = 0
    for _, m in ipairs(E.logs) do if m:find("push 서버 시작 오류", 1, true) then errors = errors + 1 end end
    T.eq(errors, 1, "오류 로그는 한 번")
    fail = false
    d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 1, "서버가 뜨면 바로 구독")
  end)
  ps.start = real_start
  driver.aq_server = driver.aq_server or saved_server
  if not ok then error(err, 0) end
end)

T.case("push: 아는 기기면 상태 표시 + 즉시 폴링, 모르는 IP는 거절", function()
  reset()
  local d = new_device("aqmon-h", { deviceIp = "192.168.0.50" })
  driver.lifecycle_handlers.init(driver, d)
  T.eq(E.push_cb("192.168.0.50", { event = "sensor_error", value = "scd41", ts = 1 }), true)
  T.eq(d.events[1].cap, NS .. ".sensorStatus")
  T.eq(d.events[1].value, "scd41: 오류")
  T.eq(count("GET", "/api/status"), 1, "즉시 폴링")
  T.eq(E.push_cb("192.168.0.77", { event = "sensor_error" }), false)
  T.eq(E.push_cb("192.168.0.50", { event = "sensor_ok", value = "scd41", ts = 2 }), true)
  T.eq(count("GET", "/api/status"), 2, "복구 때도 즉시 폴링")
end)

T.case("hub_registered=false·time_synced=false면 다음 폴링에서 다시 구독 (1분 간격), 토큰 없으면 안 함", function()
  reset()
  local real_time = os.time
  local now = 1796256000
  os.time = function() return now end
  local ok, err = pcall(function()
    local registered, synced = true, true
    E.responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        local b = status_body()
        b.uptime_s = 100; b.hub_registered = registered; b.time_synced = synced
        return { status = 200, json = b, local_ip = E.hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    local d = new_device("aqmon-r1", { deviceIp = "192.168.0.90", apiToken = "  tok  " })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(count("POST", "/api/subscribe"), 1)
    T.eq(E.requests[#E.requests].opts.token, "tok", "앞뒤 공백 제거")
    now = now + 30; d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 1, "정상이면 1시간 동안 다시 안 함")
    registered = false -- 장치가 구독을 잃음 (NVS 지움 등)
    now = now + 30; d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 2, "구독 없음 → 다시 구독")
    T.truthy(has_log("[aq] 다시 구독: 장치에 구독 없음"))
    now = now + 30; d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 2, "1분 안에는 또 안 함")
    now = now + 30; d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 3)
    registered = true; synced = false
    now = now + 60; d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 4, "시각 없음 → 다시 구독 (time 전달)")
    for _, l in ipairs(E.logs) do T.truthy(not l:find("tok", 1, true) or l:find("토큰", 1, true), "토큰 값 로그 금지: " .. l) end
    local n = new_device("aqmon-r2", { deviceIp = "192.168.0.91" })
    registered = false
    driver.lifecycle_handlers.init(driver, n)
    n.first(); now = now + 61; n.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 4, "토큰 없으면 구독 시도 안 함")
  end)
  os.time = real_time
  if not ok then error(err, 0) end
end)

T.case("uptime_s가 줄면(장치 재시작, 예전 펌웨어 응답) 바로 다시 구독", function()
  reset()
  local up = 5000
  E.responder = function(ip, port, method, path, opts)
    if method == "GET" and path == "/api/status" then
      local b = status_body(); b.uptime_s = up
      return { status = 200, json = b, local_ip = E.hub_ip, headers = {} }
    end
    return ok_responder(ip, port, method, path, opts)
  end
  local d = new_device("aqmon-r3", { deviceIp = "192.168.0.92", apiToken = "tok" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  up = 5030; d.timers[1].fn()
  T.eq(count("POST", "/api/subscribe"), 1)
  up = 12; d.timers[1].fn()
  T.eq(count("POST", "/api/subscribe"), 2)
  T.truthy(has_log("[aq] 다시 구독: 장치 재시작"))
end)

E.finish()
return T
