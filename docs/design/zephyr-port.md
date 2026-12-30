# The Toit VM on Zephyr — port decisions

Code: toit `zephyr-port` branch (`src/*_zephyr.cc`); ztoit `modules/toit/` (Zephyr module), `zephyr/` (app).

- **Platform macros.** `__ZEPHYR__` → `TOIT_ZEPHYR`, tested before `ESP_PLATFORM` (Zephyr's Espressif HAL defines it).
  `TOIT_FREERTOS` is also defined, meaning "embedded device"; FreeRTOS headers are guarded `!TOIT_ZEPHYR`.
- **Kernel primitives.** `Mutex` = `k_mutex`, `ConditionVariable` = `k_condvar`, current `Thread*` in k_thread
  custom data. Stacks from the libc heap at `Z_KERNEL_STACK_OBJ_ALIGN` (valid while `CONFIG_USERSPACE` is off) —
  no second fixed kernel heap.
- **Toit heap pages** come from one static `sys_heap` arena (`CONFIG_TOIT_HEAP_SIZE`), so
  `OS::get_heap_memory_range` is exact. Its 160 KB default is a guess awaiting data.
- **Time.** Monotonic = `k_uptime_ticks`; real time = `sys_clock_gettime/settime`. No POSIX layer.
- **mbedtls** is Zephyr's module: 3.6.4 on 4.2, where `CONFIG_MBEDTLS_RSA_C` is enabled only to get `BIGNUM_C`; 4.x on 4.5 (addendum 2026-11-19).
- **Boot.** A bare app cannot be the boot program: `print`'s service discovery is an RPC to the system process.
  `zephyr/toit/boot.toit` is a minimal system (toit's `SystemServiceManager` in-process, trace printing) that
  calls the app's `main`. The full `system/` + flash registry + bundled containers is the later path.
- **Stand-ins:** `open/read/write/close/lseek` return ENOSYS;
  64-bit atomics are spinlock-guarded (RV32 has none).
- **Primitive modules** missing from the build link silently as empty and fail at runtime with
  `PRIMITIVE_LOOKUP_FAILED m:n` — add the `resources/*.cc` that defines module m.

## Addendum 2026-11-14 — flash registry, XIP, sockets

- **Registry** = devicetree `toit_partition` (upper 4 MB), `spi_flash_mmap`ed; writes and erases go through
  Zephyr's flash API, whose Espressif driver keeps the mapped view coherent (`flush()` is empty, as on ESP32).
  The mmap call is Espressif-specific until another SoC needs the registry.
- **Programs run in place.** `main.cc` installs the embedded image at registry offset 0 if no valid program with
  its id is there. One program, no `system/` containers yet. The device UUID is toit's fixed host constant
  (no `getenv` on Zephyr), stable across boots, so installed programs stay valid.
- **Sockets.** `ZsockEventSource` is the `zsock_poll` counterpart of `EpollEventSource`. zsock_poll is
  level-triggered, so an fd's events are disarmed once dispatched and re-armed by the primitive that next gets
  EAGAIN; the Toit monitor processes that notification after its `clear-state`, so no wakeup is lost. An
  eventfd wakes the poll on register, re-arm and close; only the poll thread closes fds.
- **UDP is IPv6-only** (`udp_zephyr.cc`): 16-byte addresses; the library's 4-byte `#[0,0,0,0]` bind means `::`.
- **`net.open`** is served by `ZephyrNetworkProvider` in `boot.toit` (toit's `network_base.toit`), `PROXY-NONE`
  like the host: sockets run in the client. `network.address` is the OMR address, so the Thread layer enables
  `CONFIG_OPENTHREAD_SLAAC` (without it the node has only mesh-local and link-local addresses).
- **Library changes** live on the fork's `lib/` (IPv6 `IpAddress.parse`, `Client.address`/`resolve` on IPv6-only
  stacks). Programs compile with `tools/fork-sdk.sh`'s SDK: stock v2.0.0 binaries + the fork's `lib/`.
- **TCP** (`tcp_zephyr.cc`) uses the same event source and re-arm rule. Zephyr sizes TCP's send window from the
  TX buffer pool (count × 128 B / 3), so the Thread layer sets `CONFIG_NET_BUF_TX_COUNT=64` (window 2730): at the
  default 16 a 1000 B write is accepted and never sent. RX and packet counts stay default (re-measured 5/5).
- **Test echo servers** on gw85224-01, port 7777: rete's `udp-echo6` (system unit) and ztoit's `tcp-echo6` (user
  unit, `tools/gateway/`).

## Addendum 2026-11-14 — peripherals come from Zephyr, not Toit

ztoit targets Zephyr only; the interpreter is the product, drivers are the Zephyr community's. Toit's
rewrite-every-driver-in-Toit model is not followed here.

- **Wiring is devicetree.** Toit names a device by devicetree node label or alias, never by pin number.
- **Sensors:** one generic primitive over Zephyr's sensor API (fetch + channel read); any Zephyr sensor driver
  works with no per-device code. First: `bosch,bmp180`.
- **Inputs** (switches, buttons): Zephyr's input subsystem (`gpio-keys`, its debounce) delivers events into the
  Toit event loop.
- **Raw `gpio`/`i2c`/`spi`** primitives are thin shims over Zephyr's APIs: an escape hatch, and existing Toit
  driver packages can run on them. No ESP-IDF resource code, no Toit driver for a part Zephyr already supports.
- **Cost:** a part Zephyr lacks (e.g. VL6180) needs a Zephyr driver (upstreamable) or the raw-bus escape hatch.

## Addendum 2026-11-14 — second SoC (nRF52840 dongle)

- **Registry on memory-mapped flash.** Supersedes "mmap is Espressif-specific": `spi_flash_mmap` only under
  `CONFIG_SOC_FAMILY_ESPRESSIF_ESP32`; elsewhere the partition is read at the flash node's address + offset.
- **Dongle layout** (`zephyr/boards/nrf52840dongle_nrf52840.overlay`): app 0x1000–0xa0000 (`FLASH_LOAD_SIZE` makes
  overflow a link error), `toit_partition` 0xa0000–0xdc000, storage (OpenThread settings), nRF5 bootloader.
- **The program image is const, in flash** (`generate_inc_file_for_target`): it is read once, to install. As
  RAM `.data` it cost 67 KB and starved the libc heap (thread stacks), stalling the dongle after Thread attach.
- **Radio enable lives in the board overlay**; driver Kconfig follows the devicetree, so a Thread build is
  `prj_thread.conf` on any board.
- **USB CDC console:** `main` waits ≤3 s for DTR, then runs (a wall wart has no host). The dongle's Open
  bootloader enters DFU only from its RESET pin; GPREGRET 0xB1 did not work.
- **Third SoC (RP2350B, 2026-11-14).** Zephyr 4.2 has no flash driver for the RP2350's QMI, so without a
  `toit_partition` (or `CONFIG_FLASH`) the registry is a static 128 KB RAM array: programs install at boot and
  are not XIP. No entropy driver either: the board conf uses the non-cryptographic timer RNG (benchmarks only).

## Addendum 2026-11-14 — the `zephyr` primitive module and the fork compiler (#7)

Implements "peripherals come from Zephyr" above.

- **Own module, appended last.** `M(zephyr, MODULE_ZEPHYR)` is the final entry in `MODULES` (`src/primitive.h`),
  so every stock module keeps its number. Implemented in `src/resources/zephyr.cc`; other platforms get the
  weak null entry. API: `lib/zephyr.toit` (`Sensor`, `LedStrip`, `Led`, `Key`).
- **Fork compiler.** The compiler maps `#primitive.m.p` to (module, index) at compile time, so a stock
  compiler rejects a new module. `tools/fork-sdk.sh` builds the fork's `toit.compile` (≈30 s) into the SDK;
  the rest of the SDK stays stock.
- **Per device class, not per driver.** Ten primitives cover sensor, LED, LED strip and input; a new driver in
  those classes is devicetree only. Devices by node label (`CONFIG_DEVICE_DT_METADATA`); `gpio-leds`/`gpio-keys`
  children, which are not devices, from tables built from the devicetree.
- **Keys:** `INPUT_CALLBACK_DEFINE` runs on Zephyr's input thread, which is not a Toit thread and must not take
  Toit locks (it aborted with "thread must be present"). The callback marks the key pending and gives a
  semaphore; `ZephyrKeyEventSource`'s own thread dispatches. Only built with `CONFIG_INPUT`.
- **Bare-board test.** The C6's BOOT button and on-board WS2812 (`ws2812-i2s`, data line only) need no wiring.
  `spi2` is disabled: the board dts puts it on GPIO6/7, `i2c0`'s pins.
- **Driver quirk:** Zephyr's `bosch,bmp180` reports temperature on `DIE_TEMP`, not `AMBIENT_TEMP`.

## Addendum 2026-11-17: a patched Zephyr for nRF Thread (#23)

- **Zephyr carries one local patch,** `patches/zephyr-nrf-802154-hfclk-ready-deferred.patch`, applied by hand
  in the west workspace (`git -C $ZEPHYR_BASE apply`); nothing applies it automatically yet. Without it an nRF
  board whose HF crystal is already running (USB, on the dongle) panics on the first transmit from a sleeping
  radio, which the always-sleepy node of design §7 does at once.
- **Why:** `nrf_802154_clock_hfclk_start()` is asynchronous by contract, but with the clock already on Zephyr's
  glue gets the onoff notification inside the request, and the open-source radio scheduler then changes the
  driver's state in the middle of `nrf_802154_core_cca`. The patch delivers that notification from a `k_timer`
  once it can take the driver's critical section. A one-tick deferral alone is not enough (it still panicked).
- **Cost:** the patch declares two driver-internal functions by hand, and upstream `main` has the same glue, so
  it must be carried until it is fixed upstream.
- **Debug options** (off by default): `-DFATAL_DUMP=ON` reports a fatal error at the next boot (the USB CDC
  console cannot print one), `-DHFCLK_HOLD=ON` reproduces the dongle's clock condition on a board without USB.

## Addendum 2026-11-17: the mapped registry needs a real flush on Espressif (#31, #33)

- **Found:** `FlashAllocation::commit` failed 2 of 3 over-the-air installs on the WROOM-32 while the header was
  in flash. A boot-time reproducer (read a page through the mapping, write it, read again) gave 32 of 32 pages
  stale on the WROOM-32 and on the ESP32-C6.
- **Cause, as far as measured:** `esp_mmu_paddr_find_caps()` answers not-found for the registry's
  `spi_flash_mmap` mapping, so the HAL's write skips its cache flush. Why the lookup misses is open (#33).
- **Fix (fork `50f0be99`, `7fb2838e`):** `FlashRegistry::flush()` calls `cache_sync()` on the ESP32 and
  `cache_hal_invalidate_addr()` over the mapping on the other Espressif SoCs; 0 of 32 stale after.
- **Invalidates** the earlier comment in `flash_registry_zephyr.cc` that Espressif's write keeps the mapped view
  coherent. Earlier installs passed because the pages had not been read before they were written.

## Addendum 2026-11-19: a second Zephyr, v4.5.0, for the nRF54L15 (#41)

- **Decision (David, 2026-11-19): upgrade, not backport.** v4.5.0 defines `xiao_nrf54l15`. It lives in its own
  west workspace, `~/zephyr-4.5`, with SDK 1.0.1 (its `SDK_VERSION`) and its own venv. SDK 1.0.1 is not
  registered with CMake (`setup.sh` without `-c`), so 4.2 builds keep SDK 0.17.4.
- **`~/zephyr-esp32` (4.2 plus the #23 patch) stays** for the C6, WROOM-32 and dongle until each is re-proven on 4.5.
- Every build sets `ZEPHYR_BASE` explicitly: unset, CMake resolves to the NCS Zephyr (#42).
- **The XIAO nRF54L15 boots on 4.5** (ktau rung 2, 2026-11-19). The app links at 0x0 up to 0xc2000
  (`CONFIG_FLASH_LOAD_SIZE`), `toit_partition` takes the unused MCUboot slot1 (0xc2000, 712 KB, RRAM; installs
  survive a reset), and the heap is 80 KB. Static RAM is 114120 of 262048 B.
- **Mbed TLS 4 on 4.5.** The VM core's legacy crypto is private there. `modules/toit/mbedtls4/` forwards the old
  header names to `mbedtls/private/`, and `zephyr/CMakeLists.txt` picks `crypto_mbedtls{3,4}.conf` from
  `$ZEPHYR_BASE/VERSION`. Bignum comes in through ECC, because TF-PSA's `rsa.c` fails `-Werror` with only the RSA
  public key. The VM links only bignum, SHA-256/512 and entropy: the `crypto` primitives are compiled out on
  Zephyr (no `CONFIG_TOIT_CRYPTO`), on 4.2 as on 4.5.
- **Fork `3e1418df`:** a primitive argument renamed (`_raw_current` is a 4.5 kernel macro), and plain `fwrite` on
  Zephyr (4.5 defines `_POSIX_THREAD_SAFE_FUNCTIONS`, but picolibc has no `*_unlocked`).

## Addendum 2026-11-19: I2C from Toit, and sensor interrupts as keys (#41)

- **I2C is one generic primitive,** `zephyr.i2c_transfer` (write, read, or write-then-read with a repeated start,
  on a bus found by node label), appended last in `MODULE_ZEPHYR`. Toit's `zephyr.I2c` devices implement
  `serial.Device`, so chip drivers are Toit over `serial.Registers`, not per-chip C (fork `a0e984e1`).
- **A sensor's interrupt pin is a `gpio-keys` child** in the board overlay, waited on with `zephyr.Key`: no new C.
  Set `debounce-interval-ms` to the pulse: the LSM6DS3TR-C's tap pulse is a few ms, and the 30 ms default
  swallowed it (ktau journal 03).
- **Device primitives check the driver class** (`DEVICE_API_IS`, from a helper outside `namespace toit`), so a
  label of another class throws `WRONG_OBJECT_TYPE` instead of calling a foreign API table (fork `a035bb0e`).

## Addendum 2026-11-19: the microphone (#41)

- **One generic `dmic` primitive group,** `mic_start`/`mic_read`/`mic_stop`, on any device found by node label;
  `zephyr.Microphone` in Toit. Format fixed in C at 16 kHz, 16-bit, mono, 100 ms blocks from a static 4-block slab;
  the gain (`--gain-db`, ±20) comes from Toit (fork `45549fe5`).
- **`mic_read` never waits;** Toit polls every 10 ms while recording. The tap wait stays event-driven. An
  event-driven read waits for rung 8's power numbers.
- **The nRF driver stops itself silently when Toit falls behind,** so `read` throws `MICROPHONE_STOPPED` after 1 s
  without a block. **`start` takes the microphone over:** it stops and frees whatever an earlier owner left
  (fork `a4eb6395`; slack follow-up #45).
- New primitives also need an entry in `src/compiler/propagation/type_primitive_zephyr.cc`, or `toit.compile`
  fails to link.

## Addendum 2026-11-21: UDP over Bluetooth LE to a relay (#41)

- **`udp_ble.cc` beside `udp_zephyr.cc`; a build picks one** (`prj_ble.conf`). The transport is rete's `udp_ble.c`
  ported (one bonded phone, one L2CAP channel, a ring per socket); `net.open` returns it. A send while the channel
  is down is dropped, as UDP over a down link (fork `1b737ec2`, `b3964baa`).
- **The bond is in ZMS settings** on the nRF54L's RRAM; without a backend Zephyr keeps it in RAM only.
- **The board asks for a 7.5–15 ms connection interval, always.** Zephyr's receive path grants one credit at a time,
  so at 50 ms the relay delivers ~4 datagrams/s of 400 B. It costs power; nodes are on USB. On-demand is #46.
- Measurements: ktau `docs/journal/06-udp-over-ble.md`.

## Addendum 2026-11-21: one Zephyr tree, 4.5 (#47)

- ztoit stays current on 4.5 only (David, 2026-11-21): nobody else depends on 4.2, and two trees cost two SDKs
  and the `ZEPHYR_BASE` trap (#42). This supersedes "4.2 stays" in the 2026-11-19 addendum once #47 re-proves the
  C6, WROOM-32 and dongle on 4.5. ktau (#41) ended at rung 7; its posts tell the 4.2 → 4.5 story.

## Addendum 2026-11-22: what moving to 4.5 took (#47)

All four boards build from `~/zephyr-4.5` (upstream v4.5.0; the 4.2 fork's C6 radio fixes are upstream) and
`env.sh` points there. Re-proven: C6 Thread + agent install, WROOM-32 WiFi + agent installs, dongle Thread soak.
What 4.5 broke, and the fix (each one line in the code it touches):

- OpenThread's default security config makes the `PSA_WANT_*` symbols promptless, so conf lines were ignored:
  `TOIT` now `select`s them (`modules/toit/Kconfig`); `crypto_mbedtls3.conf` and the version branch are gone.
- CoAP client API (response struct; path and options in the request): `agent.c`. The 69-character blob path
  needs `CONFIG_COAP_CLIENT_MAX_PATH_LENGTH=69`, guarded by a `BUILD_ASSERT`.
- The CoAP client now takes an eventfd: Toit declares `ZVFS_EVENTFD_ADD_SIZE_TOIT`.
- The Espressif tables dropped `scratch_partition`: the overlays declare `stage_partition` at the same place.
- The ESP WiFi heap grew 40 → 50 KB: the WROOM-32 Toit heap is 44 KB. A reboot while associated left the radio
  unable to find the AP: the agent calls `esp_wifi_stop()` before its install reboot.
- nRF52840: the #23 clock patch is ported (4.5 uses the other branch of the same file), and OpenThread's radio
  workqueue overflows 512 B: 1024 B in the dongle's board conf.

## Addendum 2026-11-22: Thread on the XIAO, and a UART for Toit (#51, #52)

- Correction to the line above: the radio workqueue overflow is not the dongle's alone. The XIAO nRF54L15 hit it
  during an agent fetch, so `CONFIG_OPENTHREAD_RADIO_WORKQUEUE_STACK_SIZE=1024` lives in `prj_thread.conf` (#51).
- The XIAO's agent staging area (`stage_partition`, 124 KB as on the C6) comes off the end of its toit partition,
  now 588 KB (`boards/xiao_nrf54l15_nrf54l15_cpuapp.overlay`).
- `zephyr.Uart` receives only: an ISR fills one ring, Toit polls it every 20 ms, as the microphone does. One UART
  at a time; dropped bytes are counted and returned by `close`. The ring is plain `.bss`: `RING_BUF_DECLARE` is
  `__noinit`, which the WROOM-32 maps to its full dram1 bank. Transmit waits for a board that needs it.
- App wiring stays out of the board overlays: the Vindriktning's pin and the I2C it displaces are in
  `zephyr/vindriktning.overlay` with `prj_vin.conf` (#52).

## Addendum 2026-11-26: the fork and upstream Toit

- **ztoit maintains its own Toit fork**; upstream fixes come across by cherry-pick. The comparison with
  upstream's Zephyr port, the name collisions and the pick log are in `2026-11-26-toit-upstream-divergence.md`.
- **Two statements at the top of this document are superseded by the code.** The current `Thread*` is found from
  `k_current_get()`, not kept in k_thread custom data (Espressif's WiFi adapter owns that slot). Toit heap pages
  come from a static arena with a page map, not `sys_heap` (`os_zephyr.cc`, both with their reasons).

## Addendum 2026-11-27: Toit's standard `gpio`, `i2c`, `uart` and `spi` libraries (#62)

Goal: a Toit package written against `gpio.Pin`, `i2c.Bus`/`i2c.Device`, `uart.Port` or `spi.Bus`/`spi.Device`
runs on the port unchanged. The `ztoit` device API (by devicetree label) stays beside it; this is the "thin
shims" line of the 2026-11-14 peripherals addendum, built.

**Rules**

- **A pin number is 32 × port + pin**, the numbering upstream's Zephyr port uses. On Espressif that is the GPIO
  number; on Nordic P0.x is x and P1.x is 32 + x.
- **The board says which pins Toit may take.** A `toit,platform` node lists the GPIO controllers in order
  (`gpio-ports`) and the pins that need `--allow-restricted` (`reserved-pins`): flash, console, strapping pins,
  and every pin a devicetree device already owns (LEDs, keys, a sensor's bus). Same binding and property names as
  upstream's port, so a board file means the same thing in both.
- **A bus is opened by naming the pins the board gave it.** Pin routing is devicetree's (`pinctrl`), fixed per
  hardware revision. A `ztoit,buses` node holds one child per controller Toit may open: the controller's phandle
  and its pin numbers (`sda`/`scl`, `tx`/`rx`, `clock`/`mosi`/`miso`). `i2c.Bus --sda=6 --scl=7`
  finds the controller whose child says 6 and 7; any other pair throws `INVALID_ARGUMENT`. The library sources
  are not changed.
- **No primitive without the node.** The modules are compiled and linked only when the devicetree has the node
  (`CONFIG_DT_HAS_TOIT_PLATFORM_ENABLED`); otherwise the primitives are absent and a call fails
  `PRIMITIVE_LOOKUP_FAILED`, as before this work. No new Kconfig option.

**Per library**

| Library | Backing | Notes |
|---|---|---|
| `gpio` | `gpio_pin_configure`, `gpio_pin_get_raw`/`set_raw`, a `gpio_callback` on both edges | upstream's `gpio_zephyr.cc`, `pins_zephyr.*`, `event_sources/zephyr.*` and `zephyr_error` taken as they are, with one change: the resource remembers the flags it last configured instead of asking the driver (`gpio_pin_get_config`), which Zephyr 4.5's Espressif GPIO driver does not implement. A claimed pin has one configurer, so the remembered flags are the pin's flags (the initial-level bits are not remembered, so a later `set-pull` keeps the current level) |
| `i2c` | `i2c_configure` + `i2c_transfer` on the matched controller | controller role only; target role stays `UNIMPLEMENTED`. 7-bit addresses, 100 and 400 kHz. A `ztoit,buses` child is I2C when it names `sda` and `scl`. The bus claims its pins without the `reserved-pins` check (the child is the board's grant) and releases them without reconfiguring, so pinctrl keeps routing them for the next open and for a devicetree device on the same controller. Pins are numbers only: a `gpio.Pin` argument (deprecated upstream) fails `INVALID_ARGUMENT`, because a Pin configures its pin as GPIO and closing it disconnects the pin; on the C6 that left `i2c0` and the BMP180 driver dead until reboot, and the next `bus.scan` blocked the VM for 56 s. `pull-up` is ignored: pinctrl sets the pulls |
| `uart` | interrupt-driven API: RX into a per-port ring, TX from the caller's buffer through the TX-ready interrupt | replaces the single global ring of `ztoit.Uart`, which then becomes a wrapper or goes; no RTS/CTS, no RS-485 at first. The port's `errors` call returns the bytes dropped because the ring was full, readable while the port is open; `ztoit.Uart` gets the same as `dropped` (#54) |
| `spi` | `spi_transceive` on the matched controller | chip select is any `gpio.Pin`, driven by the primitive around the transfer, so Zephyr needs no patch for a run-time CS |

**Transfers run on the VM thread.** `device_transfer_start` does the whole I2C or SPI transfer and posts the
"done" event; `finish` hands back the result. Upstream's port gives each bus a worker thread instead. Not done
here because a thread costs a stack on the nRF52840, and `ztoit.I2c` has transferred inline since 2026-11-19
without trouble. Cost: all Toit tasks stop for the length of a transfer, and on a stuck bus for the driver's own
timeout. A long SPI transfer (a display frame) is the case that would earn the worker thread; measure first.

**What this does not do**

- **Pins are not re-routed at run time.** Upstream's port does that for Nordic parts through `pinctrl`'s dynamic
  states; the pin encoding is per SoC family, and this port has three. A program that picks pins the board did
  not route fails at `Bus` construction, with the error above.
- **ADC, PWM, DAC, touch, pulse counter, RMT, I2S**: not in this issue. ADC and PWM are the next two if a real
  project asks.
- **The pin table can drift from `pinctrl`**: both are written by the board's author. The table only selects a
  controller, so a wrong entry opens the right bus under the wrong pin numbers; it cannot move a signal.

**Proof**

- Under `qemu_riscv32` with Zephyr's emulators (`zephyr,gpio-emul`, `zephyr,i2c-emul-controller` with an emulated
  target, `zephyr,uart-emul`, `zephyr,spi-emul-controller`) in the #61 harness: Toit tests written against the
  standard libraries. GPIO needs two emulated pins joined by a few lines of test-only C.
- On a board: the C6 with a jumper between two free pins (edges, pulls) and the BMP180 already on its `i2c0`,
  read through `i2c.Bus` by an unmodified Toit driver package.
- Each stage reports flash and RAM against the build before it, for the C6 and the nRF52840 dongle.

**Order:** `gpio`, `i2c`, `uart`, `spi`; one fork commit and one ztoit commit per stage.

## Addendum 2026-11-28: the `uart` stage (#62, #54)

Upstream's `uart_zephyr.cc` is not taken: it is Nordic-only (asserts nRF5340, async DMA API, run-time pinctrl).
`src/resources/uart_zephyr.cc` is the fork's own, on Zephyr's interrupt-driven API.

- **A port opens the `ztoit,buses` child that names its pins.** A child is a UART when it names `tx` or `rx`.
  Each pin given to `uart.Port` must equal the child's; a pin not given is not claimed, and its direction is not
  started. `rts`, `cts`, inversion and any mode but `MODE-UART` fail `INVALID_ARGUMENT`; a `gpio.Pin` is refused
  as in `i2c`. Pins are claimed without the `reserved-pins` check and released without reconfiguring.
- **By label too.** `uart.Port "uart2" --baud-rate=…` (the library's device-path constructor) opens the child
  whose controller has that node label, with every pin the child names. This is what `ztoit.Uart` needs.
- **Receive:** the ISR moves the driver's FIFO into the port's ring and sets the read state; no polling. The
  ring is allocated at open, 768 B, or 4096 B with `--large-buffers` (the sizes `lib/uart.toit` documents).
- **Transmit:** `write` copies into a 256 B ring and returns the count taken; the TX-ready interrupt drains it
  and sets the write state when it empties. `flush` returns when the ring is empty. Cost: the driver's own FIFO
  (128 B on Espressif) may still be shifting out, so a baud change or a close right after `flush` can cut it.
  Break (`--break-length`, `wait-for-break`), control flags and the console port are `UNIMPLEMENTED`.
- **`errors` is a lower bound on bytes lost:** the bytes that found the ring full, plus one for each overrun the
  driver reports (`uart_err_check`), where the hardware lost at least one byte. Readable while open; never reset.
- **`ztoit.Uart` becomes a Toit wrapper** over `uart.Port` by label: `read`, `dropped` (new, = `errors`), and
  `close`, which still returns the count. The global ring and the `uart_open`/`uart_read`/`uart_close`
  primitives of the `ztoit` module go. Two changes for its users: the board needs the `toit,platform` and
  `ztoit,buses` nodes (the WROOM-32 gets them with this stage; the Vindriktning's child is in
  `vindriktning.overlay`), and a second open of the same UART throws `ALREADY_IN_USE` instead of taking it
  over. A killed container's port is closed with its process, which is what the take-over was for.
- **Needs** `CONFIG_UART_INTERRUPT_DRIVEN` (a build error names it when a UART child exists without it). The
  console UART must not be listed as a child.
- **Proof:** QEMU on `zephyr,uart-emul` with its `loopback` property (echo, a flush, an overfilled ring whose
  `errors` equals the bytes written minus the ring size); the C6 with uart1 on the GPIO2–GPIO11 jumper, routed
  in a test overlay, not the board's; then the Vindriktning on f58c reporting `dropped`.

## Addendum 2026-12-25 — Thingy:91 (nRF9160), stage 1: the VM runs (#74)

- **Goal:** `hello.toit` prints and a Toit program blinks an LED. Not in this stage: the modem, the sensors, the
  agent, any change to the board's nRF52840.
- **Secure-only.** One image linked at 0x0, no MCUboot and no TF-M. Nordic's modem library needs a non-secure build,
  so stage 2 (LTE) moves the image under a secure one and gives up part of the RAM to it and to the modem.
- **Tree: Zephyr 4.5**, the one tree (#47). *Considered:* the nRF Connect SDK 3.2.4, which has the board and the
  modem library, but is Zephyr 4.2.99 with Mbed TLS 3.6: a second tree, and ztoit is on Mbed TLS 4. The cost is
  carrying Nordic's modem glue in stage 2.
- **Board:** Zephyr 4.5 has the SoC but not the board, so `thingy91` is an out-of-tree board in this repo, adapted from
  Zephyr's nRF9160 DK (Apache-2.0); Nordic's `thingy91` files are under its 5-Clause licence, so only pin numbers
  and voltages come from them. The ADP5360 PMIC is
  left out of the devicetree: its BUCK output is the nRF9160's own supply, and Zephyr 4.5's
  `regulator_adp5360_init` writes the BUCK config register with the enable bit clear (3.2.4's kept it), so the chip
  would cut its own power at every boot (#75). Corrected 2026-12-26: leaving the
  PMIC wholly alone was wrong. Its 3.3 V output and charger are off after a power cycle (read over I2C); the
  factory firmware's settings had survived our flashes and hidden that. `board.c` sets the enable bit of each
  (`0x2B`, `0x07`), keeps the chip's own voltage and charge limits, and never writes the BUCK registers.
- **Power, as tested 2026-12-26:** a cold start on USB works, with or without a battery fitted. A start without USB and
  charging are untested: the board's battery reads 10 mV at its plug and is removed until a replacement comes (#74).
- **Battery, 2026-12-29:** the cell itself (LP803448, 1350 mAh) reads 3.00 V at its tabs, so the 10 mV is probably its
  protection board having disconnected it; not proven, and no recovery was tried. Replacement chosen: Jauch
  LP523450JU+PCM+JST PHR-3 70MM ([datasheet](https://www.jauch.com/downloadfile/63bedb31cabb36c600600ee0ce09460cb/lp523450jupcmjst_phr-3_70mm.pdf)),
  1000 mAh, 10K NTC (B 3435), outside the case because its 53 mm maximum exceeds the 50 mm inside. Plan: solder the
  old plug's leads to a JST S3B-PH-K-S header by colour. J3 (Nordic's schematic): 1 GND, 2 thermistor, 3 battery +.
  Before any battery is connected: read the ADP5360's charge voltage over USB. `board.c` enables the charger at boot
  without setting it, and the pack's limit is 4.2 V.
- **Console:** `uart0`, which the nRF52840's factory bridge firmware passes to USB. Fallback: RTT over SWD.
- **Flash:** app, then `toit_partition`, then storage; sizes are in the board overlay. The heap starts at the XIAO's.
- **Random numbers:** Zephyr 4.5 has no entropy driver for the secure nRF9160, so stage 1 uses the timer generator, as
  the RP2350B does. Stage 2 needs a real source before any key is made.
- **Measured (2026-12-25, `hello.toit`):** flash 248908 B of 640 KB, static RAM 112520 B of 256 KB, the 80 KB heap
  included. First boot installs both programs in 0.9 s; a reset finds them in the registry. The console is the first
  USB port (`if00`). `tests/board/thingy91_led.toit` passes, and `gpio.Pin 12` throws `RESTRICTED_PIN`.

## Addendum 2026-12-26 — Thingy:91, stage 2: UDP over LTE (#76)

**Goal:** a Toit program on the Thingy:91 sends UDP datagrams over LTE and gets them back from an echo server.
Not in this stage: GNSS, the agent, TLS, power saving (PSM, eDRX), modem firmware updates, NB-IoT.

**What goes under the app: our own small secure image**

Nordic's modem library runs only in a non-secure image, so a secure one must boot first and hand over.

| Considered | RAM left for the app | Why (not) |
|---|---|---|
| **Our own secure image** (chosen by David, 2026-12-26) | 230 KB | one Zephyr tree; we own the TrustZone setup code |
| TF-M as Zephyr 4.5 carries it | 128 KB by default, with 40 KB more for the modem | a new module to carry; no hardware random source found in its nRF91 files; the 80 KB heap leaves little |
| nRF Connect SDK 3.2.4 for this board | about 206 KB with its minimal TF-M | the second tree that stage 1 rejected, on Mbed TLS 3.6 |

- **It is a Zephyr app**, `zephyr/secure/`, built with `CONFIG_TRUSTED_EXECUTION_SECURE`, no threads and no system
  clock. It does four things: gives memory, peripherals, pins and interrupts to the non-secure side (SPU, NVIC);
  gives the modem non-secure access; offers one secure call, `secure_random(buffer, length)`; jumps to the app.
- **It protects nothing.** Everything except its own flash, its RAM and the CryptoCell belongs to the app. It exists
  because the modem library needs it. Keys get no more protection than on the other boards.
- **`secure_random` checks its arguments:** the whole buffer must be non-secure RAM, or it returns an error.
- **Faults and resets stay the app's:** HardFault, BusFault and NMI go to the non-secure side, and the app may
  reset the chip, so ztoit's crash output works as before. A SecureFault prints its address and resets.
- **Built and flashed on its own**, before the app. The app's build takes the secure build's directory for the
  secure call's link library. It changes rarely, and a normal `west flash` writes only the app.

**Memory**

| Flash | Size | | RAM | Size | |
|---|---|---|---|---|---|
| `0x00000` | 32 KB | secure image (one SPU region) | `0x20000000` | 8 KB | secure image (one SPU region) |
| `0x08000` | 608 KB | app | `0x20002000` | 18 KB | shared with the modem |
| `0xa0000` | 352 KB | `toit_partition`, not moved | `0x20006800` | 230 KB | app |
| `0xf8000` | 32 KB | storage, not moved | | | |

- The modem reads only the lower 128 KB of RAM, so its share sits right above the secure image. Its size is the
  library's defaults: 1256 B control, 8320 B send, 8192 B receive, no trace.
- Stage 1's app used 112520 B of RAM, heap included. The heap stays at 80 KB here; the spare RAM is measured at the
  end, not spent in advance.

**Random numbers:** Nordic's `nrf_cc310_platform` library (binary, the no-interrupts build) in the secure image
drives the CryptoCell's hardware generator. A small Zephyr entropy driver in the app calls `secure_random`.
This replaces the timer generator, which goes from the board's conf in the same commit.

**Nordic's code stays out of this repo.** The modem library and its glue are under Nordic's 5-Clause licence
(Nordic chips only). `tools/fetch-ncs.sh` fetches `sdk-nrf` and `nrfxlib` at 3.2.4's revisions into `$NCS_DIR`; as
`west` projects they would be loaded as Zephyr modules (corrected 2026-12-26). ztoit's module compiles the few glue files it needs by path
(`nrf_modem_lib.c`, `nrf_modem_os.c`, `nrf9x_sockets.c`, `fault.c`, `sanity.c`); neither repo is loaded as a Zephyr
module, which would bring in all of Nordic's Kconfig. ztoit supplies the options they read, and the `pm_config.h`
they expect, over the board's devicetree. Zephyr 4.5 needed no patch to them, only the socket names of Nordic's
Zephyr fork (`modules/toit/lte/socket_ncs.h`, Apache-2.0).

**Sockets:** the glue registers the modem as Zephyr's offloaded socket provider, so `udp_zephyr.cc` stays as it is.
`ZsockEventSource` polls sockets together with its wake `eventfd`, which offloaded sockets often refuse; Nordic's
glue implements the ordinary poll calls, so the mix works. The receive primitive also needs the modem's
non-blocking peek. IPv4 only, with Zephyr's own IP stack left out.

**The link:** `net.open` gets an LTE branch beside Thread's and WiFi's in the fork's `ztoit.cc`.

- The first open starts the modem library, selects LTE-M, sets the APN and turns the radio on. The link is up when
  the modem reports registration, home or roaming. Closing the last user turns the radio off (`AT+CFUN=4`).
  The modem counts resets not preceded by `AT+CFUN=0` and, after about seven, joins no network for 30 minutes;
  `net.open` keeps trying and says so at its timeout (`LTE_STATE_RESET_LOOP`). Repeat tests in one boot
  (`tests/board/lte_echo_soak.toit`), not by reset.
- **A crash of the modem's own firmware reboots the node** (David, 2026-12-26): Nordic's library forgets the open sockets
  when it restarts, so their programs would hang or abort the VM. Cost: every program restarts, and it counts as a reset.
- AT commands can block, so they run on a work queue; Toit polls the link's state, as it does for Thread and WiFi.
- The APN is a Kconfig string, set for the SIM in use (Hologram). It is not a secret; a SIM's numbers are never
  printed or committed.
- A first registration can take minutes while the modem scans. The open timeout is one constant, set from what the
  first runs show; the error says whether the SIM, the registration or the modem failed.

**Order, each step proven before the next**

1. **Boot.** Secure image, then `hello.toit` non-secure. Proof: hello and the LED program run; a deliberate read of
   secure RAM faults; a software reset restarts cleanly; reflashing the same app keeps the installed programs.
2. **Random.** Proof: two boots give different bytes, and a secure-RAM pointer is refused.
3. **Modem.** The library starts and `AT+CGMR` returns the modem's firmware version. No SIM needed. If that firmware
   is too old for the library, stop here: updating it is a separate decision.
4. **Link.** With an activated SIM, `net.open` returns and reports an address.
5. **Echo.** `tests/board/lte_echo.toit`: 100 datagrams, with losses and round-trip times reported, then close and
   reopen. The echo server is reached through a router port forward that is open only during the test.

Steps 1 and 3 carry the risk. If step 1 or the glue will not work on Zephyr 4.5, the fallback is the 3.2.4 tree.

**Not known yet**

- Whether USB power alone covers the modem's transmit peaks; the board has no battery (#74). A reset or brown-out
  while registering is the sign to look for.
- The modem firmware version on this board, and whether it fits library 3.2.
- Whether LTE-M coverage reaches the bench.

**Measured 2026-12-26** (modem firmware 1.3.1, LTE-M roaming, about -95 dBm, USB power, no battery)

| | |
|---|---|
| Echo, 32 B | first run 90 of 100, then 15 runs of 100 of 100 (10 of them in one boot); mean 240 ms |
| Echo, 1200 B; 10 more after closing and reopening | all returned |
| `net.open` | 88 s the first time with a new SIM, then 3.4 to 30 s |
| App with the echo test | 323 KB flash, 120 KB static RAM (stage 1's `led` app: 113 KB) |
| Resets while transmitting | none seen |

- **Sockets:** the mix of offloaded sockets and the wake `eventfd` works, as does the non-blocking peek.
- **Unexplained:** the first echo run's 10 losses. The server saw 108 of 111, and the modem registered again twice
  during the run. Not seen since, so not proven to be the radio.
- **Two programs with sockets at once:** `lte_echo_soak` beside `lte_echo_second`, both PASS.
- **Link lost under an open socket** (`tests/board/lte_drop.toit`): the poll thread spun on the socket's error and left the
  program 59 % of its CPU time; now 99 %, and a read throws the network's error.
- **Network lost during a run** (`tests/board/lte_cover.toit`, the modem made to search again with `AT+COPS=0`): 8 echoes lost,
  then after about 50 s both sockets failed with the network's error; the program reopened in 18 s and went on. Foil and a
  tin did not block the signal, so loss of coverage itself is not shown; retest with the battery (#74), without the USB cable.
- **Modem crash:** shown with a made-up fault, not a real one. **Reset loop:** the message at the timeout is not run.

## Addendum 2026-12-26 — Thingy:91, stage 3: TCP over LTE (#78)

TCP runs in the modem's firmware, reached through Nordic's modem library; `tcp_zephyr.cc` works over it with one change (fork 72f5a323).

**Limits of the modem library** (3.2.4: no call for them in `nrf_socket.h`), accepted by David 2026-12-26:

| Toit | Over LTE | |
|---|---|---|
| `no-delay` | ignored, reads back false | HTTP, MQTT and TLS all set it, so it must not throw |
| `peer-address` | throws "not supported" | the fork could remember it from `tcp-connect`; added when something needs it |
| `local-address` | throws "not supported" | the modem gives its IP, but no call was found for the port |
| `out.close` (half-close) | throws "not supported" | `close` ends both directions; `pkg-http`'s `close-write` can reach this |

**Measured** (same modem, network and power as stage 2)

- `tests/board/lte_tcp.toit` beside `lte_tcp_second.toit`: both PASS. 100 and 50 echoes of 32 B, mean about 245 ms;
  1000 to 16000 B back unchanged; the server closing gives end of stream, the server resetting throws.
- Two small writes in a row took 486, 876 and 1283 ms to come back, against 245 ms for one: join small writes into one.
- Link lost under an open connection (`tests/board/lte_tcp_drop.toit`): PASS. The program keeps 99 % of its CPU time, the
  read throws the network's error, and a new `net.open` took 3.4 s.
- QEMU: every test as in `tests/qemu/results-20261128a.txt`. The C6 and nRF52840 builds compile with the fork change, not run.

**The port counts as done** (David, 2026-12-26) when TLS works over LTE (#79): "done on USB power" until the battery checks
of #74. Power saving, IPv6 over LTE, the agent over LTE, GPS and the sensors are new work, not part of it.

## Addendum 2026-12-26 — Thingy:91, stage 4: TLS over LTE (#79)

Toit's `tls` and `net.x509` libraries run on the port, on any board with sockets: add `zephyr/prj_tls.conf`
(`CONFIG_TOIT_TLS`). TLS 1.2, client and server, by Mbed TLS 4 on the node, not by the modem: the same code on every
board, and Toit's own API. #70 (the `crypto` library's RSA and EC keys) is not involved: Mbed TLS checks signatures itself.

- **Session keys.** Mbed TLS 4 does not give a connection's keys back. `tls.cc` derives them again in its key export
  callback, so Toit still takes the connection over after the handshake, and Mbed TLS's buffers are freed.
- **Closing.** TLS half-closes before it closes, which LTE and Zephyr's TCP refuse. The error skipped the real close and
  leaked the socket; `Session.close` now ignores it. A program's own `out.close` still throws (stage 3).
- **Empty writes.** The modem answers a zero-byte send with EINVAL; `tcp_zephyr.cc` no longer passes one on.
- **Dates were not checked** in this stage, as on Toit's ESP32 build. David, 2026-12-26: enough for the port to count as
  done. The check came with #80, next addendum.
- One handshake at a time (`CONFIG_TOIT_TLS_HANDSHAKES`); the others wait.

**Measured** on the Thingy:91, `tests/board/tls_get.toit` with `tls_memory.c`, one boot, log `i79-tls-thingy91-20261226.log`:

- PASS. 20 of 20 GETs of example.com, half against an EC root and half against an RSA root, then 474 KB from github.com.
  No root, a wrong root and a wrong name are each refused with the right error.
- A handshake takes 5.4 to 5.9 s; elliptic curves run in plain C, the CryptoCell is not used.
- C heap: about 33 KB before, 83 KB at the peak, of 105 KB. The peak did not grow after the fourth connection.
- The TLS thread had 2288 B of its 5120 B stack left.
- Seen once: the first connection after a boot failed with "Socket is already connected". Explained since (#81): a slow DNS
  answer makes Toit connect its UDP socket a second time, which the modem refuses.
- QEMU, now always with TLS: 390 of 437 (`tests/qemu/results-20261226.txt`), 6 more than `…20261128a`, none lost. Of the
  outside-network tests that fail there, `tls2-test` and `tls-ubuntu-test` pass without the loopback driver. The two
  `tls-global-cert` tests stop at a check for an error's text: the port gives the code instead, as the ESP32 build does.
- The C6 and nRF52840 builds compile with the fork change, not run.

## Addendum 2026-12-26 — certificate dates, with the clock set over LTE (#80)

- **The clock** is set from the modem (`AT+CCLK?`) when the link comes up, before `net.open` returns: `clock_set` in
  `lte_link.c`. The modem gives UTC, and keeps the time while the radio is off. A network that sends no time costs
  `CLOCK_WAIT_MS` at each open, and the link comes up without a clock.
- **TLS checks dates** with `CONFIG_MBEDTLS_HAVE_TIME_DATE`: on by default over LTE, off elsewhere until a board has a time
  source (NTP).
- **While the clock is not set, TLS refuses** with "clock not set" (David, 2026-12-26), wherever it would check a certificate.
  Not set means before `CLOCK_SET_AFTER` in `tls.cc`. `--skip-certificate-validation` still connects.
- **`set-real-time-clock` works on Zephyr now.** It did nothing and gave no error; it was compiled for FreeRTOS only.
- **Limits:** the time from LTE is not authenticated (accepted by David). Resuming a saved session checks no certificate,
  so no date either. A network that sends no time is not tested. A link that stays up does not set the clock again. Revocation is not checked.

**Measured** on the Thingy:91, `tests/board/tls_dates.toit`, one boot, log `i80-dates-thingy91-20261226.log`: PASS. The time came
100 ms after registration and agreed with the PC's to the second. An expired certificate is refused as EXPIRED and nothing
else; the same server is accepted without validation; an unset clock is refused; a new `net.open` sets it again.

`tls_get.toit`: first 23 of 24 steps, twice, stopped by the DNS fault below; PASS with that fixed, log
`i81-dns-thingy91-20261226.log`. The heap's peak is about 87 KB (83 KB before).

**DNS over LTE (#81):** when a server was slow, Toit's DNS client connected the same UDP socket to the next one. POSIX allows
that, the modem refuses it, and the lookup failed. The client now opens a new socket for the next server; with only one
server it keeps the socket, so a late answer still counts. Shown by `tests/qemu/dns-retry-test.toit` (failed before) and on
the board by `tests/board/lte_dns.toit`: a silent first server costs 1.3 s. QEMU: `tests/qemu/results-20261226b.txt`, none lost.
