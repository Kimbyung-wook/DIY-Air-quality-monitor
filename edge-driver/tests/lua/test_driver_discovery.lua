-- init.lua 흐름 시험: 검색과 수동 기기 중복
local T = require "testlib"
local E = require("driver_env").start()
local driver = E.driver
local new_device, count, reset, find_event, mdns_entry = E.new_device, E.count, E.reset, E.find_event, E.mdns_entry
local NS = E.NS

T.case("검색: mDNS로 찾으면 그 이름으로 기기 생성", function()
  reset()
  E.mdns_found = { { service_info = { name = "aqmon-a1b2", service_type = "_aqmon._tcp" },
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
  E.mdns_found = { { service_info = { name = "aqmon-a1b2", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.20", port = 80 } } }
  new_device("aqmon-a1b2", {})
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0)
end)

T.case("검색: 못 찾으면 아무 기기도 만들지 않음 (DEC-ST-06)", function()
  reset()
  E.mdns_found = {}
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0, "빈 수동 기기를 만들면 안 됨")
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0, "검색을 반복해도 그대로")
end)

T.case("검색: 예전 수동 기기가 있어도 못 찾으면 그대로, 찾으면 장비 기기 추가", function()
  reset()
  new_device("aqmon-manual", {})
  E.mdns_found = {}
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0)
  E.mdns_found = { { service_info = { name = "aqmon-a1b2", service_type = "_aqmon._tcp" },
                   host_info = { address = "192.168.0.20", port = 80 } } }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 1)
  T.eq(driver.created[1].device_network_id, "aqmon-a1b2")
end)

T.case("검색: 장비 2대가 동시에 → 기기 2개, 각자 ID·IP", function()
  reset()
  E.mdns_found = { mdns_entry("aqmon-a1b2", "192.168.0.20", "a1b2"), mdns_entry("aqmon-c3d4", "192.168.0.21", "c3d4") }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 2)
  T.eq(driver.created[1].device_network_id, "aqmon-a1b2")
  T.eq(driver.created[2].device_network_id, "aqmon-c3d4")
  T.eq(driver.aq_pending["aqmon-c3d4"].ip, "192.168.0.21")
  -- 두 기기를 각각 init → 각자 IP로 폴링, 구독도 각자
  E.ids["192.168.0.20"], E.ids["192.168.0.21"] = "a1b2", "c3d4"
  local a = new_device("aqmon-a1b2", { apiToken = "t" })
  local b = new_device("aqmon-c3d4", { apiToken = "t" })
  driver.lifecycle_handlers.init(driver, a); driver.lifecycle_handlers.init(driver, b)
  a.first(); b.first()
  T.eq(a.online_state, true); T.eq(b.online_state, true)
  T.eq(a.fields.aq_ip, "192.168.0.20"); T.eq(b.fields.aq_ip, "192.168.0.21")
  T.eq(count("POST", "/api/subscribe"), 2)
  -- push는 보낸 IP의 기기로만
  T.eq(E.push_cb("192.168.0.21", { event = "sensor_error", value = "ze07" }), true)
  T.eq(b.events[#b.events].value ~= nil, true)
  local last_a = a.events[#a.events]
  T.eq(last_a.cap ~= NS .. ".sensorStatus" or last_a.value == "정상", true, "a는 그대로")
  -- 다시 검색해도 새로 만들지 않음, 한 대가 새로 나타나면 그것만
  driver.created = {}
  E.mdns_found[3] = mdns_entry("aqmon-e5f6", "192.168.0.22", "e5f6")
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 1)
  T.eq(driver.created[1].device_network_id, "aqmon-e5f6")
end)

T.case("검색: TXT id 없으면 인스턴스 이름에서, 같은 장비 중복 응답은 하나로", function()
  reset()
  E.mdns_found = { mdns_entry("aqmon-A1B2", "192.168.0.20"), mdns_entry("aqmon-a1b2", "fe80::1", "a1b2") }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 1)
  T.eq(driver.created[1].device_network_id, "aqmon-a1b2")
end)

T.case("수동 기기: /api/info device_id 저장 → 나중 mDNS 검색에서 같은 장비 안 만듦", function()
  reset()
  E.ids["192.168.0.20"] = "a1b2"
  local m = new_device("aqmon-manual", { deviceIp = "192.168.0.20" })
  driver.lifecycle_handlers.init(driver, m)
  m.first()
  T.eq(m.online_state, true)
  T.eq(m.fields.aq_device_id, "a1b2")
  E.mdns_found = { mdns_entry("aqmon-a1b2", "192.168.0.20", "a1b2") }
  driver.discovery(driver, {}, function() return true end)
  T.eq(#driver.created, 0)
end)

T.case("수동 기기가 이미 등록된 장비를 가리키면 중복 표시·오프라인", function()
  reset()
  E.ids["192.168.0.20"] = "a1b2"
  new_device("aqmon-a1b2", {})
  local m = new_device("aqmon-manual", { deviceIp = "192.168.0.20" })
  driver.lifecycle_handlers.init(driver, m)
  m.first()
  T.eq(m.online_state, false)
  T.eq(m.events[#m.events].value, "중복: a1b2 장비는 이미 등록됨. 이 기기를 삭제하세요")
  T.is_nil(m.fields.aq_device_id)
  T.eq(find_event(m, "fineDustSensor", "fineDustLevel"), nil, "값 이벤트 없음")
end)

E.finish()
return T
