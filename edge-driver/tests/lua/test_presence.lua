local T = require "testlib"
local p = require "aq.presence"

local function doc(over)
  local d = { pm1 = 3, pm25 = 5, pm10 = 7, hcho_ppb = 12, voc_index = 100, nox_index = 1,
    co2_ppm = 612, co_ppm = 0.5, temp_c = 23.4, rh = 42 }
  for k, v in pairs(over or {}) do d[k] = v end
  return d
end
local NULL = false -- 숫자가 아니면 null과 같게 침 (dkjson null = nil)

T.case("모두 오면 기록 없음, 프로필 aq-monitor", function()
  local m = {}
  T.eq(p.update(m, doc(), 1000), false)
  T.eq(next(m), nil)
  T.eq(p.profile_name(p.hidden(m, 1000)), "aq-monitor")
end)

T.case("null 시작에만 기록(저장), 1시간 전엔 보임, 1시간에 숨김", function()
  local m = {}
  T.eq(p.update(m, doc({ co2_ppm = NULL }), 1000), true, "시작 → 저장")
  T.eq(m.co2, 1000)
  T.eq(p.update(m, doc({ co2_ppm = NULL }), 1030), false, "계속 null → 저장 안 함")
  T.eq(p.hidden(m, 4599).co2, nil)
  T.eq(p.hidden(m, 4600).co2, true)
  T.eq(p.profile_name(p.hidden(m, 4600)), "aq-monitor-no-co2")
end)

T.case("값이 다시 오면 바로 보임 (기록 지움·저장)", function()
  local m = { co2 = 0 }
  T.eq(p.hidden(m, 5000).co2, true)
  T.eq(p.update(m, doc(), 5000), true)
  T.is_nil(m.co2)
  T.eq(p.profile_name(p.hidden(m, 5000)), "aq-monitor")
end)

T.case("같은 값이 계속(CO 0.5)은 숨기지 않음", function()
  local m = {}
  for t = 0, 7200, 30 do p.update(m, doc(), t) end
  T.eq(next(p.hidden(m, 7200)), nil)
end)

T.case("묶음은 모두 null일 때만: 온도만 null이면 안 숨김, 온습도 모두 null이면 숨김", function()
  local m = {}
  p.update(m, doc({ temp_c = NULL }), 0)
  T.eq(p.hidden(m, 4000).th, nil)
  p.update(m, doc({ temp_c = NULL, rh = NULL }), 100)
  T.eq(p.hidden(m, 3699).th, nil)
  T.eq(p.hidden(m, 3700).th, true)
end)

T.case("SEN68 묶음: 미세먼지·HCHO·VOC·NOx 모두 null", function()
  local m = {}
  local d = doc({ pm1 = NULL, pm25 = NULL, pm10 = NULL, hcho_ppb = NULL, voc_index = NULL })
  p.update(m, d, 0)
  T.eq(p.hidden(m, 9999).sen, nil, "NOx가 남아 있음")
  d.nox_index = NULL
  p.update(m, d, 0)
  T.eq(p.hidden(m, 3600).sen, true)
end)

T.case("여러 묶음 조합 이름, 시계가 뒤로 가면 지금부터", function()
  local m = {}
  p.update(m, doc({ co2_ppm = NULL, co_ppm = NULL, temp_c = NULL, rh = NULL }), 10000)
  T.eq(p.profile_name(p.hidden(m, 13600)), "aq-monitor-no-co2-co-th")
  T.eq(p.update(m, doc({ co2_ppm = NULL }), 500), true, "시계가 뒤로 → 다시 기록")
  T.eq(m.co2, 500)
  T.eq(p.hidden(m, 4099).co2, nil)
end)

T.case("조합 16개, 이름이 모두 다름", function()
  local all = p.all_profiles()
  T.eq(#all, 16)
  local seen = {}
  for _, e in ipairs(all) do
    T.is_nil(seen[e.name], e.name); seen[e.name] = true
  end
  T.truthy(seen["aq-monitor"] and seen["aq-monitor-no-co2-co-th-sen"])
end)

T.case("프로필 요청: 같으면 안 함, 같은 요청은 600초 안에 다시 안 함, 시계가 뒤로 가면 다시", function()
  T.eq(p.should_request("aq-monitor", "aq-monitor", nil, 0, 600), false)
  T.eq(p.should_request("aq-monitor", "aq-monitor-no-co2", nil, 0, 600), true)
  local req = { name = "aq-monitor-no-co2", at = 1000 }
  T.eq(p.should_request("aq-monitor", "aq-monitor-no-co2", req, 1599, 600), false)
  T.eq(p.should_request("aq-monitor", "aq-monitor-no-co2", req, 1600, 600), true, "안 바뀌었으면 다시")
  T.eq(p.should_request("aq-monitor", "aq-monitor-no-th", req, 1100, 600), true, "다른 요청은 바로")
  T.eq(p.should_request("aq-monitor", "aq-monitor-no-co2", req, 900, 600), true)
end)

return T
