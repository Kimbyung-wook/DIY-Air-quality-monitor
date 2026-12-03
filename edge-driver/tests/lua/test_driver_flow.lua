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
    local f = function(arg) return { cap = id, attr = attr, value = arg.value, unit = arg.unit } end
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

T.case("검색: 못 찾으면 수동 기기 하나만", function()
  reset()
  mdns_found = {}
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 1)
  T.eq(driver.created[1].device_network_id, "aqmon-manual")
  new_device("aqmon-manual", {})
  driver.created = {}
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0)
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

---------------------------------------------------------------- 정리
for _, k in ipairs(STUBS) do package.loaded[k] = saved[k] end
return T
