# Tests

Toit's own test suite runs on the port under QEMU (`qemu_riscv32`), unmodified, with `tools/test-qemu.py` (#61). It shows
the VM and the libraries on Zephyr, not a board's radio, memory limits or drivers: for those, see [Board tests](#board-tests).

**2026-12-26: 387 of Toit's 434 tests pass**, 24 fail, 3 time out, 20 are skipped. ztoit's own 4 tests in
[`tests/qemu/`](../tests/qemu/) pass too, so the results file counts 391 of 438:
[`results-20261226b.txt`](../tests/qemu/results-20261226b.txt), with each failure's trace.

## What does not pass, and why

| Tests | Cause | Issue |
|---|---|---|
| 20 skipped | they import packages the harness does not install, mostly `host`, for programs on a PC | |
| 10: `socket`, `socket-close`, `socket-task`, `tcp-write-close` (time-out), `keepalive`, `socket-option`, `udp-reuse-port`, `socket-timeout`, `udp`, `socket-address-bounds` | **socket gaps**: no half-close, some TCP and UDP options missing, `listen "localhost"`, a limit on datagram size, one different error | [#69](https://github.com/davidg238/ztoit/issues/69) |
| 4: `storage`, `hostname-configured`, `bitmap-slow`, `inflate` | **not in the build**: `storage` buckets, `bytemap-rectangle`, `zlib`'s run-length encoder | |
| 2: `crypto-rsa`, `crypto-rsa-async-slow` | RSA keys in Toit's `crypto` library; TLS does not use them | [#70](https://github.com/davidg238/ztoit/issues/70) |
| 3: `services-network`, `tls2`, `tls-ubuntu` | the harness: with its loopback driver, connections to outside are refused. The two TLS tests pass without that driver | [#61](https://github.com/davidg238/ztoit/issues/61) |
| 2: `containers`, `program-name` | probably the harness, which runs up to 100 tests in one firmware; not traced | |
| 2: `tls-global-cert-simple`, `tls-global-cert-slow` | they check an error's text; the port gives its code, as Toit's ESP32 build does | [#79](https://github.com/davidg238/ztoit/issues/79) |
| 2: `number`, `rpc` | **not understood**: printing a very large float, and a timeout check | [#66](https://github.com/davidg238/ztoit/issues/66), [#67](https://github.com/davidg238/ztoit/issues/67) |
| 2: `crypto`, `array-and-list` (time-outs) | not looked into; they may only be slow | |

For a program on a board, the socket gaps and `storage` matter most. Over LTE there are a few more limits: see
[boards.md](boards.md#links).

## Running them

    source env.sh
    tools/test-qemu.py -d <build-dir> -o results.txt      # all, about 9 minutes
    tools/test-qemu.py -d <build-dir> udp-test ztoit/gpio-test

Run one at a time: several at once can use up a PC's memory. `tools/test-host.sh` runs the agent's tests on the PC.

## Board tests

Programs in [`tests/board/`](../tests/board/) check what QEMU cannot: LTE, TLS over it, certificate dates, wiring on real
pins. Each says at its top what it needs, and prints PASS or FAIL. Results are in the
[design document](design/zephyr-port.md), under each stage.
