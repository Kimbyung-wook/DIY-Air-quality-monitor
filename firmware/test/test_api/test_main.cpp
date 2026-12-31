// HTTP API: 경로, 토큰, JSON 스키마, 설정 검사 (native): pio test -e native -f test_api
#include <unity.h>

#include "api_fixture.h"

void setUp() {}
void tearDown() {}

// 시험 본문은 같은 폴더의 주제별 파일 (리팩토링 4단계)
void test_routes_and_methods();
void test_token_compare();
void test_status_json_matches_schema();
void test_status_warmup_fields();
void test_ignored_values_are_null();
void test_status_temp_source_values();
void test_info_clock_drift();
void test_info_has_supply_and_reset_reason();
void test_estimated_time_in_status_and_info();
void test_protected_routes_need_token();
void test_settings_wifi_hub_enabled();
void test_settings_partial_update();
void test_settings_reject_is_atomic();
void test_subscribe_and_unsubscribe_flush_immediately();
void test_fast_hub_time_status_and_resubscribe();
void test_hub_disabled_blocks_hub_requests();
void test_subscribe_carries_hub_time();
void test_calibrate_co2();
void test_push_json();
void test_settings_sleep_tz_fan_clean();
void test_settings_offsets();
void test_settings_runtime();
void test_settings_remote_allowed_read_only();
void test_control_auth_and_permission();
void test_i2c_log_remote_lines();
void test_settings_menu_timeout();
void test_settings_screen_flip();
void test_settings_main_layout();
void test_settings_temp_source_mode();
void test_info_free_heap_24h();
void test_info_fan_clean_and_link_stats();
void test_token_failures_lock_for_a_minute();
void test_pair_only_while_window_open_and_once();
void test_pair_without_token_or_when_locked();
void test_token_failures_spread_out_do_not_lock();
void test_body_too_large_413();
void test_deep_nesting_400();
void test_settings_get_post_roundtrip();
void test_info_voc_debug();
void test_info_i2c_scan();
void test_info_worst_case_fits_buffer();
void test_settings_worst_case_fits_buffer();
void test_reason_phrase_and_head();
void test_voltage_route();
void test_voltage_raw_route();
void test_voltage_raw_page_fits_buffer();
void test_voltage_page_fits_buffer();
void test_i2c_log_route();
void test_ev_log_route();
void test_ev_log_worst_case();
void test_i2c_log_worst_case_fits_buffer();
void test_i2c_log_kinds();
void test_golden_get_responses();

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_routes_and_methods);
  RUN_TEST(test_token_compare);
  RUN_TEST(test_status_json_matches_schema);
  RUN_TEST(test_status_temp_source_values);
  RUN_TEST(test_info_has_supply_and_reset_reason);
  RUN_TEST(test_info_clock_drift);
  RUN_TEST(test_fast_hub_time_status_and_resubscribe);
  RUN_TEST(test_protected_routes_need_token);
  RUN_TEST(test_settings_partial_update);
  RUN_TEST(test_settings_wifi_hub_enabled);
  RUN_TEST(test_settings_reject_is_atomic);
  RUN_TEST(test_subscribe_and_unsubscribe_flush_immediately);
  RUN_TEST(test_hub_disabled_blocks_hub_requests);
  RUN_TEST(test_subscribe_carries_hub_time);
  RUN_TEST(test_settings_sleep_tz_fan_clean);
  RUN_TEST(test_settings_menu_timeout);
  RUN_TEST(test_settings_screen_flip);
  RUN_TEST(test_settings_offsets);
  RUN_TEST(test_settings_runtime);
  RUN_TEST(test_settings_remote_allowed_read_only);
  RUN_TEST(test_control_auth_and_permission);
  RUN_TEST(test_i2c_log_remote_lines);
  RUN_TEST(test_settings_main_layout);
  RUN_TEST(test_settings_temp_source_mode);
  RUN_TEST(test_info_free_heap_24h);
  RUN_TEST(test_info_fan_clean_and_link_stats);
  RUN_TEST(test_token_failures_lock_for_a_minute);
  RUN_TEST(test_token_failures_spread_out_do_not_lock);
  RUN_TEST(test_pair_only_while_window_open_and_once);
  RUN_TEST(test_pair_without_token_or_when_locked);
  RUN_TEST(test_calibrate_co2);
  RUN_TEST(test_push_json);
  RUN_TEST(test_body_too_large_413);
  RUN_TEST(test_deep_nesting_400);
  RUN_TEST(test_settings_get_post_roundtrip);
  RUN_TEST(test_info_worst_case_fits_buffer);
  RUN_TEST(test_info_voc_debug);
  RUN_TEST(test_info_i2c_scan);
  RUN_TEST(test_voltage_route);
  RUN_TEST(test_voltage_raw_route);
  RUN_TEST(test_voltage_raw_page_fits_buffer);
  RUN_TEST(test_voltage_page_fits_buffer);
  RUN_TEST(test_i2c_log_route);
  RUN_TEST(test_i2c_log_worst_case_fits_buffer);
  RUN_TEST(test_i2c_log_kinds);
  RUN_TEST(test_ev_log_route);
  RUN_TEST(test_ev_log_worst_case);
  RUN_TEST(test_status_warmup_fields);
  RUN_TEST(test_ignored_values_are_null);
  RUN_TEST(test_settings_worst_case_fits_buffer);
  RUN_TEST(test_reason_phrase_and_head);
  RUN_TEST(test_estimated_time_in_status_and_info);
  RUN_TEST(test_golden_get_responses);
  return UNITY_END();
}
