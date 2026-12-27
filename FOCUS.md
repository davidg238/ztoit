# Focus

- **Next session starts with:** #78's review and merge (branch `lte-tcp-78`, the same name on the fork), then #79, TLS over
  LTE on the Thingy:91, on a new branch. First: check on paper whether #70 (RSA/EC stubs) blocks a TLS handshake, then one
  HTTPS GET with the certificate checked. Flash once, repeat in one boot: resets block the modem.
- **Then, in David's order:** battery and power saving (#74); IPv6 over LTE, against a small public server.
  Paused: #62 stage 4, `spi`.
- **Boards:** `~/workspace/board-alloc.md` (David's). 47a4 boots `tests/board/uart_loop.toit`; 6e60 is lent by rete;
  f58c (owner "gw") runs `build-i62-vin`; the Thingy:91 runs `build-i78-drop`, has an active SIM, USB power, no battery.
- **Fork:** `lte-tcp-78` at 72f5a323, on GitHub under that name; `zephyr-port` there is still 3ede535c until the merge.
  Rerun `tools/fork-sdk.sh` after any fork commit.
- **Tests:** `tools/test-qemu.py -d build-i78-qemu0`: 384 of 437, same as `tests/qemu/results-20261128a.txt`. One run at a
  time: four at once ran the PC out of memory and killed the session.
- **Awaiting David:** go for the #78 merge to `main`; router rule off between sessions; the Thingy:91 LiPo, then the no-USB
  start, charging and the shielded LTE test (#74); is `obs/apps/once` = `erased` expected; restart a6b3's logger?; #37 resolder.
  ktau must move to `import ztoit` and the current fork. Untouched: David's changes in `~/workspaceToit/vindriktning`.
- **Decided:** the Thingy:91 port is done when TLS works over LTE; no half-close or socket addresses over LTE
  (zephyr-port.md, addendum stage 3). Our own small secure image; Nordic's code by `tools/fetch-ncs.sh`, never committed;
  closing LTE is `AT+CFUN=4`; a modem crash reboots the node (addendum stage 2). Standard libraries on devicetree-routed
  pins, transfers on the VM thread (addendum 2026-11-27). ztoit keeps its fork, upstream by `cherry-pick -x`. Board
  priority nRF, C6, WROOM-32. Never halt a running nRF (#23). Thingy:91: no ADP5360 devicetree node, never the 1.8 V
  registers (#75).
