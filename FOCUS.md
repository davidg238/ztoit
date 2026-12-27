# Focus

- **Next session starts with:** #84, the review, on branch `review-84` (pushed, not merged). First: the limitations page,
  `docs/limitations.md`, from the open issues, linked from the README. Then the Opus review of `zephyr/src` and
  `modules/toit`, then the tidy (`spike/`, old `tests/qemu/results-*.txt`). No significant new work in #84.
- **Then:** #82, IPv6 over LTE: branch `lte-ipv6-82` from `main` (fork: the same name from `zephyr-port`); flash once,
  repeat in one boot. Battery and power saving (#74) once the LiPo is here; wider rollout (#83). Paused: #62 stage 4, `spi`.
- **Boards:** `~/workspace/board-alloc.md` (David's). C6 47a4 runs `hello.toit` from the clean build test, no logger.
  The Thingy:91 runs `build-i81`. 6e60 is lent by rete; f58c belongs to "gw".
- **Fork:** `zephyr-port` at 87c241be, here and on GitHub; untouched by #84. After a fork commit rerun `tools/fork-sdk.sh`;
  at a merge to `main` move the pin in `west.yml` too.
- **Tests:** `docs/tests.md`; `tools/test-qemu.py -d <dir>`, one run at a time, in a memory-capped scope.
- **Awaiting David:** read `docs/lessons.md`, then merge `review-84` to `main`?; may the tidy delete `spike/` and the old
  results files?; pick the 109 upstream commits and fix the small fork items (parking lot #77), or leave them?; close #66
  (picolibc's digit limit) as not planned?; the Thingy:91 LiPo, then #74; is `obs/apps/once` = `erased` expected; restart
  a6b3's logger?; #37 resolder; delete the unused `docs/img/c6-io.jpg`? ktau must move to `import ztoit` and the current fork.
- **Decided:** no rebase or merge onto upstream's Zephyr port; the fork stays, upstream by `cherry-pick -x`
  (`docs/design/2026-11-26-toit-upstream-divergence.md`, addendum 2026-12-27). The six tests once "not understood" are
  traced (`docs/tests.md`). README is an overview, detail in `docs/`. TLS refuses while the clock is not set (#80). No
  half-close or socket addresses over LTE. Nordic's code by `tools/fetch-ncs.sh`, never committed. Board priority nRF, C6,
  WROOM-32. Never halt a running nRF (#23). Thingy:91: no ADP5360 node, never the 1.8 V registers (#75).
