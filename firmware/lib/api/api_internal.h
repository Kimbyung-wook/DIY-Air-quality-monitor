// lib/api 안에서만 쓰는 공용 도우미 (api.cpp에서 나눔, 리팩토링 3단계). 바깥에서는 api.h만
#pragma once

#include <ArduinoJson.h>
#include <stddef.h>

namespace api {
namespace detail {

// 한 번만 훑음 (D6): serializeJson은 cap 바이트까지 쓰고 쓴 수를 돌려주므로, cap을 다 썼으면('\0' 자리 없음) 잘린 것
size_t finish(const JsonDocument& doc, char* out, size_t cap);

}  // namespace detail
}  // namespace api
