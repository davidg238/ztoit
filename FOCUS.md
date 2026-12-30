# Focus

- **Next session starts with:** #82, IPv6 over LTE: branch `lte-ipv6-82` from `main` (fork: the same name from
  `zephyr-port`). First: ask for IPv4v6 in `AT+CGDCONT` and read `AT+CGPADDR=0`; flash once, repeat in one boot.
  #89 (registered, no address, nothing asks again) is in the same file, `modules/toit/lte/lte_link.c`: read its caller then.
- **Then, networking first:** #53 (Thread downlink cap), #18 (echoes lost after attach), #73 (I2S drops blocks). Lower:
  the agent's #86 and #87 (#87 changes what the gateway signs: David decides first), battery (#74) once the pack is
  here (first, with no battery fitted: read the ADP5360's charge voltage over USB, it must be 4.2 V or less), wider rollout (#83). Paused: #62 stage 4, `spi`. Upstream picks when a needed fix lands (measured: #77).
- **On `main`:** #84 (`docs/limitations.md`, the review #85 to #89, `spike/` removed) and the #85 and #88 fixes,
  closed on host tests and a C6 compile, never run on a board.
- **Boards:** `~/workspace/board-alloc.md` (David's). C6 47a4 runs `hello.toit` from the clean build test, no logger.
  The Thingy:91 runs `build-i81`. 6e60 is lent by rete; f58c belongs to "gw".
- **Fork:** `zephyr-port` at 87c241be, here and on GitHub. After a fork commit rerun `tools/fork-sdk.sh`; at a merge
  to `main` move the pin in `west.yml` too.
- **Tests:** `docs/tests.md`; `tools/test-qemu.py -d <dir>`, one run at a time, in a memory-capped scope. The agent's
  host tests: `sh zephyr/src/agent/test/run.sh`. Build environment: `source ./env.sh` at the repo root.
- **Awaiting David:** close #66 (picolibc's digit limit) as not planned?; merge `battery-74` (docs only) to `main`; the
  Thingy:91 pack: order the Jauch LP523450JU (PHR-3) and S3B-PH-K-S, solder the leads, then #74; is `obs/apps/once` = `erased` expected; restart a6b3's logger?; #37 resolder.
- **Decided:** no rebase or merge onto upstream's Zephyr port; the fork stays, upstream by `cherry-pick -x`
  (`docs/design/2026-11-26-toit-upstream-divergence.md`, addendum 2026-12-27). A refusal is kept per name
  (`docs/design/2026-11-15-nodus-toit-design.md`, addendum 2026-12-27). `spike/` is gone; its records are linked from
  `docs/boards.md`. `docs/img/c6-io.jpg` stays. README is an overview, detail in `docs/`. TLS refuses while the clock
  is not set (#80). No half-close or socket addresses over LTE. Nordic's code by `tools/fetch-ncs.sh`, never committed.
  Thingy:91 battery outside the case (`docs/design/zephyr-port.md`, "Battery, 2026-12-29").
  Board priority nRF, C6, WROOM-32. Never halt a running nRF (#23). Thingy:91: no ADP5360 node, never the 1.8 V
  registers (#75).
