#include "goal.h"

#include <stdbool.h>
#include <string.h>

enum goal_action goal_decide(const char* name, const uint8_t hash[STAGE_HASH_SIZE], int64_t size,
                             const struct store_stage* stage, const struct store_app* installed,
                             const uint8_t* refused, size_t staging_size) {
  bool same_name = stage->state != 0 && strcmp(stage->name, name) == 0;
  if (installed != NULL && memcmp(installed->hash, hash, STAGE_HASH_SIZE) == 0) {
    bool fetching = same_name && stage->state == STAGE_FETCHING;
    return fetching || refused != NULL ? GOAL_DROP : GOAL_NOTHING;
  }
  if (refused != NULL && memcmp(refused, hash, STAGE_HASH_SIZE) == 0) return GOAL_NOTHING;  // not retried
  // Fetching: it goes on after the pull; verified: the reboot is pending.
  if (same_name && memcmp(stage->hash, hash, STAGE_HASH_SIZE) == 0) return GOAL_NOTHING;
  if (stage->state == STAGE_FETCHING && !same_name) return GOAL_NOTHING;  // one at a time
  return size > (int64_t)staging_size ? GOAL_TOO_BIG : GOAL_FETCH;
}
