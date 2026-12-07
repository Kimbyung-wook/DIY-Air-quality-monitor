-- 기기 검색: mDNS _aqmon._tcp. 찾은 장비만 추가하고, 못 찾으면 로그만 남김 (DEC-ST-06).
-- 예전 판이 만든 수동 기기 (DNI aqmon-manual)는 그대로 폴링·중복 방지 대상 (기기 IP preference).
-- 기기 구분은 IP가 아닌 장비 ID (TXT id → 인스턴스 이름 aqmon-xxxx 순, DEC-NET-04·REQ-ST-03). DNI = "aqmon-<id>"

local log = require "log"
local mdns = require "st.mdns"
local convert = require "aq.convert"

local M = {}

M.SERVICE = "_aqmon._tcp"
M.DOMAIN = "local"
M.MANUAL_DNI = convert.MANUAL_DNI
M.PROFILE = "aq-monitor"
M.FIELD_ID = "aq_device_id" -- /api/info device_id로 확인한 장비 ID (persist)

-- 반환: { { id = "a1b2", name = "aqmon-a1b2", ip = "192.168.0.20", port = 80, fw = "..." }, ... }
function M.find()
  local ok, res = pcall(mdns.discover, M.SERVICE, M.DOMAIN)
  if not ok then
    log.warn("[aq] mDNS 검색 실패: " .. tostring(res))
    return {}
  end
  local out, seen = {}, {}
  for _, info in ipairs((res and res.found) or {}) do
    local host = info.host_info or {}
    local svc = info.service_info or {}
    if host.address and (svc.service_type == nil or svc.service_type:find("_aqmon", 1, true)) then
      local txt = convert.parse_txt(info.txt)
      local name = svc.name or host.name
      local id = convert.device_id(txt.id, name)
      if id and not seen[id] then -- 같은 장비가 IPv4/IPv6 등으로 여러 번 나와도 하나만
        seen[id] = true
        out[#out + 1] = {
          id = id, name = name, ip = host.address, fw = txt.fw,
          port = math.tointeger(tonumber(host.port)) or 80,
        }
      end
    end
  end
  return out
end

-- 장비 ID로 IP 다시 찾기 (DHCP로 IP가 바뀌었을 때)
function M.resolve(id)
  for _, d in ipairs(M.find()) do
    if d.id == id then return d.ip, d.port end
  end
  return nil
end

-- 이 기기의 장비 ID: DNI에서, 수동 기기면 /api/info로 확인해 둔 값
function M.id_of(device)
  return convert.id_from_dni(device.device_network_id) or device:get_field(M.FIELD_ID)
end

local function create(driver, dni, label)
  log.info("[aq] 기기 추가: " .. dni)
  driver:try_create_device({
    type = "LAN",
    device_network_id = dni,
    label = label,
    profile = M.PROFILE,
    manufacturer = "BwHome",
    model = "BwAQM10in1",  -- 모델명 (2026-12-03)
    vendor_provided_label = "BwAQM10in1",
  })
end

-- driver.discovery 콜백: should_continue()가 false가 될 때까지 몇 번 시도
function M.handler(driver, _, should_continue)
  local known_id = {}
  for _, dev in ipairs(driver:get_devices()) do
    local id = M.id_of(dev)
    if id then known_id[id] = true end -- 수동 IP로 추가해 둔 같은 장비도 포함
  end

  local found_any = false
  local tries = 0
  while should_continue() and tries < 3 do
    tries = tries + 1
    for _, d in ipairs(M.find()) do
      found_any = true
      if not known_id[d.id] then
        known_id[d.id] = true
        local dni = convert.dni_for_id(d.id)
        -- 처음 IP는 init에서 쓰도록 드라이버에 잠시 보관 (device 생성 전이라 필드에 못 넣음)
        driver.aq_pending = driver.aq_pending or {}
        driver.aq_pending[dni] = { ip = d.ip, port = d.port, id = d.id }
        create(driver, dni, "공기질 측정기 " .. d.id)
      end
    end
    if found_any then break end
  end

  -- 빈 '수동' 기기는 만들지 않음: 주변 기기 검색마다 정체 모를 기기가 생겼음 (DEC-ST-06)
  if not found_any then
    log.info("[aq] mDNS(_aqmon._tcp)로 측정기를 못 찾음: 기기 추가 안 함. 측정기 전원·Wi-Fi, 허브와 같은 LAN인지 확인")
  end
end

return M
