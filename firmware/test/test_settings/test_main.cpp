// 설정 직렬화·범위 검사·쓰기 지연 (native): pio test -e native -f test_settings
#include <unity.h>

#include "settings_fixture.h"

void setUp() {}
void tearDown() {}

// 시험 본문은 같은 폴더의 주제별 파일 (리팩토링 4단계)
void test_roundtrip_keeps_every_field();
void test_corrupt_blob_gives_defaults();
void test_unknown_tag_is_skipped_missing_tag_is_default();
void test_bad_tlv_length_gives_defaults();
void test_main_layout_sanitize();
void test_out_of_range_fields_fall_back_one_by_one();
void test_validators();
void test_buffer_too_small();
void test_save_waits_for_quiet_and_min_interval();
void test_serialize_matches_golden_bytes();
void test_golden_bytes_deserialize_to_every_field();
void test_v4_golden_bytes_load_with_scd41_defaults();
void test_v1_golden_bytes_load_with_auto_temp_source();
void test_v2_golden_bytes_load_with_default_menu_timeout();
void test_v3_golden_bytes_load_with_wifi_hub_enabled();
void test_v5_golden_bytes_load_with_default_i2c_speed();
void test_v6_golden_bytes_load_with_default_ignore();
void test_v7_golden_bytes_load_with_zero_offsets();
void test_offset_ranges();
void test_migrate_volt_scale_once();
void test_runtime_settings_sanitize();
void test_st_mode_setting();
void test_st_direct_enabled_setting();
void test_hub_active_by_st_mode();
void test_remote_mode_build_default();
void test_tft_choice_flow();
void test_ignore_mask_sanitize_and_roundtrip();
void test_i2c_khz_sanitize_and_roundtrip();
void test_temp_source_mode_sanitize();

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_serialize_matches_golden_bytes);
  RUN_TEST(test_golden_bytes_deserialize_to_every_field);
  RUN_TEST(test_v4_golden_bytes_load_with_scd41_defaults);
  RUN_TEST(test_v5_golden_bytes_load_with_default_i2c_speed);
  RUN_TEST(test_i2c_khz_sanitize_and_roundtrip);
  RUN_TEST(test_v6_golden_bytes_load_with_default_ignore);
  RUN_TEST(test_ignore_mask_sanitize_and_roundtrip);
  RUN_TEST(test_v7_golden_bytes_load_with_zero_offsets);
  RUN_TEST(test_offset_ranges);
  RUN_TEST(test_migrate_volt_scale_once);
  RUN_TEST(test_runtime_settings_sanitize);
  RUN_TEST(test_tft_choice_flow);
  RUN_TEST(test_v1_golden_bytes_load_with_auto_temp_source);
  RUN_TEST(test_v2_golden_bytes_load_with_default_menu_timeout);
  RUN_TEST(test_v3_golden_bytes_load_with_wifi_hub_enabled);
  RUN_TEST(test_temp_source_mode_sanitize);
  RUN_TEST(test_roundtrip_keeps_every_field);
  RUN_TEST(test_remote_mode_build_default);
  RUN_TEST(test_corrupt_blob_gives_defaults);
  RUN_TEST(test_bad_tlv_length_gives_defaults);
  RUN_TEST(test_unknown_tag_is_skipped_missing_tag_is_default);
  RUN_TEST(test_out_of_range_fields_fall_back_one_by_one);
  RUN_TEST(test_main_layout_sanitize);
  RUN_TEST(test_validators);
  RUN_TEST(test_st_mode_setting);
  RUN_TEST(test_st_direct_enabled_setting);
  RUN_TEST(test_hub_active_by_st_mode);
  RUN_TEST(test_buffer_too_small);
  RUN_TEST(test_save_waits_for_quiet_and_min_interval);
  return UNITY_END();
}
