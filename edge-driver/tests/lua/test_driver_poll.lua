-- init.lua 흐름 시험: 폴링·온라인·IP 찾기·장비 확인·수명 주기
local T = require "testlib"
local E = require("driver_env").start()
local driver = E.driver
local new_device, ok_responder, count, reset, find_event = E.new_device, E.ok_responder, E.count, E.reset, E.find_event
local mdns_entry, NS = E.mdns_entry, E.NS

T.case("init: mDNS로 찾은 IP로 폴링 → 이벤트·온라인·구독", function()
  reset()
  E.ids["192.168.0.20"] = "a1b2"
  driver.aq_pending = { ["aqmon-a1b2"] = { ip = "192.168.0.20", port = 80, id = "a1b2" } }
  local d = new_device("aqmon-a1b2", { apiToken = "tok", pollInterval = 60 })
  driver.lifecycle_handlers.init(driver, d)
  T.eq(d.timers[1].interval, 60, "폴링 주기")
  T.eq(d.fields.aq_ip, "192.168.0.20")
  d.first()
  T.eq(d.online_state, true)
  T.eq(count("GET", "/api/info"), 1, "장비 ID 확인")
  T.eq(d.fields.aq_checked_addr, "192.168.0.20:80")
  T.eq(#d.events, 12, "이벤트 수")
  T.eq(find_event(d, "fineDustSensor", "fineDustLevel").unit, "\u{3BC}g/m^3")
  T.eq(find_event(d, NS .. ".vocIndex", "vocIndex").value, 102)
  T.eq(count("POST", "/api/subscribe"), 1)
  local sub = E.requests[#E.requests]
  T.eq(sub.ip, "192.168.0.20"); T.eq(sub.opts.token, "tok")
  local t = tonumber(sub.opts.body:match('^{"host":"192%.168%.0%.10","port":39500,"time":(%d+)}$'))
  T.truthy(t, "본문 형식: " .. sub.opts.body)
  T.truthy(math.abs(t - os.time()) <= 2, "허브 시각 = os.time()")
end)

T.case("preference IP:포트가 mDNS 값보다 우선", function()
  reset()
  driver.aq_pending = { ["aqmon-e"] = { ip = "192.168.0.30", port = 80, name = "e" } }
  local d = new_device("aqmon-e", { deviceIp = "10.0.0.5:8080" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  T.eq(E.requests[1].ip, "10.0.0.5"); T.eq(E.requests[1].port, 8080)
end)

T.case("연속 실패: 2회째 mDNS로 IP 재검색, 3회째 오프라인", function()
  reset()
  driver.aq_pending = { ["aqmon-a1b2"] = { ip = "192.168.0.20", port = 80, id = "a1b2" } }
  local d = new_device("aqmon-a1b2", {})
  driver.lifecycle_handlers.init(driver, d)
  E.responder = function(ip) if ip == "192.168.0.20" then return nil, "connect: timeout" end
    return ok_responder(ip, 80, "GET", "/api/status") end
  E.mdns_found = { { service_info = { name = "aqmon-a1b2", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.99", port = 80 }, txt = { text = { "id=a1b2" } } } }
  d.first()
  T.eq(d.online_state, nil, "1회 실패는 그대로")
  d.timers[1].fn()
  T.eq(d.fields.aq_ip, "192.168.0.99", "새 IP")
  E.mdns_found = {}
  d.timers[1].fn() -- 새 IP로 성공
  T.eq(d.online_state, true)
  T.eq(d.fields.aq_fails, 0)
end)

T.case("3회 연속 실패 → 오프라인, 성공하면 온라인", function()
  reset()
  local d = new_device("aqmon-f", { deviceIp = "192.168.0.40" })
  driver.lifecycle_handlers.init(driver, d)
  local fail = true
  E.responder = function(...) if fail then return nil, "connect: timeout" end return ok_responder(...) end
  d.first(); d.timers[1].fn(); d.timers[1].fn()
  T.eq(d.online_state, false)
  fail = false
  d.timers[1].fn()
  T.eq(d.online_state, true)
end)

T.case("HTTP 500이나 JSON 아님도 실패로 셈", function()
  reset()
  local d = new_device("aqmon-g", { deviceIp = "192.168.0.41" })
  driver.lifecycle_handlers.init(driver, d)
  E.responder = function() return { status = 500, headers = {} } end
  d.first()
  T.eq(d.fields.aq_fails, 1)
  E.responder = function() return { status = 200, headers = {}, body = "oops" } end
  d.timers[1].fn()
  T.eq(d.fields.aq_fails, 2)
  T.eq(#d.events, 0)
end)

T.case("IP가 전혀 없으면 오프라인", function()
  reset()
  local d = new_device("aqmon-manual", {})
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  T.eq(d.online_state, false)
  T.eq(#E.requests, 0)
end)

T.case("init: pending·저장 IP 없음 (드라이버 재시작) → mDNS로 IP 찾아 폴링·이벤트", function()
  reset()
  E.ids["192.168.0.25"] = "f9d0"
  E.mdns_found = { { service_info = { name = "aqmon-f9d0", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.25", port = 80 }, txt = { text = { "id=f9d0" } } } }
  local d = new_device("aqmon-f9d0", { apiToken = "tok" })
  driver.lifecycle_handlers.init(driver, d)
  T.eq(d.fields.aq_ip, "192.168.0.25", "init에서 mDNS로 찾아 저장")
  T.eq(d.fields.aq_port, 80)
  T.eq(#d.timers, 1, "폴링 타이머 시작")
  d.first()
  T.eq(d.online_state, true)
  T.eq(#d.events, 12)
  T.eq(count("POST", "/api/subscribe"), 1)
end)

T.case("poll: IP 없음 → mDNS로 찾으면 계속 폴링, 못 찾으면 경고·오프라인", function()
  reset()
  local d = new_device("aqmon-f9d0", {})
  driver.lifecycle_handlers.init(driver, d) -- mDNS 비어 있음
  T.is_nil(d.fields.aq_ip)
  T.eq(#d.timers, 1, "IP 없어도 폴링 타이머는 시작")
  d.first()
  T.eq(d.online_state, false)
  T.eq(#E.requests, 0)
  local warned = false
  for _, m in ipairs(E.logs) do if m:find("기기 IP 없음", 1, true) then warned = true end end
  T.truthy(warned, "경고 로그")
  -- 장비가 mDNS에 나타나면 다음 폴링에서 스스로 복구
  E.mdns_found = { { service_info = { name = "aqmon-f9d0", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.25", port = 80 }, txt = { text = { "id=f9d0" } } } }
  d.timers[1].fn()
  T.eq(d.fields.aq_ip, "192.168.0.25")
  T.eq(d.online_state, true)
  T.eq(#d.events, 12)
end)

T.case("init: push 서버 시작 오류여도 폴링은 시작", function()
  reset()
  local ps = package.loaded["aq.push_server"]
  local real_start = ps.start
  ps.start = function() error("bind failed") end
  local ok, err = pcall(function()
    local d = new_device("aqmon-p", { deviceIp = "192.168.0.70" })
    driver.lifecycle_handlers.init(driver, d)
    T.eq(#d.timers, 1)
    d.first()
    T.eq(d.online_state, true)
  end)
  ps.start = real_start
  if not ok then error(err, 0) end
end)

T.case("refresh 명령 → 폴링", function()
  reset()
  local d = new_device("aqmon-i", { deviceIp = "192.168.0.51" })
  driver.lifecycle_handlers.init(driver, d)
  driver.capability_handlers.refresh.refresh(driver, d)
  T.eq(count("GET", "/api/status"), 1)
end)

T.case("preference 변경: 주기 → 타이머 교체, 토큰 → 재구독", function()
  reset()
  local d = new_device("aqmon-j", { deviceIp = "192.168.0.52", apiToken = "a", pollInterval = 30 })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  local old_timer = d.timers[1]
  d.preferences = { deviceIp = "192.168.0.52", apiToken = "b", pollInterval = 120 }
  driver.lifecycle_handlers.infoChanged(driver, d, "", { old_st_store = { preferences =
    { deviceIp = "192.168.0.52", apiToken = "a", pollInterval = 30 } } })
  T.eq(old_timer.cancelled, true)
  T.eq(d.timers[#d.timers].interval, 120)
  T.eq(count("POST", "/api/subscribe"), 2)
  T.eq(E.requests[#E.requests].opts.token, "b")
end)

T.case("removed → 타이머 취소 + 구독 해제", function()
  reset()
  local d = new_device("aqmon-k", { deviceIp = "192.168.0.53", apiToken = "t" })
  driver.lifecycle_handlers.init(driver, d)
  driver.lifecycle_handlers.removed(driver, d)
  T.eq(d.timers[1].cancelled, true)
  T.eq(count("DELETE", "/api/subscribe"), 1)
end)

T.case("IP에 다른 장비가 있으면 실패로 셈 → mDNS로 제 IP 찾아 복구", function()
  reset()
  E.ids["192.168.0.20"], E.ids["192.168.0.30"] = "c3d4", "a1b2" -- DHCP로 IP가 서로 바뀐 상황
  driver.aq_pending = { ["aqmon-a1b2"] = { ip = "192.168.0.20", port = 80, id = "a1b2" } }
  local d = new_device("aqmon-a1b2", {})
  driver.lifecycle_handlers.init(driver, d)
  E.mdns_found = { mdns_entry("aqmon-a1b2", "192.168.0.30", "a1b2") }
  d.first()
  T.eq(d.fields.aq_fails, 1); T.eq(#d.events, 0)
  d.timers[1].fn()
  T.eq(d.fields.aq_ip, "192.168.0.30")
  d.timers[1].fn()
  T.eq(d.online_state, true)
  T.eq(d.fields.aq_checked_addr, "192.168.0.30:80")
end)

T.case("device_id 없는 예전 펌웨어도 폴링은 됨", function()
  reset()
  local d = new_device("aqmon-a1b2", { deviceIp = "192.168.0.60" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  T.eq(d.online_state, true)
  T.eq(#d.events, 12)
end)

E.finish()
return T
