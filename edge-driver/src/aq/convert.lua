-- /api/status JSON(디코드된 Lua 표) → capability 이벤트 목록.
-- 하드웨어·SmartThings 라이브러리에 의존하지 않는 순수 로직 (tests/에서 시험).
--
-- 반환 이벤트: { cap = "fineDustSensor", attr = "fineDustLevel", value = 5, unit = "μg/m^3" }
-- cap이 custom.* 이면 커스텀 capability (init.lua가 custom.lua의 실제 ID로 바꿈).
--
-- 단위는 SmartThings 공식 capability 정의 (2026-12-03 확인, docs/edge/capabilities.md):
--   *DustLevel: 정수, "μg/m^3" (그리스 문자 mu U+03BC)
--   carbonDioxide·carbonMonoxideLevel: "ppm", formaldehydeLevel: "ppm" | "mg/m^3" (ppb 없음)

local M = {}

M.UNIT_UGM3 = "\u{3BC}g/m^3"   -- μg/m^3 (U+03BC)

-- 센서 이름 → 그 센서가 내는 값 (센서가 오류면 값이 null로 올 수 있음)
M.SENSORS = { "sen68", "scd41", "sht45", "ze07" }

local function is_num(v)
  -- dkjson은 null을 nil로 주지만, json.null 같은 표식이 와도 숫자가 아니면 무시
  return type(v) == "number" and v == v and v ~= math.huge and v ~= -math.huge
end

local function round(v, digits)
  local m = 10 ^ (digits or 0)
  local r = math.floor(v * m + 0.5) / m
  if (digits or 0) == 0 then return math.tointeger(r) or r end
  return r
end
M.round = round

local function clamp(v, lo, hi)
  if lo and v < lo then return lo end
  if hi and v > hi then return hi end
  return v
end

-- ppb → ppm (formaldehydeMeasurement는 ppb 단위가 없음)
function M.ppb_to_ppm(ppb)
  return round(ppb / 1000, 3)
end

-- 값 매핑 표: JSON 키, capability, 속성, 단위, 변환
M.MAP = {
  { key = "pm1",  cap = "veryFineDustSensor", attr = "veryFineDustLevel", unit = M.UNIT_UGM3, digits = 0, min = 0 },
  { key = "pm25", cap = "fineDustSensor",     attr = "fineDustLevel",     unit = M.UNIT_UGM3, digits = 0, min = 0 },
  -- dustSensor는 dustLevel(PM10)과 fineDustLevel(PM2.5) 두 속성을 모두 가짐
  { key = "pm25", cap = "dustSensor",         attr = "fineDustLevel",     unit = M.UNIT_UGM3, digits = 0, min = 0 },
  { key = "pm10", cap = "dustSensor",         attr = "dustLevel",         unit = M.UNIT_UGM3, digits = 0, min = 0 },
  { key = "co2_ppm", cap = "carbonDioxideMeasurement",  attr = "carbonDioxide",       unit = "ppm", digits = 0, min = 0, max = 1000000 },
  { key = "co_ppm",  cap = "carbonMonoxideMeasurement", attr = "carbonMonoxideLevel", unit = "ppm", digits = 1, min = 0, max = 1000000 },
  { key = "hcho_ppb", cap = "formaldehydeMeasurement", attr = "formaldehydeLevel", unit = "ppm", digits = 3, min = 0, max = 1000000,
    convert = function(v) return v / 1000 end },
  { key = "temp_c", cap = "temperatureMeasurement",      attr = "temperature", unit = "C", digits = 1, min = -460, max = 10000 },
  { key = "rh",     cap = "relativeHumidityMeasurement", attr = "humidity",    unit = "%", digits = 1, min = 0, max = 100 },
  -- 커스텀 capability: 단위 없는 지수, 정수 0~500 (SEN68 VOC 1~500, NOx 1~500)
  { key = "voc_index", cap = "custom.vocIndex", attr = "vocIndex", digits = 0, min = 0, max = 500 },
  { key = "nox_index", cap = "custom.noxIndex", attr = "noxIndex", digits = 0, min = 0, max = 500 },
}

-- 펌웨어 센서 상태 값 (fw-integration 2026-12-03): ok / missing / warmup / error
M.STATUS_TEXT = { missing = "없음", warmup = "예열 중", error = "오류" }

