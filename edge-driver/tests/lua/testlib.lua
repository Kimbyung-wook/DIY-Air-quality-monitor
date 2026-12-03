-- 아주 작은 시험 도구 (busted 없이 Lua 5.3에서 실행)
local T = { passed = 0, failed = 0, failures = {} }

local function fmt(v)
  if type(v) == "string" then return string.format("%q", v) end
  return tostring(v)
end

function T.eq(actual, expected, msg)
  if actual ~= expected then
    error(string.format("%s: 기대 %s, 실제 %s", msg or "eq", fmt(expected), fmt(actual)), 2)
  end
end

function T.near(actual, expected, tol, msg)
  if type(actual) ~= "number" or math.abs(actual - expected) > (tol or 1e-9) then
    error(string.format("%s: 기대 %s, 실제 %s", msg or "near", fmt(expected), fmt(actual)), 2)
  end
end

function T.truthy(v, msg)
  if not v then error((msg or "truthy") .. ": 값이 거짓", 2) end
end

function T.is_nil(v, msg)
  if v ~= nil then error((msg or "is_nil") .. ": nil이 아님 " .. fmt(v), 2) end
end

function T.case(name, fn)
  local ok, err = pcall(fn)
  if ok then
    T.passed = T.passed + 1
  else
    T.failed = T.failed + 1
    T.failures[#T.failures + 1] = name .. " — " .. tostring(err)
  end
end

-- 이벤트 목록에서 cap.attr 찾기
function T.find(events, cap, attr)
  for _, e in ipairs(events) do
    if e.cap == cap and e.attr == attr then return e end
  end
  return nil
end

return T
