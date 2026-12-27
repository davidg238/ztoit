# Focus

- **Next session starts with:** #78, TCP over LTE on the Thingy:91: new branch `lte-tcp-78` from `main` (fork: the same name from
  `wip-plan2-fix-a`). First: read Nordic's TCP socket limits (`$NCS_DIR/nrfxlib/nrf_modem/doc/sockets/`) against
  `tcp_zephyr.cc`, then one TCP echo to the gateway's `tcp-echo6`. David turns on a router rule for TCP (external 47777 to
  the gateway's 7777). Flash once, repeat in one boot (`lte_echo_soak.toit`): resets block the modem.
- **Then, in David's order:** TLS over LTE (#70 may block it); battery and power saving (#74); IPv6 over LTE, against a
  small public server. Paused: #62 stage 4, `spi`.
- **Boards:** `~/workspace/board-alloc.md` (David's). 47a4 boots `tests/board/uart_loop.toit`; 6e60 is lent by rete;
  f58c (owner "gw") runs `build-i62-vin`; the Thingy:91 has an active SIM, USB power, no battery.
- **Fork:** `wip-plan2-fix-a` at 3ede535c, on GitHub as `zephyr-port`. Rerun `tools/fork-sdk.sh` after any fork commit.
- **Tests:** `tools/test-qemu.py -d build-i76-qemu`: 384 of 437, same as `tests/qemu/results-20261128a.txt`.
- **Awaiting David:** router rule off between sessions; the Thingy:91 LiPo, then the no-USB start, charging and the shielded
  LTE test (#74); is `obs/apps/once` = `erased` expected; restart a6b3's logger?; #37 resolder.
  ktau must move to `import ztoit` and the current fork. Untouched: David's changes in `~/workspaceToit/vindriktning`.
- **Decided:** our own small secure image; Nordic's code by `tools/fetch-ncs.sh`, never committed; closing LTE is
  `AT+CFUN=4`; a modem crash reboots the node (zephyr-port.md, addendum 2026-12-26). Standard libraries on
  devicetree-routed pins, transfers on the VM thread (addendum 2026-11-27). ztoit keeps its fork, upstream by
  `cherry-pick -x`. Board priority nRF, C6, WROOM-32. Never halt a running nRF (#23). Thingy:91: no ADP5360
  devicetree node, never the 1.8 V registers (#75).
