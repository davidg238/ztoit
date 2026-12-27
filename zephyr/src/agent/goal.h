// What a goal/apps/<name> row asks of the agent, decided from the records
// alone (nodus-toit design, addendum 2026-12-27). Plain C, host-tested
// (agent/test/goal_test.c); agent.c's consider acts on the answer.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "store.h"

#ifdef __cplusplus
extern "C" {
#endif

enum goal_action {
  GOAL_NOTHING = 0,  // done, under way, refused before, or another fetch holds staging
  GOAL_DROP,         // the goal is the installed image again: drop its name's fetch or refusal
  GOAL_FETCH,        // start a fetch, in place of whatever is staged
  GOAL_TOO_BIG,      // refuse: it does not fit staging
};

// The goal is name, hash and size (-1: not said). stage: state 0 when nothing
// is staged. installed: the name's agent/app record, or NULL. refused: the
// hash in the name's agent/refused record, or NULL.
enum goal_action goal_decide(const char* name, const uint8_t hash[STAGE_HASH_SIZE], int64_t size,
                             const struct store_stage* stage, const struct store_app* installed,
                             const uint8_t* refused, size_t staging_size);

#ifdef __cplusplus
}
#endif
