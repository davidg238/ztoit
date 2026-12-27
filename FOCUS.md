# Focus

- **Next session starts with:** #82, IPv6 over LTE: branch `lte-ipv6-82` from `main` (fork: the same name from `zephyr-port`).
  First: does the SIM's network give an IPv6 address? Flash once, repeat in one boot: resets block the modem.
- **Then:** battery and power saving (#74) once the LiPo is here; wider rollout (#83), starting with its
  clean build test. Paused: #62 stage 4, `spi`.
- **Boards:** `~/workspace/board-alloc.md` (David's). The Thingy:91 runs `build-i81`: active SIM, USB power, no battery.
  6e60 is lent by rete; f58c belongs to "gw".
- **Fork:** `zephyr-port` at 87c241be, here and on GitHub. After a fork commit rerun `tools/fork-sdk.sh`; at a merge to `main`
  move the pin in `west.yml` too.
- **Tests:** `docs/tests.md`; `tools/test-qemu.py -d build-i79-qemu`, one run at a time (four killed the session).
- **Awaiting David:** does the clean build test (#83) go before #82?; the Thingy:91 LiPo (asked the maker 2026-12-26, weeks away), then the no-USB start, charging and the
  shielded LTE test (#74); is `obs/apps/once` = `erased` expected; restart a6b3's logger?; #37 resolder; delete the unused
  `docs/img/c6-io.jpg`? ktau must move to `import ztoit` and the current fork. Untouched: his changes in `~/workspaceToit/vindriktning`.
- **Decided:** README is an overview, detail goes in `docs/build.md`, `boards.md`, `tests.md`. TLS refuses while the clock is not
  set, no opt-out yet (#80). No half-close or socket addresses over LTE (stage 3). Our own small secure image; Nordic's code by
  `tools/fetch-ncs.sh`, never committed; closing LTE is `AT+CFUN=4`; a modem crash reboots the node (stage 2). Standard libraries
  on devicetree-routed pins, transfers on the VM thread (2026-11-27). ztoit keeps its fork, upstream by `cherry-pick -x`. Board
  priority nRF, C6, WROOM-32. Never halt a running nRF (#23). Thingy:91: no ADP5360 node, never the 1.8 V registers (#75).
