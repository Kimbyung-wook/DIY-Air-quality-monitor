-- init.lua 흐름 시험: SmartThings 라이브러리(st.*, cosock)와 HTTP 클라이언트를 가짜로 바꿔
-- 폴링 → 이벤트, 온라인/오프라인, 구독 등록·재등록, push 수신, 검색을 확인한다.
local T = require "testlib"
-- 커스텀 capability 네임스페이스: set_namespace.py로 바꾼 값을 그대로 씀 (자리표시 REPLACE_NAMESPACE든 실제 값이든)
local NS = require("aq.custom").NAMESPACE

local saved = {}
local STUBS = { "st.capabilities", "st.driver", "st.mdns", "log", "aq.client", "aq.push_server",
  "aq.discovery", "init" }
for _, k in ipairs(STUBS) do saved[k] = package.loaded[k] end

---------------------------------------------------------------- 가짜 모듈
local logs = {}
package.loaded["log"] = {
  info = function(m) logs[#logs + 1] = "I " .. m end,
  warn = function(m) logs[#logs + 1] = "W " .. m end,
  error = function(m) logs[#logs + 1] = "E " .. m end,
}

local caps = setmetatable({}, { __index = function(t, id)
  local cap = setmetatable({ ID = id }, { __index = function(c, attr)
    local f = function(arg, meta)
      return { cap = id, attr = attr, value = arg.value, unit = arg.unit, state_change = meta and meta.state_change }
    end
    rawset(c, attr, f)
    return f
  end })
  rawset(t, id, cap)
  return cap
end })
caps.refresh = { ID = "refresh", commands = { refresh = { NAME = "refresh" } } }
package.loaded["st.capabilities"] = caps

local the_driver
package.loaded["st.driver"] = function(name, tmpl)
  tmpl.NAME = name
  tmpl.devices = {}
  tmpl.created = {}
  function tmpl:get_devices() return self.devices end
  function tmpl:try_create_device(info) self.created[#self.created + 1] = info end
  function tmpl:run() end
  the_driver = tmpl
  return tmpl
end

local mdns_found = {}
package.loaded["st.mdns"] = { discover = function(svc, dom)
  assert(svc == "_aqmon._tcp" and dom == "local")
  return { found = mdns_found }
end }

-- HTTP 요청 가짜: responder(ip, port, method, path, opts) → res, err
local requests = {}
local responder
package.loaded["aq.client"] = { request = function(ip, port, method, path, opts)
  requests[#requests + 1] = { ip = ip, port = port, method = method, path = path, opts = opts or {} }
  return responder(ip, port, method, path, opts or {})
end }

local push_cb
package.loaded["aq.push_server"] = { start = function(driver, cb)
  driver.aq_server = driver.aq_server or { port = 39500 }
  push_cb = cb
  return driver.aq_server
end }

package.loaded["aq.discovery"] = nil
package.loaded["init"] = nil
require "init" -- 드라이버 정의 (driver:run()은 가짜)
local driver = the_driver

---------------------------------------------------------------- 가짜 기기
local function new_device(dni, prefs)
  local d = { device_network_id = dni, label = "AQ", preferences = prefs or {}, fields = {},
    events = {}, online_state = nil, timers = {} }
  function d:get_field(k) return self.fields[k] end
  function d:set_field(k, v) self.fields[k] = v end
  function d:emit_event(e) self.events[#self.events + 1] = e end
  function d:online() self.online_state = true end
  function d:offline() self.online_state = false end
  -- 프로필: caps_off = 지금 프로필에 없는 capability ID. try_update_metadata는 요청만 쌓고,
  -- 시험이 d:apply_profile()로 플랫폼 반영(+ infoChanged)을 흉내 냄
  d.caps_off, d.meta_reqs = {}, {}
  function d:supports_capability_by_id(id) return not self.caps_off[id] end
  function d:try_update_metadata(m) self.meta_reqs[#self.meta_reqs + 1] = m end
  d.thread = {
    call_on_schedule = function(_, interval, fn) local t = { interval = interval, fn = fn }; d.timers[#d.timers + 1] = t; return t end,
    call_with_delay = function(_, _, fn) d.first = fn end,
    cancel_timer = function(_, t) t.cancelled = true end,
    queue_event = function(_, fn) fn() end,
  }
  driver.devices[#driver.devices + 1] = d
  return d
end

local function status_body(over)
  return {
    pm1 = 3.2, pm25 = 5.1, pm4 = 6.0, pm10 = 6.8, voc_index = 102, nox_index = 1, hcho_ppb = 12.5,
    co2_ppm = over and over.co2_ppm or 612, co_ppm = 0.4, temp_c = 23.41, rh = 42.3,
    status = { sen68 = "ok", scd41 = "ok", sht45 = "ok", ze07 = "ok" },
  }
end

local hub_ip = "192.168.0.10"
-- IP → 장비 ID (/api/info device_id). 표에 없는 IP는 device_id 없는 예전 펌웨어처럼 응답
local ids = {}
local function ok_responder(ip, _, method, path)
  if method == "GET" and path == "/api/status" then
    return { status = 200, json = status_body(), local_ip = hub_ip, headers = {} }
  end
  if method == "GET" and path == "/api/info" then
    return { status = 200, json = { device_id = ids[ip], fw_version = "t" }, local_ip = hub_ip, headers = {} }
  end
  if path == "/api/pair" then -- 기본: 허브 연결 창이 닫혀 있음
    return { status = 403, json = { error = "closed" }, local_ip = hub_ip, headers = {} }
  end
  return { status = 200, headers = {}, local_ip = hub_ip }
end

local function count(method, path)
  local n = 0
  for _, r in ipairs(requests) do
    if r.method == method and r.path == path then n = n + 1 end
  end
  return n
end

local function reset()
  driver.devices = {}
  driver.created = {}
  driver.aq_pending = nil
  requests = {}
  logs = {}
  ids = {}
  mdns_found = {}
  responder = ok_responder
end

local function find_event(d, cap, attr)
  local found
  for _, e in ipairs(d.events) do
    if e.cap == cap and e.attr == attr then found = e end
  end
  return found
end

---------------------------------------------------------------- 시험
T.case("init: mDNS로 찾은 IP로 폴링 → 이벤트·온라인·구독", function()
  reset()
  ids["192.168.0.20"] = "a1b2"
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
  local sub = requests[#requests]
  T.eq(sub.ip, "192.168.0.20"); T.eq(sub.opts.token, "tok")
  local t = tonumber(sub.opts.body:match('^{"host":"192%.168%.0%.10","port":39500,"time":(%d+)}$'))
  T.truthy(t, "본문 형식: " .. sub.opts.body)
  T.truthy(math.abs(t - os.time()) <= 2, "허브 시각 = os.time()")
end)

T.case("같은 주소면 재등록 안 함, 허브 IP가 바뀌면 재등록", function()
  reset()
  local d = new_device("aqmon-a", { apiToken = "tok", deviceIp = "192.168.0.21" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  d.timers[1].fn()
  T.eq(count("POST", "/api/subscribe"), 1)
  hub_ip = "192.168.0.11"
  d.timers[1].fn()
  hub_ip = "192.168.0.10"
  T.eq(count("POST", "/api/subscribe"), 2)
  T.truthy(requests[#requests].opts.body:find('{"host":"192.168.0.11","port":39500,"time":', 1, true))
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
    T.eq(requests[#requests].opts.body, '{"host":"192.168.0.10","port":39500,"time":1796256000}')
    fake_now = fake_now + 3599
    d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 1, "1시간 전")
    fake_now = fake_now + 1
    d.timers[1].fn()
    T.eq(count("POST", "/api/subscribe"), 2, "1시간")
    T.eq(requests[#requests].opts.body, '{"host":"192.168.0.10","port":39500,"time":1796259600}')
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
    T.eq(requests[#requests].opts.body, '{"host":"192.168.0.10","port":39500}')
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
  responder = function(ip, port, method, path, opts)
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

T.case("preference IP:포트가 mDNS 값보다 우선", function()
  reset()
  driver.aq_pending = { ["aqmon-e"] = { ip = "192.168.0.30", port = 80, name = "e" } }
  local d = new_device("aqmon-e", { deviceIp = "10.0.0.5:8080" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  T.eq(requests[1].ip, "10.0.0.5"); T.eq(requests[1].port, 8080)
end)

T.case("연속 실패: 2회째 mDNS로 IP 재검색, 3회째 오프라인", function()
  reset()
  driver.aq_pending = { ["aqmon-a1b2"] = { ip = "192.168.0.20", port = 80, id = "a1b2" } }
  local d = new_device("aqmon-a1b2", {})
  driver.lifecycle_handlers.init(driver, d)
  responder = function(ip) if ip == "192.168.0.20" then return nil, "connect: timeout" end
    return ok_responder(ip, 80, "GET", "/api/status") end
  mdns_found = { { service_info = { name = "aqmon-a1b2", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.99", port = 80 }, txt = { text = { "id=a1b2" } } } }
  d.first()
  T.eq(d.online_state, nil, "1회 실패는 그대로")
  d.timers[1].fn()
  T.eq(d.fields.aq_ip, "192.168.0.99", "새 IP")
  mdns_found = {}
  d.timers[1].fn() -- 새 IP로 성공
  T.eq(d.online_state, true)
  T.eq(d.fields.aq_fails, 0)
end)

T.case("3회 연속 실패 → 오프라인, 성공하면 온라인", function()
  reset()
  local d = new_device("aqmon-f", { deviceIp = "192.168.0.40" })
  driver.lifecycle_handlers.init(driver, d)
  local fail = true
  responder = function(...) if fail then return nil, "connect: timeout" end return ok_responder(...) end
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
  responder = function() return { status = 500, headers = {} } end
  d.first()
  T.eq(d.fields.aq_fails, 1)
  responder = function() return { status = 200, headers = {}, body = "oops" } end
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
  T.eq(#requests, 0)
end)

T.case("init: pending·저장 IP 없음 (드라이버 재시작) → mDNS로 IP 찾아 폴링·이벤트", function()
  reset()
  ids["192.168.0.25"] = "f9d0"
  mdns_found = { { service_info = { name = "aqmon-f9d0", service_type = "_aqmon._tcp" },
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
  T.eq(#requests, 0)
  local warned = false
  for _, m in ipairs(logs) do if m:find("기기 IP 없음", 1, true) then warned = true end end
  T.truthy(warned, "경고 로그")
  -- 장비가 mDNS에 나타나면 다음 폴링에서 스스로 복구
  mdns_found = { { service_info = { name = "aqmon-f9d0", service_type = "_aqmon._tcp" },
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
    for _, m in ipairs(logs) do if m:find("push 서버 시작 오류", 1, true) then errors = errors + 1 end end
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
  T.eq(push_cb("192.168.0.50", { event = "sensor_error", value = "scd41", ts = 1 }), true)
  T.eq(d.events[1].cap, NS .. ".sensorStatus")
  T.eq(d.events[1].value, "scd41: 오류")
  T.eq(count("GET", "/api/status"), 1, "즉시 폴링")
  T.eq(push_cb("192.168.0.77", { event = "sensor_error" }), false)
  T.eq(push_cb("192.168.0.50", { event = "sensor_ok", value = "scd41", ts = 2 }), true)
  T.eq(count("GET", "/api/status"), 2, "복구 때도 즉시 폴링")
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
  T.eq(requests[#requests].opts.token, "b")
end)

T.case("removed → 타이머 취소 + 구독 해제", function()
  reset()
  local d = new_device("aqmon-k", { deviceIp = "192.168.0.53", apiToken = "t" })
  driver.lifecycle_handlers.init(driver, d)
  driver.lifecycle_handlers.removed(driver, d)
  T.eq(d.timers[1].cancelled, true)
  T.eq(count("DELETE", "/api/subscribe"), 1)
end)

T.case("검색: mDNS로 찾으면 그 이름으로 기기 생성", function()
  reset()
  mdns_found = { { service_info = { name = "aqmon-a1b2", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.20", port = 80 }, txt = { text = { "id=a1b2", "fw=0.3" } } } }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 1)
  T.eq(driver.created[1].device_network_id, "aqmon-a1b2", "aqmon-aqmon-a1b2가 아님")
  T.eq(driver.created[1].label, "공기질 측정기 a1b2")
  T.eq(driver.created[1].type, "LAN")
  T.eq(driver.created[1].profile, "aq-monitor")
  T.eq(driver.aq_pending["aqmon-a1b2"].ip, "192.168.0.20")
end)

T.case("검색: 이미 있는 기기는 다시 만들지 않음", function()
  reset()
  mdns_found = { { service_info = { name = "aqmon-a1b2", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.20", port = 80 } } }
  new_device("aqmon-a1b2", {})
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0)
end)

T.case("검색: 못 찾으면 아무 기기도 만들지 않음 (DEC-ST-06)", function()
  reset()
  mdns_found = {}
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0, "빈 수동 기기를 만들면 안 됨")
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0, "검색을 반복해도 그대로")
end)

T.case("검색: 예전 수동 기기가 있어도 못 찾으면 그대로, 찾으면 장비 기기 추가", function()
  reset()
  new_device("aqmon-manual", {})
  mdns_found = {}
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0)
  mdns_found = { { service_info = { name = "aqmon-a1b2", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.20", port = 80 } } }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 1)
  T.eq(driver.created[1].device_network_id, "aqmon-a1b2")
end)


local function mdns_entry(name, ip, txt_id)
  return { service_info = { name = name, service_type = "_aqmon._tcp" },
           host_info = { address = ip, port = 80 },
           txt = txt_id and { text = { "id=" .. txt_id } } or nil }
end

T.case("검색: 장비 2대가 동시에 → 기기 2개, 각자 ID·IP", function()
  reset()
  mdns_found = { mdns_entry("aqmon-a1b2", "192.168.0.20", "a1b2"), mdns_entry("aqmon-c3d4", "192.168.0.21", "c3d4") }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 2)
  T.eq(driver.created[1].device_network_id, "aqmon-a1b2")
  T.eq(driver.created[2].device_network_id, "aqmon-c3d4")
  T.eq(driver.aq_pending["aqmon-c3d4"].ip, "192.168.0.21")
  -- 두 기기를 각각 init → 각자 IP로 폴링, 구독도 각자
  ids["192.168.0.20"], ids["192.168.0.21"] = "a1b2", "c3d4"
  local a = new_device("aqmon-a1b2", { apiToken = "t" })
  local b = new_device("aqmon-c3d4", { apiToken = "t" })
  driver.lifecycle_handlers.init(driver, a); driver.lifecycle_handlers.init(driver, b)
  a.first(); b.first()
  T.eq(a.online_state, true); T.eq(b.online_state, true)
  T.eq(a.fields.aq_ip, "192.168.0.20"); T.eq(b.fields.aq_ip, "192.168.0.21")
  T.eq(count("POST", "/api/subscribe"), 2)
  -- push는 보낸 IP의 기기로만
  T.eq(push_cb("192.168.0.21", { event = "sensor_error", value = "ze07" }), true)
  T.eq(b.events[#b.events].value ~= nil, true)
  local last_a = a.events[#a.events]
  T.eq(last_a.cap ~= NS .. ".sensorStatus" or last_a.value == "정상", true, "a는 그대로")
  -- 다시 검색해도 새로 만들지 않음, 한 대가 새로 나타나면 그것만
  driver.created = {}
  mdns_found[3] = mdns_entry("aqmon-e5f6", "192.168.0.22", "e5f6")
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 1)
  T.eq(driver.created[1].device_network_id, "aqmon-e5f6")
end)

T.case("검색: TXT id 없으면 인스턴스 이름에서, 같은 장비 중복 응답은 하나로", function()
  reset()
  mdns_found = { mdns_entry("aqmon-A1B2", "192.168.0.20"), mdns_entry("aqmon-a1b2", "fe80::1", "a1b2") }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 1)
  T.eq(driver.created[1].device_network_id, "aqmon-a1b2")
end)

T.case("수동 기기: /api/info device_id 저장 → 나중 mDNS 검색에서 같은 장비 안 만듦", function()
  reset()
  ids["192.168.0.20"] = "a1b2"
  local m = new_device("aqmon-manual", { deviceIp = "192.168.0.20" })
  driver.lifecycle_handlers.init(driver, m)
  m.first()
  T.eq(m.online_state, true)
  T.eq(m.fields.aq_device_id, "a1b2")
  mdns_found = { mdns_entry("aqmon-a1b2", "192.168.0.20", "a1b2") }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0)
end)

T.case("수동 기기가 이미 등록된 장비를 가리키면 중복 표시·오프라인", function()
  reset()
  ids["192.168.0.20"] = "a1b2"
  new_device("aqmon-a1b2", {})
  local m = new_device("aqmon-manual", { deviceIp = "192.168.0.20" })
  driver.lifecycle_handlers.init(driver, m)
  m.first()
  T.eq(m.online_state, false)
  T.eq(m.events[#m.events].value, "중복: a1b2 장비는 이미 등록됨. 이 기기를 삭제하세요")
  T.is_nil(m.fields.aq_device_id)
  T.eq(find_event(m, "fineDustSensor", "fineDustLevel"), nil, "값 이벤트 없음")
end)

T.case("IP에 다른 장비가 있으면 실패로 셈 → mDNS로 제 IP 찾아 복구", function()
  reset()
  ids["192.168.0.20"], ids["192.168.0.30"] = "c3d4", "a1b2" -- DHCP로 IP가 서로 바뀐 상황
  driver.aq_pending = { ["aqmon-a1b2"] = { ip = "192.168.0.20", port = 80, id = "a1b2" } }
  local d = new_device("aqmon-a1b2", {})
  driver.lifecycle_handlers.init(driver, d)
  mdns_found = { mdns_entry("aqmon-a1b2", "192.168.0.30", "a1b2") }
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

local function has_log(text)
  for _, m in ipairs(logs) do if m:find(text, 1, true) then return true end end
  return false
end

---------------------------------------------------------------- 구독 유실·재시작 → 다시 구독 (REQ-ST-18)
T.case("hub_registered=false·time_synced=false면 다음 폴링에서 다시 구독 (1분 간격), 토큰 없으면 안 함", function()
  reset()
  local real_time = os.time
  local now = 1796256000
  os.time = function() return now end
  local ok, err = pcall(function()
    local registered, synced = true, true
    responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        local b = status_body()
        b.uptime_s = 100; b.hub_registered = registered; b.time_synced = synced
        return { status = 200, json = b, local_ip = hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    local d = new_device("aqmon-r1", { deviceIp = "192.168.0.90", apiToken = "  tok  " })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(count("POST", "/api/subscribe"), 1)
    T.eq(requests[#requests].opts.token, "tok", "앞뒤 공백 제거")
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
    for _, l in ipairs(logs) do T.truthy(not l:find("tok", 1, true) or l:find("토큰", 1, true), "토큰 값 로그 금지: " .. l) end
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
  responder = function(ip, port, method, path, opts)
    if method == "GET" and path == "/api/status" then
      local b = status_body(); b.uptime_s = up
      return { status = 200, json = b, local_ip = hub_ip, headers = {} }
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

---------------------------------------------------------------- 허브 연결 (페어링, REQ-ST-15~17)
local PAIRED_TOK = "0123456789abcdef0123456789abcdef"

local function with_clock(start, fn)
  local real_time = os.time
  local now = start
  os.time = function() return now end
  local ok, err = pcall(fn, function(dt) now = now + dt end)
  os.time = real_time
  if not ok then error(err, 0) end
end


T.case("허브 연결: 토큰 없으면 폴링마다(15초 간격) /api/pair, 403은 조용히, 200이면 저장·즉시 구독", function()
  reset()
  with_clock(1796256000, function(advance)
    local window_open = false
    responder = function(ip, port, method, path, opts)
      if path == "/api/pair" then
        T.eq(method, "POST"); T.is_nil(opts.token, "토큰 헤더 없이")
        if window_open then
          window_open = false
          return { status = 200, json = { token = PAIRED_TOK }, local_ip = hub_ip, headers = {} }
        end
        return { status = 403, json = { error = "closed" }, local_ip = hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    ids["192.168.0.80"] = "p1"
    local d = new_device("aqmon-p1", { deviceIp = "192.168.0.80", pollInterval = 10 })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(count("POST", "/api/pair"), 1)
    T.eq(count("POST", "/api/subscribe"), 0)
    T.eq(d.online_state, true)
    local nlogs = #logs
    advance(10); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 1, "15초 안에는 다시 안 함 (오답 제한 1분 5번 아래)")
    advance(5); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 2)
    T.eq(#logs, nlogs, "403은 로그 없음")
    window_open = true
    advance(15); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 3)
    T.eq(d.fields.aq_paired_token, PAIRED_TOK)
    T.truthy(has_log("[aq] 허브 연결(페어링) 완료"))
    T.eq(count("POST", "/api/subscribe"), 1, "받자마자 구독")
    T.eq(requests[#requests].opts.token, PAIRED_TOK)
    advance(60); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 3, "토큰이 있으면 더 시도 안 함")
  end)
end)

T.case("허브 연결: 404(예전 펌웨어)는 1시간 쉬고 안내 로그 한 번, 폴링은 그대로", function()
  reset()
  with_clock(1796256000, function(advance)
    responder = function(ip, port, method, path, opts)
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
    for _, m in ipairs(logs) do if m:find("/api/pair", 1, true) then notes = notes + 1 end end
    T.eq(notes, 1, "안내 로그 한 번")
    for _ = 1, 20 do advance(30); d.timers[1].fn() end -- 60분 넘김
    T.eq(count("POST", "/api/pair"), 2)
    notes = 0
    for _, m in ipairs(logs) do if m:find("/api/pair", 1, true) then notes = notes + 1 end end
    T.eq(notes, 1, "다시 확인해도 로그 없음")
  end)
end)

T.case("허브 연결: 429는 1분 쉼, 토큰 preference가 있으면 시도 안 함", function()
  reset()
  with_clock(1796256000, function(advance)
    responder = function(ip, port, method, path, opts)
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
    responder = function(ip, port, method, path, opts)
      if path == "/api/subscribe" then
        local st = (opts.token == good or opts.token == "manual") and 200 or 401
        return { status = st, headers = {}, local_ip = hub_ip }
      end
      if path == "/api/pair" then return { status = 200, json = { token = good }, local_ip = hub_ip, headers = {} } end
      return ok_responder(ip, port, method, path, opts)
    end
    local d = new_device("aqmon-p5", { deviceIp = "192.168.0.84" })
    d.fields.aq_paired_token = PAIRED_TOK -- 장치에서 재생성되어 더는 맞지 않는 토큰
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(requests[2].path ~= "/api/pair" and count("POST", "/api/subscribe") >= 1, true)
    T.truthy(has_log("허브 연결로 받은 토큰이 더는 맞지 않음"), "401 → 받은 토큰 지움")
    T.eq(count("POST", "/api/pair"), 1, "지운 뒤 같은 폴링에서 한 번 시도")
    T.eq(d.fields.aq_paired_token, good)
    T.eq(requests[#requests].path, "/api/subscribe")
    T.eq(requests[#requests].opts.token, good)
    advance(30); d.timers[1].fn()
    T.eq(count("POST", "/api/pair"), 1)
    -- 앱에서 토큰을 직접 넣으면 그것을 씀, 틀려도 받은 토큰은 지우지 않음
    d.preferences = { deviceIp = "192.168.0.84", apiToken = "wrong" }
    driver.lifecycle_handlers.infoChanged(driver, d, "", { old_st_store = { preferences = { deviceIp = "192.168.0.84" } } })
    T.eq(requests[#requests].opts.token, "wrong")
    T.eq(d.fields.aq_paired_token, good)
    d.preferences = { deviceIp = "192.168.0.84", apiToken = "manual" }
    driver.lifecycle_handlers.infoChanged(driver, d, "", { old_st_store = { preferences = { deviceIp = "192.168.0.84", apiToken = "wrong" } } })
    T.eq(requests[#requests].opts.token, "manual")
  end)
end)

T.case("허브 연결: 응답 토큰 형식이 틀리면 저장 안 함", function()
  reset()
  responder = function(ip, port, method, path, opts)
    if path == "/api/pair" then return { status = 200, json = { token = "short" }, headers = {} } end
    return ok_responder(ip, port, method, path, opts)
  end
  local d = new_device("aqmon-p6", { deviceIp = "192.168.0.85" })
  driver.lifecycle_handlers.init(driver, d)
  d.first()
  T.is_nil(d.fields.aq_paired_token)
  T.eq(count("POST", "/api/subscribe"), 0)
end)

---------------------------------------------------------------- 값이 그대로여도 5분마다 갱신 (aq.refresh, 2026-12-25)
local function changes(d, from)
  local out = {}
  for i = from, #d.events do
    local e = d.events[i]
    if e.state_change then out[e.cap .. "." .. e.attr] = true end
  end
  return out
end

T.case("5분 갱신: 같은 값은 300초 지나면 state_change, 센서 상태 문구는 빼고, 바뀐 값은 표시 없이", function()
  reset()
  with_clock(1796256000, function(advance)
    local co2 = 612
    responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        return { status = 200, json = status_body({ co2_ppm = co2 }), local_ip = hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    ids["192.168.0.81"] = "r1"
    local d = new_device("aqmon-r1", { deviceIp = "192.168.0.81", apiToken = "tok", pollInterval = 30 })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(next(changes(d, 1)), nil, "재시작 뒤 첫 전송은 표시 없음")
    for _ = 1, 9 do advance(30); d.timers[1].fn() end -- 270초
    T.eq(next(changes(d, 1)), nil, "300초 전")
    co2 = 700
    local mark = #d.events + 1
    advance(30); d.timers[1].fn() -- 300초: CO2만 바뀜
    local c = changes(d, mark)
    T.is_nil(c["carbonDioxideMeasurement.carbonDioxide"], "바뀐 값은 표시 없이 (플랫폼이 변화로 침)")
    T.truthy(c["temperatureMeasurement.temperature"], "그대로인 온도는 300초 → 갱신")
    T.truthy(c["carbonMonoxideMeasurement.carbonMonoxideLevel"], "하루 종일 같던 CO도 갱신")
    T.truthy(c[NS .. ".noxIndex.noxIndex"], "NOx 지수(커스텀)도 갱신")
    for k in pairs(c) do T.truthy(not k:find("sensorStatus", 1, true), "센서 상태 문구는 5분 갱신 안 함: " .. k) end
    mark = #d.events + 1
    advance(30); d.timers[1].fn()
    T.eq(next(changes(d, mark)), nil, "갱신 바로 뒤에는 다시 300초 기다림")
    for _ = 1, 8 do advance(30); d.timers[1].fn() end -- 온도 갱신 뒤 270초
    mark = #d.events + 1
    advance(30); d.timers[1].fn() -- 온도 갱신 뒤 300초, CO2 변화 뒤 300초
    c = changes(d, mark)
    T.truthy(c["temperatureMeasurement.temperature"])
    T.truthy(c["carbonDioxideMeasurement.carbonDioxide"], "CO2는 바뀐 시점부터 따로 300초")
  end)
end)

T.case("5분 갱신: 폴링 주기가 300초보다 길면 폴링마다 갱신, 끊긴 센서(null)는 보내지 않음", function()
  reset()
  with_clock(1796256000, function(advance)
    local body = status_body()
    responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        return { status = 200, json = body, local_ip = hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    ids["192.168.0.82"] = "r2"
    local d = new_device("aqmon-r2", { deviceIp = "192.168.0.82", apiToken = "tok", pollInterval = 600 })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    advance(600); d.timers[1].fn()
    local mark = #d.events + 1
    T.truthy(changes(d, 1)["carbonDioxideMeasurement.carbonDioxide"], "600초 폴링 → 첫 갱신")
    body = status_body(); body.co2_ppm = nil; body.status.scd41 = "error"
    advance(600); d.timers[1].fn()
    T.is_nil(find_event({ events = { table.unpack(d.events, mark) } }, "carbonDioxideMeasurement", "carbonDioxide"),
      "null 값은 이벤트 없음 (옛 값을 새 값처럼 갱신 안 함)")
    T.truthy(changes(d, mark)["temperatureMeasurement.temperature"], "다른 값은 폴링마다 갱신")
  end)
end)

---------------------------------------------------------------- 1시간 넘게 보고 없는 값 숨기기 (aq.presence, 2026-12-25)
local presence_mod = require "aq.presence"

-- 플랫폼이 프로필을 바꾼 것처럼: caps_off를 그 프로필에 맞추고 infoChanged (설정은 그대로)
local function apply_profile(d, name)
  d.caps_off = {}
  for _, g in ipairs(presence_mod.GROUPS) do
    if name:find("-" .. g.id .. "%f[^%w]") and name:find("^aq%-monitor%-no%-") then
      for _, c in ipairs(g.caps) do d.caps_off[require("aq.custom").resolve(c)] = true end
    end
  end
  driver.lifecycle_handlers.infoChanged(driver, d, "infoChanged", { old_st_store = { preferences = d.preferences } })
end

local function events_since(d, mark, cap, attr)
  local out = {}
  for i = mark, #d.events do
    local e = d.events[i]
    if e.cap == cap and e.attr == attr then out[#out + 1] = e end
  end
  return out
end

T.case("숨기기: CO2가 1시간 null이면 숨김 프로필 요청(한 번·600초 뒤 재시도), 다시 오면 보이고 첫 값 state_change", function()
  reset()
  with_clock(1796256000, function(advance)
    local co2 = nil
    responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        local b = status_body(); b.co2_ppm = co2
        if co2 == nil then b.status.scd41 = "missing" end
        return { status = 200, json = b, local_ip = hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    ids["192.168.0.83"] = "h1"
    local d = new_device("aqmon-h1", { deviceIp = "192.168.0.83", apiToken = "tok", pollInterval = 30 })
    local persists = 0
    local set = d.set_field
    function d:set_field(k, v, o) if k == "aq_missing" and o and o.persist then persists = persists + 1 end set(self, k, v, o) end
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    T.eq(persists, 1, "null 시작에 한 번 저장")
    for _ = 1, 119 do advance(30); d.timers[1].fn() end -- 3570초
    T.eq(#d.meta_reqs, 0, "1시간 전")
    T.eq(persists, 1, "폴링마다 저장하지 않음")
    advance(30); d.timers[1].fn() -- 3600초
    T.eq(#d.meta_reqs, 1); T.eq(d.meta_reqs[1].profile, "aq-monitor-no-co2")
    for _ = 1, 19 do advance(30); d.timers[1].fn() end -- 요청 뒤 570초
    T.eq(#d.meta_reqs, 1, "반영 안 됐어도 600초 안에는 다시 안 함")
    advance(30); d.timers[1].fn()
    T.eq(#d.meta_reqs, 2, "600초 뒤 다시 시도")
    local subkey, ntimers, nstatus = d.fields.aq_sub_key, #d.timers, count("GET", "/api/status")
    apply_profile(d, "aq-monitor-no-co2")
    T.eq(count("GET", "/api/status"), nstatus + 1, "프로필 바뀌면 바로 한 번 폴링")
    T.eq(#d.timers, ntimers, "폴링 타이머 그대로"); T.eq(d.fields.aq_sub_key, subkey, "구독 그대로")
    T.eq(d.preferences.apiToken, "tok")
    local mark = #d.events + 1
    for _ = 1, 30 do advance(30); d.timers[1].fn() end
    T.eq(#d.meta_reqs, 2, "숨긴 뒤에는 요청 없음")
    T.truthy(find_event({ events = { table.unpack(d.events, mark) } }, NS .. ".sensorStatus", "summary"), "센서 상태는 남음")
    -- 값이 다시 옴 → 바로 보임 요청, 반영 전 CO2 이벤트는 안 보냄, 반영 뒤 첫 값에 state_change
    co2 = 645
    mark = #d.events + 1
    advance(30); d.timers[1].fn()
    T.eq(#d.meta_reqs, 3); T.eq(d.meta_reqs[3].profile, "aq-monitor")
    T.eq(#events_since(d, mark, "carbonDioxideMeasurement", "carbonDioxide"), 0, "숨긴 동안은 보내지 않음")
    T.eq(persists, 2, "null 끝에 한 번 저장")
    apply_profile(d, "aq-monitor")
    local ev = events_since(d, mark, "carbonDioxideMeasurement", "carbonDioxide")
    T.eq(#ev, 1, "프로필 바뀐 즉시 폴링으로 채움"); T.eq(ev[1].value, 645); T.eq(ev[1].state_change, true)
    advance(30); d.timers[1].fn()
    T.eq(#d.meta_reqs, 3)
    ev = events_since(d, mark, "carbonDioxideMeasurement", "carbonDioxide")
    T.is_nil(ev[#ev].state_change, "그 뒤는 평소대로")
  end)
end)

T.case("숨기기: 기기 전체가 응답 없으면 오프라인만 (숨기지 않음), 재시작 뒤에도 null 시작 시각 유지", function()
  reset()
  with_clock(1796256000, function(advance)
    local down = false
    responder = function(ip, port, method, path, opts)
      if down then return nil, "timeout" end
      if method == "GET" and path == "/api/status" then
        local b = status_body(); b.co2_ppm = nil
        return { status = 200, json = b, local_ip = hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    ids["192.168.0.84"] = "h2"
    local d = new_device("aqmon-h2", { deviceIp = "192.168.0.84", apiToken = "tok", pollInterval = 30 })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    local since = d.fields.aq_missing.co2
    down = true
    for _ = 1, 240 do advance(30); d.timers[1].fn() end -- 2시간 응답 없음
    T.eq(d.online_state, false)
    T.eq(#d.meta_reqs, 0, "응답 없는 동안은 숨기지 않음")
    -- 드라이버 재시작: 영구 저장된 기록만 남은 새 기기 객체
    local keep = responder
    reset()
    responder, ids["192.168.0.84"] = keep, "h2"
    down = false
    local d2 = new_device("aqmon-h2", { deviceIp = "192.168.0.84", apiToken = "tok", pollInterval = 30 })
    d2.fields.aq_missing = { co2 = since }
    driver.lifecycle_handlers.init(driver, d2)
    d2.first()
    T.eq(#d2.meta_reqs, 1, "재시작 뒤 첫 폴링에서 바로 (null이 1시간 넘게 이어짐)")
    T.eq(d2.meta_reqs[1].profile, "aq-monitor-no-co2")
  end)
end)

T.case("숨기기: 모두 null이면 모든 묶음 숨김, 센서 상태·새로고침은 프로필에 남음", function()
  reset()
  with_clock(1796256000, function(advance)
    responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        return { status = 200, json = { status = { sen68 = "missing", scd41 = "missing", sht45 = "missing", ze07 = "missing" } },
          local_ip = hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    ids["192.168.0.85"] = "h3"
    local d = new_device("aqmon-h3", { deviceIp = "192.168.0.85", apiToken = "tok", pollInterval = 30 })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    advance(3600); d.timers[1].fn()
    T.eq(d.meta_reqs[1].profile, "aq-monitor-no-co2-co-th-sen")
    apply_profile(d, "aq-monitor-no-co2-co-th-sen")
    T.truthy(d:supports_capability_by_id(NS .. ".sensorStatus") and d:supports_capability_by_id("refresh"))
    local mark = #d.events + 1
    advance(30); d.timers[1].fn()
    T.truthy(#events_since(d, mark, NS .. ".sensorStatus", "summary") == 1)
  end)
end)

---------------------------------------------------------------- 정리
for _, k in ipairs(STUBS) do package.loaded[k] = saved[k] end
return T
