local T = require "testlib"
local r = require "aq.refresh"

local CAP, ATTR = "temperatureMeasurement", "temperature"

T.case("처음(재시작 뒤 첫 전송)은 표시 없음", function()
  local st = {}
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1000), false)
  T.eq(st[CAP .. "." .. ATTR].at, 1000)
end)

T.case("같은 값: 300초 전은 표시 없음, 300초에 state_change, 그 뒤 다시 300초", function()
  local st = {}
  r.force(st, CAP, ATTR, 23.4, "C", 1000)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1299), false)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1300), true)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1301), false)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1599), false)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1600), true)
end)

T.case("값이 바뀌면 표시 없이 보내고 그때부터 300초", function()
  local st = {}
  r.force(st, CAP, ATTR, 23.4, "C", 1000)
  T.eq(r.force(st, CAP, ATTR, 23.5, "C", 1299), false)
  T.eq(r.force(st, CAP, ATTR, 23.5, "C", 1300), false, "바뀐 지 1초")
  T.eq(r.force(st, CAP, ATTR, 23.5, "C", 1599), true)
end)

T.case("단위가 바뀌면 변화로 침", function()
  local st = {}
  r.force(st, CAP, ATTR, 23, "C", 1000)
  T.eq(r.force(st, CAP, ATTR, 23, "F", 1400), false)
  T.eq(r.force(st, CAP, ATTR, 23, "F", 1700), true)
end)

T.case("capability·속성별로 따로 셈", function()
  local st = {}
  r.force(st, CAP, ATTR, 23.4, "C", 1000)
  r.force(st, "relativeHumidityMeasurement", "humidity", 42, "%", 1200)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1300), true)
  T.eq(r.force(st, "relativeHumidityMeasurement", "humidity", 42, "%", 1300), false)
  T.eq(r.force(st, "relativeHumidityMeasurement", "humidity", 42, "%", 1500), true)
  T.eq(r.force(st, "dustSensor", "dustLevel", 5, nil, 1500), false, "처음 보는 속성")
end)

T.case("폴링 주기가 300초보다 길면 폴링마다 갱신", function()
  local st = {}
  r.force(st, CAP, ATTR, 23.4, "C", 0)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 600), true)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1200), true)
end)

T.case("시계가 뒤로 가면 표시 없이 지금부터 다시 셈", function()
  local st = {}
  r.force(st, CAP, ATTR, 23.4, "C", 5000)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1000), false)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1299), false)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1300), true)
end)

T.case("센서 상태 문구(custom.sensorStatus)는 5분 갱신에서 뺌", function()
  local st = {}
  r.force(st, "custom.sensorStatus", "summary", "정상", nil, 0)
  T.eq(r.force(st, "custom.sensorStatus", "summary", "정상", nil, 10000), false)
end)

T.case("숨겼다 다시 보이는 첫 값은 같은 값이어도 state_change, 그 뒤는 평소대로", function()
  local st = {}
  r.force(st, CAP, ATTR, 23.4, "C", 1000)
  r.mark_pending(st, CAP, ATTR)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1010), true)
  T.eq(r.force(st, CAP, ATTR, 23.4, "C", 1040), false)
  r.mark_pending(st, "custom.sensorStatus", "summary")
  T.is_nil(st["custom.sensorStatus.summary"], "센서 상태 문구는 표시 안 함")
end)

return T
