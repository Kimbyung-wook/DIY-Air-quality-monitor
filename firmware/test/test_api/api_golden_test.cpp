// GET 응답 전체를 golden/*.txt와 비교 (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "api_fixture.h"

// 응답 예시 고정 (리팩토링 0단계, docs/refactoring-plan.md R2): GET 응답 전체를 test/test_api/golden/*.txt와 글자 단위로 비교.
// 일부러 바꾼 응답이면 AQ_GOLDEN_WRITE=1로 한 번 돌려 다시 씀 (그때는 바뀐 이유를 커밋에 적음)
void test_golden_get_responses() {
  struct Case { const char* name; const char* path; const char* since; const char* raw; const char* from; };
  const Case cases[] = {
      {"status", "/api/status", nullptr, nullptr, nullptr},     {"info", "/api/info", nullptr, nullptr, nullptr},
      {"settings", "/api/settings", nullptr, nullptr, nullptr}, {"voltage", "/api/voltage", nullptr, nullptr, nullptr},
      {"voltage_raw", "/api/voltage", nullptr, "4321", nullptr}, {"i2c_log", "/api/i2c_log", nullptr, nullptr, nullptr},
      {"log", "/api/log", nullptr, nullptr, nullptr},
  };
  const char* w = getenv("AQ_GOLDEN_WRITE");
  const bool write = w != nullptr && strcmp(w, "1") == 0;
  for (const Case& c : cases) {
    FakeBackend b;
    Service svc(&b);
    Request q = req("GET", c.path);
    q.since = c.since;
    q.raw = c.raw;
    q.from = c.from;
    const Response r = svc.handle(q);
    char got[Service::kBufSize + 16];
    snprintf(got, sizeof got, "%d\n%s\n", r.status, r.body);
    const std::string path = std::string("test/test_api/golden/") + c.name + ".txt";
    if (write) {
      FILE* f = fopen(path.c_str(), "wb");
      TEST_ASSERT_NOT_NULL_MESSAGE(f, path.c_str());
      fputs(got, f);
      fclose(f);
      continue;
    }
    FILE* f = fopen(path.c_str(), "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, path.c_str());
    std::string want;
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) want.append(buf, n);
    fclose(f);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(want.c_str(), got, c.name);
  }
}
