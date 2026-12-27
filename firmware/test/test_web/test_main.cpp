// 실시간 웹 화면 (web/view.html → lib/web_view): 생성 파일이 원본과 맞는지, 기기 화면과 이름·단위·자릿수가 같은지, 주소 규칙
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <string>

#include "alert.h"
#include "api.h"
#include "aq_util.h"
#include "heartbeat.h"
#include "items.h"
#include "net_logic.h"
#include "view_page.h"

void setUp() {}
void tearDown() {}

namespace {

// pio test는 firmware 폴더에서 돌림. 줄바꿈은 LF로 (생성 스크립트와 같게)
std::string source() {
  std::string s;
  FILE* f = fopen("web/view.html", "rb");
  if (f == nullptr) return s;
  int c;
  while ((c = fgetc(f)) != EOF)
    if (c != '\r') s += static_cast<char>(c);
  fclose(f);
  return s;
}

uint32_t le32(const uint8_t* p) {
  return p[0] | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

void has(const std::string& s, const std::string& part) {
  TEST_ASSERT_TRUE_MESSAGE(s.find(part) != std::string::npos, part.c_str());
}

}  // namespace

void test_generated_page_matches_source() {
  const std::string s = source();
  TEST_ASSERT_TRUE_MESSAGE(s.size() > 0, "web/view.html을 못 읽음");
  TEST_ASSERT_EQUAL_HEX8(0x1F, web::kViewGz[0]);
  TEST_ASSERT_EQUAL_HEX8(0x8B, web::kViewGz[1]);
  // gzip 끝 8바이트 = 원본의 CRC32 + 길이
  const uint8_t* tail = web::kViewGz + web::kViewGzLen - 8;
  const char* msg = "생성 파일이 옛것: python tools/web_gen.py";
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(s.size(), le32(tail + 4), msg);
  TEST_ASSERT_EQUAL_HEX32_MESSAGE(util::crc32(reinterpret_cast<const uint8_t*>(s.data()), s.size()), le32(tail), msg);
  TEST_ASSERT_TRUE(web::kViewGzLen <= 15 * 1024);
}

void test_page_is_self_contained_and_read_only() {
  const std::string s = source();
  const char* const banned[] = {"http://", "https://", "//cdn", "@import", "url(", "innerHTML", "outerHTML", "insertAdjacentHTML",
                                "document.write", "eval(", "X-Auth-Token", "POST", "DELETE", "<input", "<form", "wifi_ssid"};
  for (const char* b : banned) TEST_ASSERT_TRUE_MESSAGE(s.find(b) == std::string::npos, b);
  has(s, "이 장치는 CO 경보기를 대체하지 않음");
}

// 이름·단위·자릿수·그래프 최소 폭·단계 말·오류 말이 기기 화면과 같음
void test_page_wording_matches_device() {
  const std::string s = source();
  for (int i = 0; i < ui::kItemCount; ++i) {
    const ui::ItemInfo& f = ui::itemInfo(i);
    char want[96];
    snprintf(want, sizeof want, "{k:'%s',n:'%s',u:'%s',d:%d,s:%g,", api::itemKey(i), f.label, f.unit, f.decimals,
             static_cast<double>(f.min_span));
    has(s, want);
  }
  std::string words = "WORD=[";
  for (int l = 0; l < 3; ++l)
    words += std::string(l ? "," : "") + "'" + ui::indexLevelWord(ui::kVoc, 100, false, false, static_cast<ui::Level>(l), true) + "'";
  has(s, words + "]");
  const ui::SensorState st[] = {ui::SensorState::Ok, ui::SensorState::Warmup, ui::SensorState::Error, ui::SensorState::Missing};
  for (ui::SensorState x : st) has(s, std::string(net::sensorStateKey(x)) + ":['" + ui::sensorStateLabel(x) + "'");
  for (int i = 0; i < ui::kSensorCount; ++i)
    has(s, std::string("['") + net::sensorKey(i) + "','" + ui::sensorName(i) + "']");
  has(s, "IGN=['무시',");  // 센서 값 화면과 같은 말
  const struct { const char* key; ui::FaultKind k; } fault[] = {
      {"nack", ui::FaultKind::Nack},       {"crc", ui::FaultKind::Crc},           {"timeout", ui::FaultKind::Timeout},
      {"status", ui::FaultKind::Status},   {"no_signal", ui::FaultKind::NoSignal}, {"bad_data", ui::FaultKind::BadData}};
  for (const auto& f : fault)
    has(s, std::string(f.key) + ":'" + ui::faultText(ui::SensorState::Error, f.k, 0, ui::Beat::Fault) + "'");
}

void test_page_routes() {
  using net::Page;
  // 집 Wi-Fi·핫스팟
  TEST_ASSERT_TRUE(net::pageFor(false, true, false, "/") == Page::View);
  TEST_ASSERT_TRUE(net::pageFor(false, true, false, "/view") == Page::View);
  TEST_ASSERT_TRUE(net::pageFor(false, false, true, "/") == Page::NotFound);
  TEST_ASSERT_TRUE(net::pageFor(false, false, true, "/save") == Page::NotFound);
  TEST_ASSERT_TRUE(net::pageFor(false, true, false, "/favicon.ico") == Page::NotFound);
  // 설정 모드: "/"는 설정 페이지 그대로
  TEST_ASSERT_TRUE(net::pageFor(true, true, false, "/") == Page::Portal);
  TEST_ASSERT_TRUE(net::pageFor(true, true, false, "/view") == Page::View);
  TEST_ASSERT_TRUE(net::pageFor(true, false, true, "/save") == Page::Save);
  TEST_ASSERT_TRUE(net::pageFor(true, true, false, "/save") == Page::Redirect);
  TEST_ASSERT_TRUE(net::pageFor(true, true, false, "/generate_204") == Page::Redirect);
}

void test_view_head() {
  char head[640];  // net.cpp sendView와 같은 크기
  const size_t n = net::buildViewHead(web::kViewGzLen, web::kViewCsp, head, sizeof head);
  TEST_ASSERT_TRUE(n > 0);
  TEST_ASSERT_EQUAL(strlen(head), n);
  const std::string h = head;
  has(h, "HTTP/1.1 200 OK\r\n");
  has(h, "Content-Encoding: gzip\r\n");
  has(h, "X-Content-Type-Options: nosniff\r\n");
  has(h, "Content-Security-Policy: default-src 'none'; script-src 'sha256-");
  TEST_ASSERT_TRUE(h.find("unsafe") == std::string::npos);
  TEST_ASSERT_TRUE(h.find("Access-Control") == std::string::npos);
  TEST_ASSERT_EQUAL_STRING("\r\n\r\n", head + n - 4);
  char small[64];
  TEST_ASSERT_EQUAL(0, net::buildViewHead(1, web::kViewCsp, small, sizeof small));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_generated_page_matches_source);
  RUN_TEST(test_page_is_self_contained_and_read_only);
  RUN_TEST(test_page_wording_matches_device);
  RUN_TEST(test_page_routes);
  RUN_TEST(test_view_head);
  return UNITY_END();
}
