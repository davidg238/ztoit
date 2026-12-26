# Focus

- **Next session starts with (Fable designs, Opus codes):** branch `main` (Thingy:91 stage 1 merged); #76, the
  LTE design for the Thingy:91. First: read the 2026-12-25 addendum in zephyr-port.md, then settle the secure image and
  the RAM split. The board runs on USB, battery out. Paused: #62 stage 4, `spi` (first: `lib/spi.toit`, the `spi` row of the
  2026-11-27 addendum; chip select is a `gpio.Pin` driven by the primitive).
- **Boards:** `~/workspace/board-alloc.md` (David's). 47a4 boots `tests/board/uart_loop.toit` (GPIO2 jumpered to
  GPIO11). 6e60 is lent by rete, still on the i2c build. f58c (owner "gw") runs `build-i62-vin` at fork e76ea6fb.
- **Fork:** `wip-plan2-fix-a` at e76ea6fb; check with `git ls-remote` whether it is pushed as `zephyr-port`.
  Rerun `tools/fork-sdk.sh` after any fork commit. `west` needs only ztoit's `env.sh` (it sets `ZEPHYR_BASE`).
- **Tests:** `tools/test-qemu.py -d build-i62-qemu`: 384 of 437 (`tests/qemu/results-20261128a.txt`), ztoit's
  own as `ztoit/<name>`. Board tests are boot containers: `-DCONTAINERS=…/tests/board/x.toit`, no hyphen in the name.
- **#54 is closed:** porta serves `obs/vin/drops` from f58c (0 so far; rule in rete 672dc903). Read it with
  `ssh gw85224-01 'cd ~/porta-v2 && ./porta-533 --db soak-2026-08-04.db get 7c9ebdd8f58c'`. Console rate: #64.
- **Awaiting David:** the Thingy:91 battery (LiPol quote), then the no-USB start and charging (#74);
  is `obs/apps/once` = `erased` expected; restart a6b3's logger?; #37 resolder.
  ktau must move to `import ztoit` and the current fork. Untouched: David's changes in `~/workspaceToit/vindriktning`.
- **Decided:** standard libraries on devicetree-routed pins, bus pins as numbers, transfers on the VM thread,
  `toit,platform` + `ztoit,buses` nodes (zephyr-port.md, addendum 2026-11-27). Module and library are `ztoit`;
  ztoit keeps its fork, upstream by `cherry-pick -x` (2026-11-26-toit-upstream-divergence.md). Remote console:
  nodus-toit design, addendum 2026-11-27. Board priority nRF, C6, WROOM-32. Never halt a running nRF (#23).
- **Thingy:91:** no ADP5360 devicetree node, `board.c` sets two enable bits and never the 1.8 V registers (#75).
- **Open:** P2 #76, #74, #62, #61, #37, #23, #18, #12, #8, #4. P3 #2, #3, #5, #9–#11, #14–#17, #20–#22, #26,
  #27, #33, #39, #40, #43–#46, #48–#50, #53, #55–#60, #63–#67, #69–#71, #72, #75.
