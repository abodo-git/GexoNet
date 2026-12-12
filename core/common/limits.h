#ifndef GX_COMMON_LIMITS_H
#define GX_COMMON_LIMITS_H

#include <cstdint>

namespace gx {

enum class LimitScope : uint8_t { Total = 0, App = 1 };
enum class LimitPeriod : uint8_t { Day = 0, Month = 1 };
enum class LimitAction : uint8_t { None = 0, Alert = 1, Block = 2 };
enum class LimitVerdict : uint8_t { Ok = 0, Warn = 1, Reached = 2 };

struct LimitRule {
  int64_t id = 0;
  LimitScope scope = LimitScope::Total;
  uint32_t app_id = 0;
  LimitPeriod period = LimitPeriod::Day;
  uint64_t bytes = 0;
  int warn_percent = 80;
  LimitAction on_reach = LimitAction::Alert;
  int anchor_day = 1; /* monthly limits can follow a billing cycle */
  bool enabled = true;
};

/* What the evaluator remembers between ticks, so a limit fires once. */
struct LimitState {
  int64_t period_start = 0;
  bool warned = false;
  bool reached = false;
};

/* Daily and monthly budgets.
 *
 * The period start is computed from local time, because a daily limit resets at
 * the user's midnight and a monthly one on the day their provider bills. Both
 * are pure functions of the clock and the rule, which is why they can be tested
 * on any machine without waiting for a month to pass. */
class LimitEvaluator {
 public:
  /* Local seconds of the start of the period containing now_local. */
  static int64_t periodStart(LimitPeriod period, int64_t now_local, int anchor_day);

  /* Verdict for one reading. A warn fires once per period, and so does a
   * reached: the caller passes the state it kept from last time. */
  static LimitVerdict evaluate(const LimitRule& rule, uint64_t used, LimitState* state,
                               int64_t now_local);
};

}  // namespace gx

#endif
