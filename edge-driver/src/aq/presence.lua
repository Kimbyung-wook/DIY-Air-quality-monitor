-- 1시간 넘게 보고되지 않은(null) 측정값 묶음을 앱에서 숨기는 판단 (순수 로직, 2026-12-25 사용자
-- "1시간 이상 보고 되지 않은 값이면 안나오게 해줄래? Co2 수치가 계속 떠있어서 오해가 생기겠어.").
--
-- 숨기는 방법: 묶음 조합마다 프로필을 하나씩 두고(profiles/, tools/gen_profiles.py가 만듦)
-- device:try_update_metadata({ profile = 이름 })으로 바꿈. 이 방법은 LAN 드라이버에 공식 문서로 있음
-- (device.html try_update_metadata). 선택 capability(모듈형 프로필, optional_component_capabilities)는
-- SmartThings 자체 Matter 드라이버에만 쓰이고 공개 문서가 없어 쓰지 않음.
--
-- 묶음(숨기는 단위) = 값이 함께 끊기는 단위: CO2(SCD41) · CO(ZE07) · 온습도(대표 온습도) · SEN68 측정값
--   묶음 안의 값이 모두 null인 채 HIDE_AFTER_S가 지나면 숨김, 하나라도 오면 바로 다시 보임
--   묶음 안 일부만 null이면 숨기지 않음 (그 값은 지금처럼 마지막 값이 남음)
-- 기록 missing[묶음] = null이 시작된 시각. 바뀔 때만(시작·끝) 영구 저장 → 폴링마다 저장하지 않음.
--   기록이 없으면(첫 실행) 그때부터 셈. 시계가 뒤로 가면 지금부터 다시 셈.
-- 폴링에 성공한 응답만 셈 (기기 전체가 응답하지 않으면 지금처럼 오프라인, 숨기지 않음)

local M = {}

M.HIDE_AFTER_S = 3600

M.GROUPS = {
  { id = "co2", keys = { "co2_ppm" }, caps = { "carbonDioxideMeasurement" } },
  { id = "co", keys = { "co_ppm" }, caps = { "carbonMonoxideMeasurement" } },
  { id = "th", keys = { "temp_c", "rh" }, caps = { "temperatureMeasurement", "relativeHumidityMeasurement" } },
  { id = "sen", keys = { "pm1", "pm25", "pm10", "hcho_ppb", "voc_index", "nox_index" },
    caps = { "veryFineDustSensor", "fineDustSensor", "dustSensor", "formaldehydeMeasurement",
      "custom.vocIndex", "custom.noxIndex" } },
}

M.BASE_PROFILE = "aq-monitor"

local function is_num(v)
  return type(v) == "number" and v == v and v ~= math.huge and v ~= -math.huge
end

-- 응답 doc으로 missing 기록 갱신. 반환: 기록이 바뀌었으면 true (그때만 영구 저장)
function M.update(missing, doc, now)
  local changed = false
  for _, g in ipairs(M.GROUPS) do
    local any = false
    for _, k in ipairs(g.keys) do
      if is_num(doc[k]) then any = true break end
    end
    local since = missing[g.id]
    if any then
      if since ~= nil then missing[g.id] = nil; changed = true end
    elseif since == nil or now < since then
      missing[g.id] = now
      changed = true
    end
  end
  return changed
end

-- 숨길 묶음 { co2 = true, ... }
function M.hidden(missing, now)
  local h = {}
  for _, g in ipairs(M.GROUPS) do
    local since = missing[g.id]
    if since and now - since >= M.HIDE_AFTER_S then h[g.id] = true end
  end
  return h
end

-- 숨길 묶음 → 프로필 이름 (GROUPS 순서로): {} → aq-monitor, {co2, th} → aq-monitor-no-co2-th
function M.profile_name(hidden)
  local parts = {}
  for _, g in ipairs(M.GROUPS) do
    if hidden[g.id] then parts[#parts + 1] = g.id end
  end
  if #parts == 0 then return M.BASE_PROFILE end
  return M.BASE_PROFILE .. "-no-" .. table.concat(parts, "-")
end

-- 모든 조합의 { name, hidden } (프로필 파일 확인용)
function M.all_profiles()
  local out = {}
  local n = #M.GROUPS
  for mask = 0, (1 << n) - 1 do
    local h = {}
    for i, g in ipairs(M.GROUPS) do
      if mask & (1 << (i - 1)) ~= 0 then h[g.id] = true end
    end
    out[#out + 1] = { name = M.profile_name(h), hidden = h }
  end
  return out
end

-- capability(convert의 cap 이름) → 묶음 id
M.GROUP_OF_CAP = {}
for _, g in ipairs(M.GROUPS) do
  for _, c in ipairs(g.caps) do M.GROUP_OF_CAP[c] = g.id end
end

-- 프로필 바꾸기 요청을 보낼지. req = 지난 요청 { name, at } 또는 nil
--   지금 프로필이 원하는 것과 같으면 안 보냄, 같은 요청은 retry_s 안에 다시 안 보냄 (실패하면 그 뒤 다시)
function M.should_request(current_name, want_name, req, now, retry_s)
  if current_name == want_name then return false end
  if req and req.name == want_name and now >= req.at and now - req.at < retry_s then return false end
  return true
end

return M
