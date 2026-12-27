# Tests

Toit's own test suite runs on the port under QEMU (`qemu_riscv32`), unmodified, with `tools/test-qemu.py` (#61). It shows
the VM and the libraries on Zephyr, not a board's radio, memory limits or drivers: for those, see [Board tests](#board-tests).

**2026-12-26: 387 of Toit's 434 tests pass**, 24 fail, 3 time out, 20 are skipped. ztoit's own 4 tests in
[`tests/qemu/`](../tests/qemu/) pass too, so the results file counts 391 of 438:
[`results-20261226b.txt`](../tests/qemu/results-20261226b.txt), with each failure's trace.
Earlier runs' result files were removed on 2026-12-27 and are in the git history.

## What does not pass, and why

| Tests | Cause | Issue |
|---|---|---|
| 20 skipped | they import packages the harness does not install, mostly `host`, for programs on a PC | |
| 10: `socket`, `socket-close`, `socket-task`, `tcp-write-close` (time-out), `keepalive`, `socket-option`, `udp-reuse-port`, `socket-timeout`, `udp`, `socket-address-bounds` | **socket gaps**: no half-close, some TCP and UDP options missing, `listen "localhost"`, a limit on datagram size, one different error | [#69](https://github.com/davidg238/ztoit/issues/69) |
| 4: `storage`, `hostname-configured`, `bitmap-slow`, `inflate` | **not in the build**: `storage` buckets, `bytemap-rectangle`, `zlib`'s run-length encoder | |
| 2: `crypto-rsa`, `crypto-rsa-async-slow` | RSA keys in Toit's `crypto` library; TLS does not use them | [#70](https://github.com/davidg238/ztoit/issues/70) |
| 3: `services-network`, `tls2`, `tls-ubuntu` | the harness: with its loopback driver, connections to outside are refused. The two TLS tests pass without that driver | [#61](https://github.com/davidg238/ztoit/issues/61) |
| 2: `containers`, `program-name` | the harness: `containers` expects to be the only image and counts the others in the firmware (101 in a full run, 5 run with three others); `program-name` expects the source path that `toit run` gives a program on a PC | |
| 2: `tls-global-cert-simple`, `tls-global-cert-slow` | they check an error's text; the port gives its code, as Toit's ESP32 build does | [#79](https://github.com/davidg238/ztoit/issues/79) |
| 1: `number` | **the C library**: picolibc prints at most `DTOA_MAX_DIG` significant digits of a double and zeros after them, where the test expects all 309 digits of the largest double. The digits printed are right | [#66](https://github.com/davidg238/ztoit/issues/66) |
| 1: `rpc` | **the test's timing**: it gives 64 calls made at once 10 ms. In that time 11 of the broker's 16 tasks had started; with 50 ms all 16 had, and the check passes | [#67](https://github.com/davidg238/ztoit/issues/67) |
| 2: `crypto`, `array-and-list` (time-outs) | **slow, not stuck**: one of the ten passes of `test-large-array-do` takes 6 s of the runner's 40 s, and the test passes with one. `crypto` runs out of time in `md5-test`: MD5 is written in Toit and the test hashes every split of every message (not timed to its end) | |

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
