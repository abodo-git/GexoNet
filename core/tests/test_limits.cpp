#include "common/limits.h"
#include "test_util.h"

using gx::LimitAction;
using gx::LimitEvaluator;
using gx::LimitPeriod;
using gx::LimitRule;
using gx::LimitScope;
using gx::LimitState;
using gx::LimitVerdict;

namespace {

/* 2026-12-11 12:00:00 local, as a plain count of local seconds. */
constexpr int64_t kDec11Noon = 1796990400;

LimitRule Rule(uint64_t bytes, LimitPeriod period, int anchor = 1) {
  LimitRule r;
  r.id = 1;
  r.scope = LimitScope::Total;
  r.period = period;
  r.bytes = bytes;
  r.warn_percent = 80;
  r.on_reach = LimitAction::Alert;
  r.anchor_day = anchor;
  return r;
}

}  // namespace

TEST(limits_day_period_starts_at_local_midnight) {
  const int64_t start = LimitEvaluator::periodStart(LimitPeriod::Day, kDec11Noon, 1);
  CHECK_EQ(kDec11Noon - start, static_cast<int64_t>(12 * 3600));
}

TEST(limits_month_period_starts_on_the_first_by_default) {
  const int64_t start = LimitEvaluator::periodStart(LimitPeriod::Month, kDec11Noon, 1);
  CHECK_EQ(kDec11Noon - start, static_cast<int64_t>(10 * 86400 + 12 * 3600));
}

TEST(limits_month_follows_a_billing_anchor_day) {
  /* Billing on the 15th: on the 11th the period began on the 15th of last month. */
  const int64_t start = LimitEvaluator::periodStart(LimitPeriod::Month, kDec11Noon, 15);
  CHECK_EQ(kDec11Noon - start, static_cast<int64_t>(26 * 86400 + 12 * 3600));
  /* On the 20th it began this month, five days earlier. */
  const int64_t later = kDec11Noon + 9 * 86400;
  const int64_t start2 = LimitEvaluator::periodStart(LimitPeriod::Month, later, 15);
  CHECK_EQ(later - start2, static_cast<int64_t>(5 * 86400 + 12 * 3600));
}

TEST(limits_anchor_day_is_clamped_so_february_works) {
  /* An anchor of 31 must not skip February; it clamps to the 28th. */
  const int64_t march1 = kDec11Noon + (31 + 31 + 31 + 28 - 11 + 1) * 86400;
  const int64_t start = LimitEvaluator::periodStart(LimitPeriod::Month, march1, 31);
  CHECK(start <= march1);
  CHECK(march1 - start < 40 * 86400);
}

TEST(limits_warn_fires_once_per_period) {
  LimitRule r = Rule(1000, LimitPeriod::Day);
  LimitState state;
  CHECK(LimitEvaluator::evaluate(r, 700, &state, kDec11Noon) == LimitVerdict::Ok);
  CHECK(LimitEvaluator::evaluate(r, 800, &state, kDec11Noon) == LimitVerdict::Warn);
  /* Same reading again: silence, not a second notification. */
  CHECK(LimitEvaluator::evaluate(r, 810, &state, kDec11Noon) == LimitVerdict::Ok);
}

TEST(limits_reached_fires_once_and_wins_over_warn) {
  LimitRule r = Rule(1000, LimitPeriod::Day);
  LimitState state;
  CHECK(LimitEvaluator::evaluate(r, 500, &state, kDec11Noon) == LimitVerdict::Ok);
  CHECK(LimitEvaluator::evaluate(r, 1000, &state, kDec11Noon) == LimitVerdict::Reached);
  CHECK(LimitEvaluator::evaluate(r, 1200, &state, kDec11Noon) == LimitVerdict::Ok);
}

TEST(limits_reset_when_the_period_rolls_over) {
  LimitRule r = Rule(1000, LimitPeriod::Day);
  LimitState state;
  CHECK(LimitEvaluator::evaluate(r, 1000, &state, kDec11Noon) == LimitVerdict::Reached);
  /* Next day, same usage: the period is new, so it can fire again. */
  const int64_t tomorrow = kDec11Noon + 86400;
  CHECK(LimitEvaluator::evaluate(r, 1000, &state, tomorrow) == LimitVerdict::Reached);
}

TEST(limits_disabled_or_zero_never_fires) {
  LimitRule r = Rule(1000, LimitPeriod::Day);
  r.enabled = false;
  LimitState state;
  CHECK(LimitEvaluator::evaluate(r, 5000, &state, kDec11Noon) == LimitVerdict::Ok);
  LimitRule zero = Rule(0, LimitPeriod::Day);
  CHECK(LimitEvaluator::evaluate(zero, 5000, &state, kDec11Noon) == LimitVerdict::Ok);
}

TEST(limits_a_warning_percentage_of_zero_means_no_warning) {
  LimitRule r = Rule(1000, LimitPeriod::Day);
  r.warn_percent = 0;
  LimitState state;
  CHECK(LimitEvaluator::evaluate(r, 990, &state, kDec11Noon) == LimitVerdict::Ok);
  CHECK(LimitEvaluator::evaluate(r, 1000, &state, kDec11Noon) == LimitVerdict::Reached);
}

/* A daily budget that fired today has to fire again tomorrow. The state carries
 * the period it belongs to, so crossing local midnight resets it; a state that
 * only remembered "already fired" would stay quiet for ever. */
TEST(limits_warn_fires_again_the_next_day) {
  LimitRule r = Rule(1000, LimitPeriod::Day);
  LimitState state;

  /* 23:50 local, at the budget. */
  const int64_t late_today = kDec11Noon + 11 * 3600 + 50 * 60;
  CHECK(LimitEvaluator::evaluate(r, 900, &state, late_today) == LimitVerdict::Warn);
  /* Same minute again: it does not fire twice. */
  CHECK(LimitEvaluator::evaluate(r, 950, &state, late_today + 30) == LimitVerdict::Ok);

  /* Ten minutes later, the next day, at the budget again. */
  const int64_t just_past_midnight = late_today + 20 * 60;
  CHECK(LimitEvaluator::evaluate(r, 900, &state, just_past_midnight) == LimitVerdict::Warn);
}

/* And a clock that goes backwards over the boundary must not leave the state
 * pointing at tomorrow, or the budget would stay quiet until the next day. */
TEST(limits_warn_survives_a_clock_that_goes_back_over_midnight) {
  LimitRule r = Rule(1000, LimitPeriod::Day);
  LimitState state;
  const int64_t just_past_midnight = kDec11Noon + 12 * 3600 + 60;
  CHECK(LimitEvaluator::evaluate(r, 900, &state, just_past_midnight) == LimitVerdict::Warn);
  /* The clock is set back to the previous evening: the earlier period has its
   * own state, and firing again there is right. */
  const int64_t back_to_last_evening = just_past_midnight - 2 * 3600;
  CHECK(LimitEvaluator::evaluate(r, 900, &state, back_to_last_evening) == LimitVerdict::Warn);
}
