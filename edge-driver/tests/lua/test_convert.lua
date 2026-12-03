local T = require "testlib"
local c = require "aq.convert"
local custom = require "aq.custom"

local MU = "\u{3BC}g/m^3"

local function example()
  -- /api/status 응답 예시 (docs/spec/design.md DES-NET-03)
  return {
    pm1 = 3.2, pm25 = 5.1, pm4 = 6.0, pm10 = 6.8,
    voc_index = 102, nox_index = 1, hcho_ppb = 12.5,
    co2_ppm = 612, co_ppm = 0.4, temp_c = 23.41, rh = 42.3,
    wifi_rssi = -58,
    status = { sen68 = "ok", scd41 = "ok", sht45 = "ok", ze07 = "ok" },
    uptime_s = 12345,
  }
end

T.case("단위 문자열은 그리스 mu(U+03BC)", function()
  T.eq(c.UNIT_UGM3, MU)
  T.eq(#c.UNIT_UGM3, 7, "바이트 수 (mu 2바이트 + g/m^3)")
  T.eq(c.UNIT_UGM3:byte(1), 0xCE)
  T.eq(c.UNIT_UGM3:byte(2), 0xBC)
end)

T.case("예시 JSON → PM 이벤트 (정수, μg/m^3)", function()
  local ev = c.status_to_events(example())
  local e = T.find(ev, "veryFineDustSensor", "veryFineDustLevel")
  T.eq(e.value, 3); T.eq(math.type(e.value), "integer"); T.eq(e.unit, MU)
  e = T.find(ev, "fineDustSensor", "fineDustLevel"); T.eq(e.value, 5); T.eq(math.type(e.value), "integer")
  e = T.find(ev, "dustSensor", "dustLevel"); T.eq(e.value, 7)
  e = T.find(ev, "dustSensor", "fineDustLevel"); T.eq(e.value, 5)
end)

T.case("예시 JSON → 가스·온습도", function()
  local ev = c.status_to_events(example())
  local e = T.find(ev, "carbonDioxideMeasurement", "carbonDioxide"); T.eq(e.value, 612); T.eq(e.unit, "ppm")
  e = T.find(ev, "carbonMonoxideMeasurement", "carbonMonoxideLevel"); T.near(e.value, 0.4); T.eq(e.unit, "ppm")
  e = T.find(ev, "formaldehydeMeasurement", "formaldehydeLevel"); T.near(e.value, 0.013, 1e-9); T.eq(e.unit, "ppm")
  e = T.find(ev, "temperatureMeasurement", "temperature"); T.near(e.value, 23.4); T.eq(e.unit, "C")
  e = T.find(ev, "relativeHumidityMeasurement", "humidity"); T.near(e.value, 42.3); T.eq(e.unit, "%")
end)

T.case("커스텀 지수: 단위 없음, 정수", function()
  local ev = c.status_to_events(example())
  local e = T.find(ev, "custom.vocIndex", "vocIndex"); T.eq(e.value, 102); T.is_nil(e.unit)
  e = T.find(ev, "custom.noxIndex", "noxIndex"); T.eq(e.value, 1)
  e = T.find(ev, "custom.sensorStatus", "summary"); T.eq(e.value, "정상")
end)

T.case("이벤트 개수: 값 11개 + 상태 1개", function()
  T.eq(#c.status_to_events(example()), 12)
end)

T.case("null(없음) 값은 건너뜀", function()
  local d = example()
  d.co2_ppm = nil; d.nox_index = nil
  d.status.scd41 = "error"
  local ev = c.status_to_events(d)
  T.is_nil(T.find(ev, "carbonDioxideMeasurement", "carbonDioxide"))
  T.is_nil(T.find(ev, "custom.noxIndex", "noxIndex"))
  T.truthy(T.find(ev, "fineDustSensor", "fineDustLevel"))
  T.eq(T.find(ev, "custom.sensorStatus", "summary").value, "scd41: 오류")
end)

T.case("json.null 표식·문자열·NaN도 건너뜀", function()
  local d = example()
  d.pm25 = setmetatable({}, { __tojson = function() return "null" end })
  d.co_ppm = "0.4"
  d.rh = 0 / 0
  d.temp_c = math.huge
  local ev = c.status_to_events(d)
  T.is_nil(T.find(ev, "fineDustSensor", "fineDustLevel"))
  T.is_nil(T.find(ev, "carbonMonoxideMeasurement", "carbonMonoxideLevel"))
  T.is_nil(T.find(ev, "relativeHumidityMeasurement", "humidity"))
  T.is_nil(T.find(ev, "temperatureMeasurement", "temperature"))
end)

T.case("범위 밖 값은 잘라냄", function()
  local d = { rh = 104.2, voc_index = 900, pm25 = -3 }
  local ev = c.status_to_events(d)
  T.near(T.find(ev, "relativeHumidityMeasurement", "humidity").value, 100)
  T.eq(T.find(ev, "custom.vocIndex", "vocIndex").value, 500)
  T.eq(T.find(ev, "fineDustSensor", "fineDustLevel").value, 0)
end)

T.case("반올림 경계", function()
  T.eq(T.find(c.status_to_events({ pm25 = 12.5 }), "fineDustSensor", "fineDustLevel").value, 13)
  T.eq(T.find(c.status_to_events({ pm25 = 12.49 }), "fineDustSensor", "fineDustLevel").value, 12)
  T.near(T.find(c.status_to_events({ hcho_ppb = 80 }), "formaldehydeMeasurement", "formaldehydeLevel").value, 0.08)
  T.near(T.find(c.status_to_events({ temp_c = -5.06 }), "temperatureMeasurement", "temperature").value, -5.1)
end)

T.case("status 표가 없거나 이상해도 오류 없음", function()
  T.eq(#c.status_to_events(nil), 0)
  T.eq(#c.status_to_events("x"), 0)
  local ev = c.status_to_events({})
  T.eq(#ev, 1)
  T.eq(ev[1].value, "상태 없음")
end)

T.case("여러 센서 오류 요약 (순서 고정)", function()
  local s = c.sensor_summary({ sen68 = "ok", scd41 = "error", sht45 = "ok", ze07 = "timeout" })
  T.eq(s, "scd41: 오류, ze07: timeout")
  T.eq(c.sensor_summary({ sen68 = "warmup", ze07 = "missing" }), "sen68: 예열 중, ze07: 없음")
  local s2, ok = c.sensor_summary({ sen68 = "ok" })
  T.eq(s2, "정상"); T.eq(ok, true)
end)

T.case("push 설명", function()
  T.eq(c.push_description({ event = "sensor_error", value = "scd41", ts = 1 }), "scd41: 오류")
  T.eq(c.push_description({ event = "sensor_ok", value = "scd41", ts = 2 }), "scd41: 복구")
  T.eq(c.push_description({ event = "reboot" }), "reboot")
  T.is_nil(c.push_description({}))
  T.is_nil(c.push_description(nil))
end)

T.case("IP preference 해석", function()
  local ip, port = c.parse_host_port("192.168.0.20", 80)
  T.eq(ip, "192.168.0.20"); T.eq(port, 80)
  ip, port = c.parse_host_port(" 10.0.0.5:8080 ")
  T.eq(ip, "10.0.0.5"); T.eq(port, 8080); T.eq(math.type(port), "integer")
  T.is_nil(c.parse_host_port(""))
  T.is_nil(c.parse_host_port(nil))
  T.is_nil(c.parse_host_port("aqmonitor.local"))
  T.is_nil(c.parse_host_port("1.2.3"))
  T.is_nil(c.parse_host_port("1.2.3.256"))
  T.is_nil(c.parse_host_port("1.2.3.4:70000"))
end)

T.case("구독 본문", function()
  T.eq(c.subscribe_body("192.168.0.10", 39500), '{"host":"192.168.0.10","port":39500}')
  T.eq(c.subscribe_body("192.168.0.10", 39500, 1796256000), '{"host":"192.168.0.10","port":39500,"time":1796256000}')
  T.eq(c.subscribe_body("h", 1, 1796256000.7), '{"host":"h","port":1,"time":1796256000}', "정수로")
  T.eq(c.subscribe_body("h", 1, 1704067199), '{"host":"h","port":1}', "2024년 전이면 time 뺌")
  T.eq(c.subscribe_body("h", 1, 1704067200), '{"host":"h","port":1,"time":1704067200}')
end)

T.case("폴링 주기", function()
  T.eq(c.poll_interval(nil), 30)
  T.eq(c.poll_interval(5), 10)
  T.eq(c.poll_interval(60), 60)
  T.eq(c.poll_interval(99999), 3600)
  T.eq(c.poll_interval("45"), 45)
end)

T.case("커스텀 ID 변환", function()
  local old = custom.NAMESPACE
  custom.NAMESPACE = "myns"
  T.eq(custom.resolve("custom.vocIndex"), "myns.vocIndex")
  T.eq(custom.resolve("fineDustSensor"), "fineDustSensor")
  custom.NAMESPACE = old
end)

T.case("장비 ID: TXT 우선, 없으면 인스턴스 이름 aqmon-xxxx", function()
  T.eq(c.device_id("a1b2", "aqmon-ffff"), "a1b2")
  T.eq(c.device_id("A1B2", nil), "a1b2")
  T.eq(c.device_id(nil, "aqmon-a1b2"), "a1b2")
  T.eq(c.device_id("", "AQMON-C3D4"), "c3d4")
  T.eq(c.device_id(nil, "my sensor"), "mysensor")
  T.is_nil(c.device_id(nil, nil))
  T.is_nil(c.device_id("--", "--"))
end)

T.case("DNI ↔ 장비 ID (aqmon-aqmon-xxxx가 되지 않게)", function()
  T.eq(c.dni_for_id(c.device_id(nil, "aqmon-a1b2")), "aqmon-a1b2")
  T.eq(c.id_from_dni("aqmon-a1b2"), "a1b2")
  T.is_nil(c.id_from_dni("aqmon-manual"))
  T.is_nil(c.id_from_dni("other"))
end)

T.case("TXT 해석: 여러 모양", function()
  T.eq(c.parse_txt({ text = { "id=a1b2", "fw=0.3.1" } }).id, "a1b2")
  T.eq(c.parse_txt({ text = { "id=a1b2", "fw=0.3.1" } }).fw, "0.3.1")
  T.eq(c.parse_txt({ "ID=c3d4" }).id, "c3d4")
  T.eq(c.parse_txt({ id = "e5f6" }).id, "e5f6")
  T.eq(c.parse_txt({ text = { "fw=a=b" } }).fw, "a=b")
  T.is_nil(c.parse_txt(nil).id)
  T.is_nil(c.parse_txt({ text = { "noequals" } }).id)
end)

return T
