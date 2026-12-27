# Focus

- **Next session starts with:** #80, certificate dates in TLS: branch `tls-dates-80` from `main`
  (fork: the same name from `zephyr-port`). First: measure whether the network gives the modem the time after `net.open`; then set the clock from it. Flash once, repeat in one boot: resets block the modem.
- **Then, in David's order:** IPv6 over LTE, against a small public server; battery and power saving (#74) once the LiPo is here.
  Paused: #62 stage 4, `spi`.
- **Boards:** `~/workspace/board-alloc.md` (David's). 47a4 boots `tests/board/uart_loop.toit`; 6e60 is lent by rete;
  f58c (owner "gw") runs `build-i62-vin`; the Thingy:91 runs `build-i79-tls`, has an active SIM, USB power, no battery.
- **Fork:** `zephyr-port` at 68830b42, here and on GitHub. After a fork commit rerun `tools/fork-sdk.sh`; at a merge to `main`
  move the pin in `west.yml` too.
- **Tests:** `tools/test-qemu.py -d build-i79-qemu`: 390 of 437, `tests/qemu/results-20261226.txt`. One run at a time: four at
  once ran the PC out of memory and killed the session.
- **Awaiting David:** the Thingy:91 LiPo (asked the
  maker 2026-12-26, weeks away), then the no-USB start, charging and the shielded LTE test (#74); is `obs/apps/once` = `erased`
  expected; restart a6b3's logger?; #37 resolder. ktau must move to `import ztoit` and the current fork. Untouched: David's
  changes in `~/workspaceToit/vindriktning`.
- **Decided:** TLS refuses to connect while the clock is not set, with a clear error, no opt-out yet (#80). the Thingy:91 port is done on USB power, TLS over LTE works without date checks (stage 4 addendum); no half-close
  or socket addresses over LTE (stage 3). Our own small secure image; Nordic's code by `tools/fetch-ncs.sh`, never committed;
  closing LTE is `AT+CFUN=4`; a modem crash reboots the node (stage 2). Standard libraries on devicetree-routed pins, transfers
  on the VM thread (addendum 2026-11-27). ztoit keeps its fork, upstream by `cherry-pick -x`. Board priority nRF, C6, WROOM-32.
  Never halt a running nRF (#23). Thingy:91: no ADP5360 devicetree node, never the 1.8 V registers (#75).