-- status 표 → { 센서 = "ok" | "..." }, 정상 여부 요약 문자열
function M.sensor_summary(status)
  local bad = {}
  if type(status) ~= "table" then
    return "상태 없음", false
  end
  for _, name in ipairs(M.SENSORS) do
    local s = status[name]
    if s ~= nil and s ~= "ok" then
      bad[#bad + 1] = name .. ": " .. (M.STATUS_TEXT[s] or tostring(s))
    end
  end
  if #bad == 0 then return "정상", true end
  return table.concat(bad, ", "), false
end

-- 디코드된 /api/status 표 → 이벤트 목록
-- null(없음)이거나 숫자가 아닌 값은 건너뜀 (SmartThings는 null 값을 받지 않음, 마지막 값 유지)
function M.status_to_events(doc)
  local events = {}
  if type(doc) ~= "table" then return events end
  for _, m in ipairs(M.MAP) do
    local v = doc[m.key]
    if is_num(v) then
      if m.convert then v = m.convert(v) end
      v = clamp(round(v, m.digits), m.min, m.max)
      events[#events + 1] = { cap = m.cap, attr = m.attr, value = v, unit = m.unit }
    end
  end
  local summary = M.sensor_summary(doc.status)
  events[#events + 1] = { cap = "custom.sensorStatus", attr = "summary", value = summary }
  return events
end

-- push 본문 {"event":"sensor_error","value":"scd41","ts":12345} → 사람이 읽을 문자열
function M.push_description(doc)
  if type(doc) ~= "table" or type(doc.event) ~= "string" then return nil end
  if doc.event == "sensor_error" then
    return tostring(doc.value or "?") .. ": 오류"
  elseif doc.event == "sensor_ok" then
    return tostring(doc.value or "?") .. ": 복구"
  end
  return doc.event .. (doc.value ~= nil and (": " .. tostring(doc.value)) or "")
end

-- preference "192.168.0.20" 또는 "192.168.0.20:8080" → ip, port (잘못되면 nil)
function M.parse_host_port(s, default_port)
  if type(s) ~= "string" then return nil end
  s = s:match("^%s*(.-)%s*$")
  if s == "" then return nil end
  local ip, port = s:match("^([%d%.]+):(%d+)$")
  if not ip then ip, port = s:match("^([%d%.]+)$"), nil end
  if not ip then return nil end
  local parts = {}
  for p in ip:gmatch("[^%.]+") do parts[#parts + 1] = tonumber(p) end
  if #parts ~= 4 then return nil end
  for _, p in ipairs(parts) do
    if not p or p > 255 then return nil end
  end
  port = tonumber(port) or default_port or 80
  if port < 1 or port > 65535 then return nil end
  return ip, math.tointeger(port)
end

-- 허브 시각 (DEC-NET-02): 펌웨어는 2024-01-01 이전 time을 400으로 거부 → 그보다 이르면(허브 시계 미설정) 빼고 보냄
M.MIN_EPOCH = 1704067200 -- 2024-01-01T00:00:00Z

-- /api/subscribe 본문 (dkjson 없이도 만들 수 있게). now = os.time() (UTC epoch 초), 선택
function M.subscribe_body(host, port, now)
  now = tonumber(now)
  if now and now >= M.MIN_EPOCH then
    return string.format('{"host":"%s","port":%d,"time":%d}', host, port, math.floor(now))
  end
  return string.format('{"host":"%s","port":%d}', host, port)
end

-- 폴링 주기 preference 정리 (10~3600초, 기본 30)
function M.poll_interval(v)
  v = tonumber(v)
  if not v then return 30 end
  v = math.floor(v)
  if v < 10 then return 10 end
  if v > 3600 then return 3600 end
  return v
end

------------------------------------------------------------------------
-- 장비 ID (DEC-NET-04, REQ-NET-06·REQ-ST-03, docs/spec/design.md DES-NET-02)
-- 펌웨어: 호스트 aqmon-xxxx.local, 서비스 인스턴스 aqmon-xxxx, TXT id=xxxx, /api/info "device_id": "xxxx"
-- (xxxx = 지금은 MAC 끝 4자리 소문자 hex). 드라이버는 IP가 아닌 이 ID로 기기를 구분.

M.DNI_PREFIX = "aqmon-"
M.MANUAL_DNI = "aqmon-manual"

-- ID 정리: 소문자, 영숫자만. 비면 nil
function M.normalize_id(id)
  if type(id) ~= "string" then return nil end
  id = id:lower():gsub("[^%w]", "")
  if id == "" then return nil end
  return id
end

-- mDNS TXT 레코드 → { id = ..., fw = ... }
-- st.mdns 응답 모양을 확신할 수 없어 여러 모양을 받음:
--   { text = { "id=a1b2", "fw=1.0" } }, { "id=a1b2", ... }, { id = "a1b2", ... }
function M.parse_txt(txt)
  local out = {}
  if type(txt) ~= "table" then return out end
  local list = type(txt.text) == "table" and txt.text or txt
  for k, v in pairs(list) do
    if type(k) == "number" and type(v) == "string" then
      local key, val = v:match("^([^=]+)=(.*)$")
      if key then out[key:lower()] = val end
    elseif type(k) == "string" and k ~= "text" and type(v) == "string" then
      out[k:lower()] = v
    end
  end
  return out
end

-- 장비 ID: TXT id 우선, 없으면 인스턴스 이름 "aqmon-xxxx"에서, 그것도 아니면 이름 전체
function M.device_id(txt_id, instance_name)
  local id = M.normalize_id(txt_id)
  if id then return id end
  if type(instance_name) ~= "string" then return nil end
  local from_name = instance_name:lower():match("^aqmon%-(%w+)")
  return M.normalize_id(from_name or instance_name)
end

function M.dni_for_id(id)
  return M.DNI_PREFIX .. id
end

-- DNI → 장비 ID (수동 기기나 형식이 다르면 nil)
function M.id_from_dni(dni)
  if type(dni) ~= "string" or dni == M.MANUAL_DNI then return nil end
  return dni:match("^aqmon%-(%w+)$")
end

return M
