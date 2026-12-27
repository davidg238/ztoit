# Building and flashing ztoit

[README](../README.md) has the overview, [boards.md](boards.md) what runs on which board.

## Setup

Tested from an empty directory on Linux x86-64, through to `hello` on an ESP32-C6 (#84): about 8 minutes,
5 GB for the sources and Python packages and 2 GB for the Zephyr SDK with one toolchain. Needs git, curl, cmake,
ninja, a host C++ compiler and Python 3.12 with `venv`; for the other packages Zephyr wants see its
[Getting Started Guide](https://docs.zephyrproject.org/latest/develop/getting_started/index.html).

    # 1. west, in a Python environment
    python3 -m venv venv && . venv/bin/activate && pip install west

    # 2. Zephyr 4.5, the Toit fork and ztoit, at the revisions ztoit's west.yml pins
    west init -m https://github.com/davidg238/ztoit ztoit-ws && cd ztoit-ws && west update
    west packages pip --install
    git -C toit submodule update --init --depth 1 third_party/esp-idf
    git -C toit/third_party/esp-idf submodule update --init --depth 1 components/mbedtls/mbedtls

    # 3. The Zephyr SDK, into ~/zephyr-sdk-<version>, where the build finds it
    west sdk install -t riscv64-zephyr-elf

    # 4. The stock Toit SDK v2.0.0, then the fork's compiler built into a copy of it
    mkdir -p ~/.local/state/ztoit/sdk
    curl -sSL https://github.com/toitlang/toit/releases/download/v2.0.0/toit-linux-x64.tar.gz |
      tar xz -C ~/.local/state/ztoit/sdk
    export ZEPHYR_BASE=$PWD/zephyr TOIT_SRC=$PWD/toit
    TOIT_HOST=$(ztoit/tools/fork-sdk.sh) && export TOIT_HOST

`riscv64-zephyr-elf` builds for QEMU and the ESP32-C6. Add `arm-zephyr-eabi` for the Nordic boards and the
RP2350B, `xtensa-espressif_esp32_zephyr-elf` for the WROOM-32. An SDK somewhere else is named by
`ZEPHYR_SDK_INSTALL_DIR`. In a new shell, repeat the `activate` of step 1 and the two `export` lines of step 4,
with `TOIT_HOST=~/.local/state/ztoit/sdk-fork/toit/bin/toit`.

Step 4 is there because ztoit adds primitives (the `ztoit` module) that the stock compiler does not know. A
program must be compiled by the compiler built from the same fork commit as the firmware:
`$TOIT_HOST version` prints it.

## A first run, without a board (QEMU)

    west build -b qemu_riscv32 -d build-qemu ztoit/zephyr -- -DCONTAINERS="$PWD/ztoit/zephyr/toit/hello.toit"
    west build -d build-qemu -t run

It prints the lines below and then one `tick` line every five seconds; `Ctrl-a x` leaves QEMU.

    *** Booting Zephyr OS build v4.5.0 ***
    ztoit: program 49152 B at 0, installed in the registry in 0 ms
    ztoit: program 24576 B at 49152, installed in the registry in 0 ms
    hello
    tasks started=8

The first program is Toit's system program, the second is `hello.toit`. The build prints many
`"ARRAY_SIZE" redefined` warnings: Toit and Zephyr both define it.

## A first build for a board (ESP32-C6)

    west blobs fetch hal_espressif
    west build -b esp32c6_devkitc/esp32c6/hpcore -d build ztoit/zephyr -- -DCONTAINERS="$PWD/ztoit/zephyr/toit/hello.toit"
    west flash -d build
    west espressif monitor

The console is the board's UART port at 115200 baud, and shows the same lines as under QEMU. With several
boards attached, name the port to both: `west flash -d build --esp-device /dev/ttyUSB0`,
`west espressif monitor -p /dev/ttyUSB0`.
Put your own program in `CONTAINERS`; several are separated by `;`.

## Boards

### ESP32 WROOM-32

`-b esp32_devkitc/esp32/procpu`, otherwise as the C6. See WiFi below.

### nRF52840 dongle

With Thread, first patch Zephyr, or the node stops about 1.5 s after boot (#23):
`(cd zephyr && git apply ../ztoit/patches/zephyr-nrf-802154-hfclk-ready-deferred.patch)`.

`west build -b nrf52840dongle/nrf52840 -d build-nrf ztoit/zephyr`, press the dongle's RESET
button, then `ztoit/tools/nrf-flash.sh build-nrf` (needs `nrfutil` with `nrf5sdk-tools`). Console is USB CDC ACM;
the app waits up to 3 s for the host to open it, then runs anyway.

### XIAO nRF54L15

`west build -b xiao_nrf54l15/nrf54l15/cpuapp -d build-xiao ztoit/zephyr --
-DEXTRA_CONF_FILE=prj_ble.conf`, then `west flash -d build-xiao` over the board's USB (CMSIS-DAP, OpenOCD).
A relay (rete's Pixel app) bonds once, Just Works, and forwards the UDP. For Thread instead, use the Thread and
agent confs below in place of `prj_ble.conf`.

### Thingy:91 (nRF9160)

`west build -b thingy91/nrf9160 -d build-thingy91 ztoit/zephyr`, then
`west flash -d build-thingy91` with a J-Link on its debug connector. This replaces the factory firmware on the nRF9160.
Console is the first of the board's two USB serial ports (its nRF52840 keeps the factory bridge firmware). This build
has no LTE, and its RNG is Zephyr's non-cryptographic timer generator (#74). The board's `board.c` turns on the PMIC's
3.3 V output and battery charger at boot and prints both results.

#### With LTE (#76)

Run `ztoit/tools/fetch-ncs.sh` once (Nordic's modem library, licensed for Nordic chips only).
Build the secure image, `west build -b thingy91/nrf9160 -d build-secure ztoit/zephyr/secure`, and flash it. Then the app:
`west build -b thingy91/nrf9160/ns -d build-lte ztoit/zephyr -- -DEXTRA_CONF_FILE=prj_lte.conf -DSECURE_BUILD=$PWD/build-secure`.
The APN is `CONFIG_TOIT_LTE_APN` in `prj_lte.conf`. Do not reset the board over and over: after about seven resets
the modem joins no network for 30 minutes.

### RP2350B

WeAct core, rete's out-of-tree board: `west build -b weact_rp2350b_core/rp2350b/m33 -d build-rp
ztoit/zephyr -- -DBOARD_ROOT=<rete>/nodus/oevm/zephyr`, then copy `build-rp/zephyr/zephyr.uf2` to the board in
BOOTSEL mode. Console is USB CDC ACM. The RNG is Zephyr's non-cryptographic timer generator (benchmarks only).

## Options

Each is a conf file named in `-DEXTRA_CONF_FILE="a.conf;b.conf"`. A build carries one link.

### Thread

Copy `zephyr/prj_thread.local.conf.example` to `prj_thread.local.conf`, fill in your network's
dataset, and add `-DEXTRA_CONF_FILE="prj_thread.conf;prj_thread.local.conf"` (C6, nRF52840 or nRF54L15). The node joins on
the first `net.open`, and after the last close stays attached as a sleepy end device
(`-DCONFIG_TOIT_THREAD_DOWN_DETACH=y`: disables Thread instead).

### WiFi (WROOM-32)

Add `-DEXTRA_CONF_FILE="prj_wifi.conf"`. The image carries no
network name or passphrase: the node connects to the one network in its settings store (Zephyr's
`wifi_credentials`, in the `storage` partition, which an app flash leaves alone), written at flash time by a
host tool (#30). With the store empty, `net.open` throws `FILE_NOT_FOUND`. DHCP, IPv4.

### TLS

Add `prj_tls.conf` to a build with a link: Toit's `tls` and `net.x509` libraries, TLS 1.2 (#79). Over LTE the dates of
certificates are checked, with the clock set from the network (#80). Elsewhere they are not: an expired certificate is
accepted, as on Toit's ESP32 build.

### Agent: installs over the air

Add `prj_agent.conf` and a git-ignored local conf (`prj_wifi.local.conf` or
`prj_thread.local.conf`, see the `.example` files) with the gateway's address and its public signing key. At
each `net.open` the agent checks in over CoAP; a signed container image named by the gateway is fetched into a
staging partition, verified (SHA-256, ed25519), and installed into the registry at the next boot (#31;
`docs/design/2026-11-15-nodus-toit-design.md`). Shown on the WROOM-32 over WiFi and the ESP32-C6 and XIAO nRF54L15 over Thread.
The host tool must build images with the same SDK the firmware reports: `tools/sdk-id.sh` prints that identity
(`v2.0.0+zephyr.<fork commit>`), and `tools/fork-sdk.sh` stamps it into `$TOIT_HOST version`, so rerun it after
changing the fork.

## Tests

See [tests.md](tests.md).
