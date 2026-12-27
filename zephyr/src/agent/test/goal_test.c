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
  uint8_t refused[NAMES][STAGE_HASH_SIZE];  // first byte 0: no record
  struct counts n;
} sim;

static void refuse(int i, const uint8_t* hash) {
  memcpy(sim.refused[i], hash, STAGE_HASH_SIZE);
  sim.n.writes++;
  if (sim.stage.state != 0) sim.n.writes++;  // the stage's clear
  sim.stage.state = 0;
}

static void clear_refused(int i) {
  if (sim.refused[i][0] == 0) return;
  sim.refused[i][0] = 0;
  sim.n.writes++;
}

static enum goal_action act(int i, const struct goal* g) {
  uint8_t hash[STAGE_HASH_SIZE] = {g->hash};
  struct store_app* app = &sim.apps[i];
  enum goal_action action = goal_decide(g->name, hash, g->size, &sim.stage, app->state ? app : NULL,
                                        sim.refused[i][0] ? sim.refused[i] : NULL, STAGING);
  if (action == GOAL_DROP) {
    clear_refused(i);
    if (sim.stage.state == STAGE_FETCHING && strcmp(sim.stage.name, g->name) == 0) {
      sim.stage.state = 0;
      sim.n.writes++;
    }
  } else if (action == GOAL_TOO_BIG) {
    refuse(i, hash);
  } else if (action == GOAL_FETCH) {
    sim.n.erases++;
    clear_refused(i);
    memset(&sim.stage, 0, sizeof(sim.stage));
    strcpy(sim.stage.name, g->name);
    memcpy(sim.stage.hash, hash, sizeof(hash));
    sim.stage.size = g->size;
    sim.stage.state = STAGE_FETCHING;
    sim.n.writes++;
  }
  return action;
}

static void boot(int i, const struct goal* g) {
  sim.n.reboots++;
  if (g->boot_refuses) {
    refuse(i, sim.stage.hash);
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
  check("two goals too big for staging settle", settles("too big", too_big));
  check("each cost one write and no erase", sim.n.writes == 2 && sim.n.erases == 0);
  check("two goals refused at boot settle", settles("refused at boot", boot_refused));
  check("each was fetched once", sim.n.fetches == 2 && sim.n.erases == 2);

  // From here "one" has hash 1 refused, and "two" hash 2; nothing is staged.
  struct counts before = sim.n;
  check("a refused goal is not fetched again", act(0, &boot_refused[0]) == GOAL_NOTHING);
  check("nor is it when it is too big", act(0, &(struct goal){"one", 1, STAGING + 1, false}) == GOAL_NOTHING);
  check("neither costs anything", memcmp(&before, &sim.n, sizeof(before)) == 0);

  static const struct goal one_new = {"one", 3, 500, false};
  check("a new hash under a refused name starts a fetch", act(0, &one_new) == GOAL_FETCH);
  check("it clears that refusal, not the other name's", sim.refused[0][0] == 0 && sim.refused[1][0] == 2);

  struct store_stage fetching = sim.stage;
  before = sim.n;
  check("pulled again, the fetch goes on", act(0, &one_new) == GOAL_NOTHING);
  check("another name's refused goal leaves it", act(1, &boot_refused[1]) == GOAL_NOTHING);
  check("so does its new goal", act(1, &(struct goal){"two", 4, 500, false}) == GOAL_NOTHING);
  check("and one too big", act(1, &(struct goal){"two", 4, STAGING + 1, false}) == GOAL_NOTHING);
  check("the fetch is as it was, at no cost", memcmp(&fetching, &sim.stage, sizeof(fetching)) == 0 &&
                                                  memcmp(&before, &sim.n, sizeof(before)) == 0);

  sim.apps[1] = (struct store_app){.hash = {5}, .state = APP_INSTALLED};
  static const struct goal two_installed = {"two", 5, 500, false};
  check("the installed image as goal clears its refusal",
        act(1, &two_installed) == GOAL_DROP && sim.refused[1][0] == 0);
  check("without touching the other name's fetch", memcmp(&fetching, &sim.stage, sizeof(fetching)) == 0);
  check("once", act(1, &two_installed) == GOAL_NOTHING);

  sim.apps[0] = (struct store_app){.hash = {6}, .state = APP_INSTALLED};
  static const struct goal one_installed = {"one", 6, 500, false};
  check("the installed image as goal drops its name's fetch",
        act(0, &one_installed) == GOAL_DROP && sim.stage.state == 0);
  act(0, &one_new);
  check("a goal too big replaces its name's fetch",
        act(0, &(struct goal){"one", 7, STAGING + 1, false}) == GOAL_TOO_BIG && sim.stage.state == 0 &&
            sim.refused[0][0] == 7);
  check("a size not said is fetched", act(0, &(struct goal){"one", 8, -1, false}) == GOAL_FETCH);

  printf(failures ? "FAILED %d\n" : "PASS\n", failures);
  return failures != 0;
}
