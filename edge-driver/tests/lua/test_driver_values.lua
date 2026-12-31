-- init.lua 흐름 시험: 같은 값 5분 갱신(aq.refresh)과 1시간 없는 값 숨기기(aq.presence)
local T = require "testlib"
local E = require("driver_env").start()
local driver = E.driver
local new_device, status_body, ok_responder, count, reset = E.new_device, E.status_body, E.ok_responder, E.count, E.reset
local find_event, with_clock, changes, apply_profile, events_since = E.find_event, E.with_clock, E.changes, E.apply_profile, E.events_since
local NS = E.NS

T.case("5분 갱신: 같은 값은 300초 지나면 state_change, 센서 상태 문구는 빼고, 바뀐 값은 표시 없이", function()
  reset()
  with_clock(1796256000, function(advance)
    local co2 = 612
    E.responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        return { status = 200, json = status_body({ co2_ppm = co2 }), local_ip = E.hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    E.ids["192.168.0.81"] = "r1"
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
    E.responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        return { status = 200, json = body, local_ip = E.hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    E.ids["192.168.0.82"] = "r2"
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

T.case("숨기기: CO2가 1시간 null이면 숨김 프로필 요청(한 번·600초 뒤 재시도), 다시 오면 보이고 첫 값 state_change", function()
  reset()
  with_clock(1796256000, function(advance)
    local co2 = nil
    E.responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        local b = status_body(); b.co2_ppm = co2
        if co2 == nil then b.status.scd41 = "missing" end
        return { status = 200, json = b, local_ip = E.hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    E.ids["192.168.0.83"] = "h1"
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
    E.responder = function(ip, port, method, path, opts)
      if down then return nil, "timeout" end
      if method == "GET" and path == "/api/status" then
        local b = status_body(); b.co2_ppm = nil
        return { status = 200, json = b, local_ip = E.hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    E.ids["192.168.0.84"] = "h2"
    local d = new_device("aqmon-h2", { deviceIp = "192.168.0.84", apiToken = "tok", pollInterval = 30 })
    driver.lifecycle_handlers.init(driver, d)
    d.first()
    local since = d.fields.aq_missing.co2
    down = true
    for _ = 1, 240 do advance(30); d.timers[1].fn() end -- 2시간 응답 없음
    T.eq(d.online_state, false)
    T.eq(#d.meta_reqs, 0, "응답 없는 동안은 숨기지 않음")
    -- 드라이버 재시작: 영구 저장된 기록만 남은 새 기기 객체
    local keep = E.responder
    reset()
    E.responder, E.ids["192.168.0.84"] = keep, "h2"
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
    E.responder = function(ip, port, method, path, opts)
      if method == "GET" and path == "/api/status" then
        return { status = 200, json = { status = { sen68 = "missing", scd41 = "missing", sht45 = "missing", ze07 = "missing" } },
          local_ip = E.hub_ip, headers = {} }
      end
      return ok_responder(ip, port, method, path, opts)
    end
    E.ids["192.168.0.85"] = "h3"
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

E.finish()
return T
