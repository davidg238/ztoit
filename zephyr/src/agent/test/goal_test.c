// Host test of the decision on a goal (goal.c): the agent's loop over it, with
// the flash and the settings replaced by counters. Goals that are refused must
// settle: pulled again and again, no further erase, write, fetch or reboot (#85).
// act() and boot() mirror agent.c's consider and refuse and main.cc's
// install_staged: what they do to flash is restated here, not tested.
// Run: sh zephyr/src/agent/test/run.sh
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "../goal.h"

static int failures = 0;

static void check(const char* what, int cond) {
  printf("%s %s\n", cond ? "ok  " : "FAIL", what);
  if (!cond) failures++;
}

// A case that shows a defect not fixed yet: it must fail, and says so.
static void check_fails_until_fixed(const char* what, int cond) {
  printf("%s %s\n", cond ? "FAIL (passes: make it a check)" : "XFAIL (expected until the fix of #85)", what);
  if (cond) failures++;
}

#define STAGING 1000
#define NAMES 2

struct goal {
  const char* name;
  uint8_t hash;  // the first byte of the hash
  int64_t size;
  bool boot_refuses;  // verifies, but main() does not install it
};

struct counts {
  int erases, writes, fetches, reboots;
};

static struct sim {
  struct store_stage stage;
  struct store_app apps[NAMES];  // state 0: no record
  struct counts n;
} sim;

static void refuse(void) {
  sim.n.erases++;
  sim.stage.state = STAGE_REFUSED;
  sim.n.writes++;
}

static enum goal_action act(int i, const struct goal* g) {
  uint8_t hash[STAGE_HASH_SIZE] = {g->hash};
  struct store_app* app = &sim.apps[i];
  enum goal_action action =
      goal_decide(g->name, hash, g->size, &sim.stage, app->state ? app : NULL, STAGING);
  if (action == GOAL_DROP) {
    sim.stage.state = 0;
    sim.n.writes++;
  } else if (action == GOAL_FETCH || action == GOAL_TOO_BIG) {
    sim.n.erases++;
    memset(&sim.stage, 0, sizeof(sim.stage));
    strcpy(sim.stage.name, g->name);
    memcpy(sim.stage.hash, hash, sizeof(hash));
    sim.stage.size = g->size;
    sim.stage.state = STAGE_FETCHING;
    if (action == GOAL_TOO_BIG) refuse();
    else sim.n.writes++;
  }
  return action;
}

static void boot(int i, const struct goal* g) {
  sim.n.reboots++;
  if (g->boot_refuses) {
    sim.stage.state = STAGE_REFUSED;
    sim.n.writes++;
  } else {
    sim.apps[i] = (struct store_app){.state = APP_INSTALLED, .keep = 1};
    memcpy(sim.apps[i].hash, sim.stage.hash, STAGE_HASH_SIZE);
    sim.stage.state = 0;
    sim.n.writes += 2;
  }
}

// A check-in that pulls every goal from cursor 0, as after a boot or a
// refusal, then fetches the whole image, verifies it and reboots.
static void check_in(const struct goal goals[NAMES]) {
  for (int i = 0; i < NAMES; i++) act(i, &goals[i]);
  if (sim.stage.state != STAGE_FETCHING) return;
  sim.n.fetches++;
  sim.stage.state = STAGE_VERIFIED;
  sim.n.writes++;
  for (int i = 0; i < NAMES; i++) {
    if (strcmp(goals[i].name, sim.stage.name) == 0) {
      boot(i, &goals[i]);
      return;
    }
  }
}

// The first round is a check-in per goal, since one is fetched at a time.
// True if ten more change nothing; what they cost is printed.
static bool settles(const char* what, const struct goal goals[NAMES]) {
  memset(&sim, 0, sizeof(sim));
  for (int i = 0; i < NAMES; i++) check_in(goals);
  struct counts first = sim.n;
  for (int i = 0; i < 10; i++) check_in(goals);
  struct counts more = {sim.n.erases - first.erases, sim.n.writes - first.writes, sim.n.fetches - first.fetches,
                        sim.n.reboots - first.reboots};
  printf("     %s: first round %d erases, %d writes, %d fetches, %d reboots; ten more check-ins %d, %d, %d, %d\n",
         what, first.erases, first.writes, first.fetches, first.reboots, more.erases, more.writes, more.fetches,
         more.reboots);
  return more.erases == 0 && more.writes == 0 && more.fetches == 0 && more.reboots == 0;
}

int main(void) {
  static const struct goal too_big[NAMES] = {{"one", 1, STAGING + 1, false}, {"two", 2, STAGING + 1, false}};
  static const struct goal boot_refused[NAMES] = {{"one", 1, 500, true}, {"two", 2, 500, true}};
  static const struct goal good[NAMES] = {{"one", 1, 500, false}, {"two", 2, STAGING, false}};

  check("two goals that install settle", settles("installed", good));
  check("each was fetched once", sim.n.fetches == 2 && sim.apps[0].state && sim.apps[1].state);
  check_fails_until_fixed("two goals too big for staging settle", settles("too big", too_big));
  check_fails_until_fixed("two goals refused at boot settle", settles("refused at boot", boot_refused));

  printf(failures ? "FAILED %d\n" : "PASS\n", failures);
  return failures != 0;
}
