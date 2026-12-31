-- 허브 연결 (페어링, REQ-ST-15~17, DEC-SEC-06): 토큰이 없을 때 POST /api/pair로 받아 저장

local log = require "log"
local client = require "aq.client"
local store = require "aq.store"
local subscription = require "aq.subscription"

local F = store.F
-- 허브 연결 시도 간격 (REQ-ST-15). 창이 닫혀 있을 때의 403은 장치의 토큰 오답 제한(60초에 5번 넘으면 1분 잠김,
-- REQ-SEC-09)에 들어가므로 1분에 4번 이하로: 폴링 주기가 10초여도 15초마다만 시도
local PAIR_MIN_GAP_S = 15
local PAIR_BACKOFF_LOCKED_S = 60       -- 429 (오답 제한 잠김)
local PAIR_BACKOFF_UNSUPPORTED_S = 3600 -- 404·405: /api/pair가 없는 예전 펌웨어. 1시간 뒤 다시 확인

local M = {}

local function valid_token(t)
  return type(t) == "string" and #t == 32 and t:match("^%x+$") ~= nil
end

-- 토큰 preference도 받은 토큰도 없을 때 한 번 POST /api/pair. 받으면 저장하고 바로 구독.
-- 403(창 닫힘)은 정상 대기 상태라 로그를 남기지 않음. 404·405(예전 펌웨어)는 1시간 쉼, 안내 로그 한 번
function M.try(driver, device, ip, port, hub_ip)
  if store.token(device) then return end
  local now = os.time()
  if now < (device:get_field(F.PAIR_NEXT) or 0) then return end
  device:set_field(F.PAIR_NEXT, now + PAIR_MIN_GAP_S)
  local res = client.request(ip, port, "POST", "/api/pair", { body = "{}" })
  if not res then return end -- 연결 오류: 폴링 쪽에서 셈, 다음 기회에
  if res.status == 200 then
    local t = type(res.json) == "table" and res.json.token
    if valid_token(t) then
      device:set_field(F.PAIRED, t, { persist = true })
      device:set_field(F.WARNED, nil)
      device:set_field(F.SUB_KEY, nil)
      log.info("[aq] 허브 연결(페어링) 완료")
      subscription.subscribe(driver, device, hub_ip, true)
    else
      log.warn("[aq] /api/pair 응답에 올바른 토큰이 없음")
    end
  elseif res.status == 404 or res.status == 405 then
    device:set_field(F.PAIR_NEXT, now + PAIR_BACKOFF_UNSUPPORTED_S)
    if not device:get_field(F.PAIR_NOTED) then
      device:set_field(F.PAIR_NOTED, true)
      log.info("[aq] 측정기 펌웨어에 허브 연결(/api/pair)이 없음: 설정에서 API 토큰을 입력하거나 펌웨어 업데이트")
    end
  elseif res.status == 429 then
    device:set_field(F.PAIR_NEXT, now + PAIR_BACKOFF_LOCKED_S)
  elseif res.status ~= 403 then
    device:set_field(F.PAIR_NEXT, now + PAIR_BACKOFF_LOCKED_S)
    log.warn("[aq] 허브 연결 응답 " .. tostring(res.status))
  end
end

return M
