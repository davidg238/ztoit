# ztoit — the Toit VM on Zephyr

[Toit](https://toitlang.org) is a high-level language for microcontrollers. ztoit runs its v2.0.0 virtual machine as a
[Zephyr](https://zephyrproject.org) application, so that Toit programs use Zephyr's drivers, network stacks and boards.

## Where it runs

| Board (SoC) | Network shown | Programs in flash | Installs over the air |
|---|---|---|---|
| ESP32-C6 DevKitC | Thread | yes | yes |
| ESP32 WROOM-32 | WiFi | yes | yes |
| nRF52840 dongle | Thread | yes | – |
| XIAO nRF54L15 | Thread, or Bluetooth LE through a phone | yes | yes (Thread) |
| Nordic Thingy:91 (nRF9160) | LTE-M | yes | – |
| WeAct RP2350B | none | no, in RAM | no |

Memory, measurements and per-board detail: [docs/boards.md](docs/boards.md).

## What works

- **Networking** through Toit's own `net` library: UDP and TCP over Thread and LTE-M, UDP over WiFi and
  Bluetooth LE.
- **TLS 1.2** through Toit's `tls` library, run on hardware over LTE.
- **Programs run in place from flash**, each in its own container.
- **Signed containers install over the air**, fetched by a small agent from a gateway over CoAP; console output goes back.
- **Zephyr's devices from Toit** by devicetree label (`import ztoit`): sensors, LEDs, keys, microphone. Toit's standard
  `gpio`, `i2c` and `uart` libraries work on some boards.
- **Speed**: at least as fast as stock Toit on a [simple benchmark](https://github.com/davidg238/performance_stic), same ESP32-C6.
- **Toit's own test suite**, under QEMU: 387 of 434 tests pass (2026-12-26). What the others are about:
  [docs/tests.md](docs/tests.md).

A larger example is [push to talk](https://ekorau.com/push-to-talk-toit-tailnet-llm-and-back/), with
[ktau](https://github.com/davidg238/ktau): speech from an nRF54L15 to an LLM and back.

**Not yet:** installs over the air on the nRF52840 and the Thingy:91 (– above), uninstalling over the air, updating the
firmware itself over the air, `spi`, battery power on the Thingy:91. The full list is in [docs/limitations.md](docs/limitations.md); open work and known bugs are in the [issues](https://github.com/davidg238/ztoit/issues).

## Try it

[docs/build.md](docs/build.md) has the setup, then one section per board and per network. Once set up, for an ESP32-C6:

    west build -b esp32c6_devkitc/esp32c6/hpcore -d build ztoit/zephyr -- -DCONTAINERS="$PWD/ztoit/zephyr/toit/hello.toit"
    west flash -d build

## Where to look

| For | Look in |
|---|---|
| Building, flashing, options | [docs/build.md](docs/build.md) |
| Boards: memory, links, devices, measurements | [docs/boards.md](docs/boards.md) |
| Tests, and what does not pass | [docs/tests.md](docs/tests.md) |
| What it does not do | [docs/limitations.md](docs/limitations.md) |
| Lessons from the bring-up: what failed on real boards, and why | [docs/lessons.md](docs/lessons.md) |
| Why it is built the way it is | [docs/design/zephyr-port.md](docs/design/zephyr-port.md) |
| The agent and installs over the air | [docs/design/2026-11-15-nodus-toit-design.md](docs/design/2026-11-15-nodus-toit-design.md) |
| Example programs | [zephyr/toit/](zephyr/toit/), [tests/board/](tests/board/) |
| The Zephyr module, and the application | [modules/toit/](modules/toit/), [zephyr/](zephyr/) |
| The VM's changes | the Toit fork's [`zephyr-port`](https://github.com/davidg238/toit/tree/zephyr-port) branch |
| Early experiments and benchmarks (removed from the tree; the last commit with them) | [spike/](https://github.com/davidg238/ztoit/tree/fc109b452483a349dd97aed03780a2360b9edb31/spike) |

The backend seams come from [rete](https://github.com/davidg238/rete).

## License

ztoit's own code is Apache-2.0 (`LICENSE`), matching Zephyr. The Toit sources it builds keep their licenses:
the VM is LGPL-2.1 and the Toit libraries are MIT (see the Toit fork).
