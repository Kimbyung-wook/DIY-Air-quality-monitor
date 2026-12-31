-- init.lua 흐름 시험 환경: SmartThings 라이브러리(st.*, cosock)와 HTTP 클라이언트를 가짜로 바꿔 드라이버를 띄움.
-- 시험 파일마다 start()로 새 드라이버를 만들고, 끝에서 E.finish()로 진짜 모듈을 되돌림.
-- 시험이 바꾸는 값(requests, responder, ids, mdns_found, logs, hub_ip)은 E의 필드 (reset이 새 표로 바꾸므로 지역 변수로 잡지 말 것)
local M = {}

-- 가짜로 바꾸거나 새로 읽을 모듈. aq.*는 가짜 client 등을 require로 잡으므로 모두 새로 읽음
local function is_driver_module(name)
  return name == "init" or name == "log" or name:find("^st%.") ~= nil or name:find("^aq%.") ~= nil
end

function M.start()
  local E = { logs = {}, mdns_found = {}, requests = {}, ids = {}, hub_ip = "192.168.0.10" }

  local saved = {}
  for k, v in pairs(package.loaded) do
    if is_driver_module(k) then saved[k] = v end
  end
  for k in pairs(saved) do package.loaded[k] = nil end
  function E.finish()
    for k in pairs(package.loaded) do
      if is_driver_module(k) then package.loaded[k] = nil end
    end
    for k, v in pairs(saved) do package.loaded[k] = v end
  end

  ---------------------------------------------------------------- 가짜 모듈
  package.loaded["log"] = {
    info = function(m) E.logs[#E.logs + 1] = "I " .. m end,
    warn = function(m) E.logs[#E.logs + 1] = "W " .. m end,
    error = function(m) E.logs[#E.logs + 1] = "E " .. m end,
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

  package.loaded["st.mdns"] = { discover = function(svc, dom)
    assert(svc == "_aqmon._tcp" and dom == "local")
    return { found = E.mdns_found }
  end }

  -- HTTP 요청 가짜: E.responder(ip, port, method, path, opts) → res, err
  package.loaded["aq.client"] = { request = function(ip, port, method, path, opts)
    E.requests[#E.requests + 1] = { ip = ip, port = port, method = method, path = path, opts = opts or {} }
    return E.responder(ip, port, method, path, opts or {})
  end }

  package.loaded["aq.push_server"] = { start = function(driver, cb)
    driver.aq_server = driver.aq_server or { port = 39500 }
    E.push_cb = cb
    return driver.aq_server
  end }

  require "init" -- 드라이버 정의 (driver:run()은 가짜)
  local driver = the_driver
  E.driver = driver
  -- 커스텀 capability 네임스페이스: set_namespace.py로 바꾼 값을 그대로 씀 (자리표시든 실제 값이든)
  E.NS = require("aq.custom").NAMESPACE

  ---------------------------------------------------------------- 가짜 기기
  function E.new_device(dni, prefs)
    local d = { device_network_id = dni, label = "AQ", preferences = prefs or {}, fields = {},
      events = {}, online_state = nil, timers = {} }
    function d:get_field(k) return self.fields[k] end
    function d:set_field(k, v) self.fields[k] = v end
    function d:emit_event(e) self.events[#self.events + 1] = e end
    function d:online() self.online_state = true end
    function d:offline() self.online_state = false end
    -- 프로필: caps_off = 지금 프로필에 없는 capability ID. try_update_metadata는 요청만 쌓고,
    -- 시험이 E.apply_profile(d, 이름)으로 플랫폼 반영(+ infoChanged)을 흉내 냄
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

  function E.status_body(over)
    return {
      pm1 = 3.2, pm25 = 5.1, pm4 = 6.0, pm10 = 6.8, voc_index = 102, nox_index = 1, hcho_ppb = 12.5,
      co2_ppm = over and over.co2_ppm or 612, co_ppm = 0.4, temp_c = 23.41, rh = 42.3,
      status = { sen68 = "ok", scd41 = "ok", sht45 = "ok", ze07 = "ok" },
    }
  end

  -- E.ids: IP → 장비 ID (/api/info device_id). 표에 없는 IP는 device_id 없는 예전 펌웨어처럼 응답
  function E.ok_responder(ip, _, method, path)
    if method == "GET" and path == "/api/status" then
      return { status = 200, json = E.status_body(), local_ip = E.hub_ip, headers = {} }
    end
    if method == "GET" and path == "/api/info" then
      return { status = 200, json = { device_id = E.ids[ip], fw_version = "t" }, local_ip = E.hub_ip, headers = {} }
    end
    if path == "/api/pair" then -- 기본: 허브 연결 창이 닫혀 있음
      return { status = 403, json = { error = "closed" }, local_ip = E.hub_ip, headers = {} }
    end
    return { status = 200, headers = {}, local_ip = E.hub_ip }
  end

  function E.count(method, path)
    local n = 0
    for _, r in ipairs(E.requests) do
      if r.method == method and r.path == path then n = n + 1 end
    end
    return n
  end

  function E.reset()
    driver.devices = {}
    driver.created = {}
    driver.aq_pending = nil
    E.requests = {}
    E.logs = {}
    E.ids = {}
    E.mdns_found = {}
    E.responder = E.ok_responder
  end

  function E.find_event(d, cap, attr)
    local found
    for _, e in ipairs(d.events) do
      if e.cap == cap and e.attr == attr then found = e end
    end
    return found
  end

  function E.mdns_entry(name, ip, txt_id)
    return { service_info = { name = name, service_type = "_aqmon._tcp" },
             host_info = { address = ip, port = 80 },
             txt = txt_id and { text = { "id=" .. txt_id } } or nil }
  end

  function E.has_log(text)
    for _, m in ipairs(E.logs) do if m:find(text, 1, true) then return true end end
    return false
  end

  function E.with_clock(start, fn)
    local real_time = os.time
    local now = start
    os.time = function() return now end
    local ok, err = pcall(fn, function(dt) now = now + dt end)
    os.time = real_time
    if not ok then error(err, 0) end
  end

  function E.changes(d, from)
    local out = {}
    for i = from, #d.events do
      local e = d.events[i]
      if e.state_change then out[e.cap .. "." .. e.attr] = true end
    end
    return out
  end

  -- 플랫폼이 프로필을 바꾼 것처럼: caps_off를 그 프로필에 맞추고 infoChanged (설정은 그대로)
  function E.apply_profile(d, name)
    d.caps_off = {}
    for _, g in ipairs(require("aq.presence").GROUPS) do
      if name:find("-" .. g.id .. "%f[^%w]") and name:find("^aq%-monitor%-no%-") then
        for _, c in ipairs(g.caps) do d.caps_off[require("aq.custom").resolve(c)] = true end
      end
    end
    driver.lifecycle_handlers.infoChanged(driver, d, "infoChanged", { old_st_store = { preferences = d.preferences } })
  end

  function E.events_since(d, mark, cap, attr)
    local out = {}
    for i = mark, #d.events do
      local e = d.events[i]
      if e.cap == cap and e.attr == attr then out[#out + 1] = e end
    end
    return out
  end

  return E
end

return M
