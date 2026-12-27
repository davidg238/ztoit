# Boards: memory, features, records

## Memory

| SoC (CPU) | Toit heap | RAM | C heap | Program space |
|---|---|---|---|---|
| ESP32 WROOM-32 (Xtensa LX6) | 44 KB | 192 KB + 96 KB, two banks | ~85 KB | 2.2 MB |
| ESP32-C6 (RISC-V) | 160 KB | 427 KB, one region | ~90 KB | 4 MB |
| nRF52840 (Cortex-M4) | 80 KB | 256 KB, one region | ~72 KB | 240 KB |
| nRF54L15 (Cortex-M33) | 80 KB | 256 KB, one region | ~85 KB (BLE build) | 588 KB |
| nRF9160 (Cortex-M33) | 80 KB | 230 KB, one region | ~113 KB (LTE), ~105 KB (LTE + TLS) | 352 KB |
| RP2350B (Cortex-M33) | 160 KB | 520 KB, one region | ~197 KB | 128 KB, in RAM |

- "Toit heap" is the arena Toit objects and task stacks live in, a build setting (`CONFIG_TOIT_HEAP_SIZE`).
  "C heap" is the RAM left after the firmware's static data, thread stacks, the Toit heap and, on the
  WROOM-32, WiFi's own heap; Toit's thread stacks and garbage-collector tables come out of it.
- The WROOM-32 is the tightest: its second 96 KB bank is fully assigned to the thread stacks and the Toit
  heap (312 B unassigned), so the Toit heap cannot grow. 100 sleeping tasks do not fit in it (#3).
- Measured on the builds in use: the WROOM-32 (WiFi + agent) 2026-11-22, the nRF54L15 (push to talk)
  2026-11-21 and the nRF9160 2026-12-26 on Zephyr 4.5; the C6 (Thread + agent), the nRF52840 dongle (Thread soak)
  and the RP2350B (benchmark) 2026-11-17 on Zephyr 4.2, not re-measured on 4.5.

## Links

A build carries one link, and its sockets take that link's family. The table is what ztoit has run, not everything
the chip has: the C6's WiFi has not been built.

| Link | Boards | IP | Notes |
|---|---|---|---|
| Thread | C6, nRF52840, nRF54L15 | IPv6, UDP + TCP | joins on the first `net.open`; the dongle runs an echo soak |
| WiFi | WROOM-32 | IPv4, UDP | TCP is built in but not shown; associates on the first `net.open`, disconnects after the last close |
| LTE-M | nRF9160 | IPv4, UDP + TCP + TLS | the modem's own IP stack; no half-close or socket addresses |
| Bluetooth LE | nRF54L15 | UDP only | each datagram crosses an L2CAP channel to a bonded phone, which sends it on |

## Devices from Toit

- **By devicetree label**, `import ztoit` (#7): `Sensor`, `Led`, `LedStrip`, `Key`, `I2c`, `Uart`, `Microphone`, `Lc3Encoder`.
  On the C6: a BMP180 over I2C, the BOOT button, an output pin and the on-board RGB LED ([`io.toit`](../zephyr/toit/io.toit)).
  On the nRF54L15: the LED, the microphone, an LC3 encoder and I2C.
- **Toit's standard libraries**, `gpio`, `i2c` and `uart`, on the pins the board's devicetree routes (#62): on the C6, `gpio`
  also on the Thingy:91 and `uart` on the WROOM-32. Not on the other boards yet; `spi` is not done.

## Speed

- **At least as fast as stock Toit** on a simple benchmark ([STIC](https://github.com/davidg238/performance_stic), same ESP32-C6, v2.0.0 both sides):
  interpreter-bound rows match, allocation-heavy rows are 1.2–2.2× faster (cause not yet measured, #2).
  STIC on all three CPUs: [`spike/step4/`](https://github.com/davidg238/ztoit/tree/fc109b452483a349dd97aed03780a2360b9edb31/spike/step4).

## How it got here

The `spike/` records of the first steps were removed from the tree on 2026-12-27; the links go to the last commit
that has them.

| Step | Result | Record |
|---|---|---|
| 0 | Stock Toit v2.0.0 baseline on the same board | [`spike/baseline/`](https://github.com/davidg238/ztoit/tree/fc109b452483a349dd97aed03780a2360b9edb31/spike/baseline) |
| 1 | VM core boots under Zephyr; STIC benchmark at least as fast as stock on every row | [`spike/step1/`](https://github.com/davidg238/ztoit/tree/fc109b452483a349dd97aed03780a2360b9edb31/spike/step1) |
| 2 | Programs installed in a flash registry and run in place (XIP); UDP over IPv6 on Thread | [`spike/step2/`](https://github.com/davidg238/ztoit/tree/fc109b452483a349dd97aed03780a2360b9edb31/spike/step2) |
| 3 | `net.open` provider; TCP over IPv6 on Thread | [`zephyr/toit/tcp_echo.toit`](../zephyr/toit/tcp_echo.toit) |
| 4 | Second SoC: nRF52840 dongle runs Toit from its flash registry, UDP + TCP over Thread (soak) | [#6](https://github.com/davidg238/ztoit/issues/6) |
| 5 | Third SoC: RP2350B (RAM registry); STIC on all three CPUs | [`spike/step4/`](https://github.com/davidg238/ztoit/tree/fc109b452483a349dd97aed03780a2360b9edb31/spike/step4) |
| 6 | Zephyr devices from Toit: BMP180, BOOT key, output pin, RGB LED on the C6 | [`zephyr/toit/io.toit`](../zephyr/toit/io.toit), [#7](https://github.com/davidg238/ztoit/issues/7) |
| 7 | Fourth SoC: ESP32 WROOM-32 over WiFi (IPv4), credentials from the settings store | [#25](https://github.com/davidg238/ztoit/issues/25), [#30](https://github.com/davidg238/ztoit/issues/30) |
| 8 | Signed containers installed over the air, WiFi and Thread; run-once and replace | [#31](https://github.com/davidg238/ztoit/issues/31) |
| 9 | Fifth SoC: XIAO nRF54L15 on Zephyr 4.5; UDP over BLE, microphone, LC3, I2C; push to talk | [#41](https://github.com/davidg238/ztoit/issues/41) |
| 10 | XIAO nRF54L15 on Thread: the agent checks in, and `faber install` puts a signed container on it over the air | [#51](https://github.com/davidg238/ztoit/issues/51) |
| 11 | Toit's own test suite under QEMU | [#61](https://github.com/davidg238/ztoit/issues/61), [`tests/qemu/`](../tests/qemu/) |
| 12 | Standard `gpio`, `i2c` and `uart` libraries | [#62](https://github.com/davidg238/ztoit/issues/62) |
| 13 | Sixth SoC: Thingy:91 (nRF9160): LTE-M with UDP, TCP and TLS | [#74](https://github.com/davidg238/ztoit/issues/74), [#76](https://github.com/davidg238/ztoit/issues/76), [#78](https://github.com/davidg238/ztoit/issues/78), [#79](https://github.com/davidg238/ztoit/issues/79) |
