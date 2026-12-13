#include "common/json_field.h"
#include "test_util.h"

#include <string>

/* The payload the rectangle and the probe read, in the shape it really arrives:
 * a settings reply whose value is a JSON string, so every inner key is escaped.
 * It carries both counters on purpose. */
static const char* kLiveReply =
    "{\"value\":\"{\\\"down_bps\\\":1000,\\\"up_bps\\\":20,\\\"events\\\":48,"
    "\\\"bytes\\\":23802,\\\"ts\\\":1765450000}\"}";

TEST(json_field_reads_the_publish_time_and_not_the_event_count) {
  /* "ts" is a substring of "events". Asking for the bare letters returned the
   * event count, which read as time running backwards and failed a healthy
   * build twice. */
  CHECK_EQ(gx::NumberAfterKey(kLiveReply, "ts"), static_cast<long long>(1765450000));
  CHECK_EQ(gx::NumberAfterKey(kLiveReply, "events"), static_cast<long long>(48));
  CHECK_EQ(gx::NumberAfterKey(kLiveReply, "bytes"), static_cast<long long>(23802));
}

TEST(json_field_reads_plain_keys_too) {
  const std::string reply = "{\"app_id\":7,\"bytes\":900,\"name\":\"curl.exe\"}";
  CHECK_EQ(gx::NumberAfterKey(reply, "bytes"), static_cast<long long>(900));
  CHECK_EQ(gx::NumberAfterKey(reply, "app_id"), static_cast<long long>(7));
}

TEST(json_field_reports_a_missing_key_instead_of_guessing) {
  CHECK_EQ(gx::NumberAfterKey(kLiveReply, "ts_absent"), static_cast<long long>(-1));
  CHECK_EQ(gx::NumberAfterKey("{\"ts\":\"\"}", "ts"), static_cast<long long>(-1));
}
