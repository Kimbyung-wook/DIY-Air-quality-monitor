-- 커스텀 capability 네임스페이스.
-- SmartThings 계정마다 네임스페이스가 다름 → 등록 후 tools/set_namespace.py 로 이 값과
-- profiles/aq-monitor.yml 을 함께 바꿈 (docs/edge/install.md 2단계).
local M = {}

M.NAMESPACE = "REPLACE_NAMESPACE"

-- convert.lua의 "custom.vocIndex" → "<ns>.vocIndex"
function M.resolve(cap)
  local name = cap:match("^custom%.(.+)$")
  if name then return M.NAMESPACE .. "." .. name end
  return cap
end

return M
