# Lessons from bringing Toit up on Zephyr

What went wrong on real boards while the Toit VM was brought up on Zephyr, why, and what ztoit does about it.
Written for anyone porting Toit, or another VM, to Zephyr: most of these do not show on the first board and
appear on the second SoC, the first radio or the first soak.

Each entry gives the symptom as it was seen, the cause, and where the fix is. "Fork" is the Toit fork's
[`zephyr-port`](https://github.com/davidg238/toit/tree/zephyr-port) branch; other paths are in this repository.
An entry marked **open** is not fixed. The full records are in the issues and in
[design/zephyr-port.md](design/zephyr-port.md).

Boot order that works (`run` in [`zephyr/src/main.cc`](../zephyr/src/main.cc)): wait for the console,
`FlashRegistry::set_up`, `OS::set_up`, `ObjectMemory::set_up`, install the images, then the VM and its event
sources. No link is started at boot: the network comes up at the first `net.open`.

## Any Zephyr port of Toit

### Threads and memory

**The current `Thread` cannot live in `k_thread_custom_data`, nor in `__thread`.**
- Seen: ESP32 WROOM-32, as soon as WiFi was in the build.
- Cause: Zephyr has one custom-data slot per thread, and Espressif's WiFi adapter keeps a semaphore in it, set
  on `main` during WiFi init. `__thread` on the ESP32 under Zephyr 4.2 was one global shared by all threads.
- Fix: find the `Thread` from `k_current_get()`. A spawned thread's `k_thread` sits inside its `ThreadData`;
  the one thread Toit did not spawn is recorded (`system_tid_`). Fork, `src/os_zephyr.cc`, `Thread::current`.
- **Open** (#59): a thread Toit did not spawn that takes a Toit lock reads memory that is not a `ThreadData`.
  Callbacks on Zephyr's threads (input, net_mgmt, L2CAP, UART interrupts) must use atomics, `k_mutex` and
  semaphores only, and hand over to an event-source thread.

**Toit's heap pages need their own arena and a page map.**
- Seen: WROOM-32. A 48 KB arena gave 5 pages of 12; "out of memory in stack grow" by the third cycle.
- Cause: `sys_heap` keeps a header before each block, so two page-aligned blocks are never adjacent and half
  the arena is lost.
- Fix: a static, page-aligned arena with a first-fit page map, and the GC's range set to exactly the arena.
  Fork, `src/os_zephyr.cc`, `OS::allocate_pages`. The arena can then be placed, for example in the ESP32's
  second DRAM bank (`CONFIG_TOIT_HEAP_NOINIT`).

**Program images must be `const`, in flash.**
- Seen: nRF52840 dongle stalled after Thread attach.
- Cause: the embedded image was RAM `.data` (67 KB) and starved the C heap that thread stacks come from.
- Fix: `generate_inc_file_for_target` into a `const` array, [`zephyr/CMakeLists.txt`](../zephyr/CMakeLists.txt).

**Zephyr's default stacks are too small once a radio is on.**
- Seen: MPU fault in OpenThread's radio work queue about 5 s after boot (dongle), and during a fetch (XIAO
  nRF54L15); the Bluetooth long work queue overflowed on the first BLE link.
- Fix: `CONFIG_OPENTHREAD_RADIO_WORKQUEUE_STACK_SIZE` in [`prj_thread.conf`](../zephyr/prj_thread.conf),
  `CONFIG_BT_LONG_WQ_STACK_SIZE` in [`prj_ble.conf`](../zephyr/prj_ble.conf), `CONFIG_MAIN_STACK_SIZE` in
  [`prj.conf`](../zephyr/prj.conf). Put such a setting in the option's conf, not a board's: the first fix went
  into one board's file and the next board hit the same fault.

**Blocking bus work on the VM thread stops every Toit task.**
- Seen: ESP32-C6 with a dead I2C bus: `bus.scan` blocked the whole VM for 56 s.
- **Open** (#71): ztoit's I2C transfers run on the VM thread. A worker thread per bus avoids it.
- Related: a `gpio.Pin` handed to an I2C bus and then closed disconnected the pin that pinctrl had routed, and
  the controller was dead until reboot. ztoit's buses take pin numbers only.

### Flash

**A memory-mapped registry behind a flash cache reads stale after a write.**
- Seen: WROOM-32 and ESP32-C6: 2 of 3 installs failed their commit; 32 of 32 written pages read back erased.
- Cause: the HAL's write does not flush the cache for the `spi_flash_mmap` range of the registry.
- Fix: `FlashRegistry::flush` calls `cache_sync` on the ESP32 and `cache_hal_invalidate_addr` on the other
  Espressif parts. Fork, `src/flash_registry_zephyr.cc`. Why the HAL misses the range: **open** (#33).

**Write an allocation's header last.** Only a complete image is then valid, and a power cut repeats the
install. On Nordic parts with NVMC, a word may be programmed only a limited number of times between erases:
ztoit is safe only because nothing rewrites in place (**open**, #60, before flash regions are offered).

**A rebuilt firmware gives its built-in images new ids.** ztoit's boot rule then erases the registry and
reinstalls. That is its design, but it surprises: an app installed over the air is gone after a reflash and
has to come back from the gateway.

### The compiler and the VM

**The host compiler and the firmware must come from the same commit.**
- Seen: after two primitive modules were added before ztoit's, an image compiled earlier called the wrong
  primitives.
- Cause: the compiler turns a primitive into (module number, index) at compile time.
- Fix: [`tools/fork-sdk.sh`](../tools/fork-sdk.sh) builds the compiler from the fork and stamps its identity
  ([`tools/sdk-id.sh`](../tools/sdk-id.sh)); the firmware reports the same string. Nothing refuses an older
  image at install: **open** (#58).

**A primitive module left out of the build links, and fails at run time** with `PRIMITIVE_LOOKUP_FAILED`. A new
primitive also needs its rule in the type propagator, or the compiler does not link.

**A bare program cannot be the boot program.** `print` finds its service by a call to the system process, so
the boot image has to be a system program. Fork, `system/extensions/zephyr/boot.toit`.

**A primitive allocates its result before it consumes its input.**
- Seen: soaks on the C6 and the dongle lost UDP echoes although the reply had reached the socket.
- Cause: `recvfrom` ran first; the result's allocation failed; the VM collected garbage and reran the
  primitive, and the datagram was gone.
- Fix: peek, allocate, then consume. Fork, `src/resources/udp_zephyr.cc`. The same rule holds for TLS reads
  and any other read primitive.

### Sockets

**`zsock_poll` is level-triggered: an errored socket is reported for ever.**
- Seen: Thingy:91 after a link loss: the poll thread spun and took 59 % of the CPU.
- Fix: disarm every polled socket that reports an error; close sockets only on the poll thread, woken through
  an eventfd. Fork, `src/event_sources/zsock_zephyr.cc`.

**Size poll, file-descriptor and eventfd limits for the VM.** Zephyr's defaults allow 3 polled and 4 open.
- Seen: two networked containers aborted with `ENOMEM` from `zsock_poll`; on Zephyr 4.5 a CoAP client took the
  only eventfd and the event source aborted at boot.
- Fix: `CONFIG_ZVFS_POLL_MAX` and `CONFIG_ZVFS_OPEN_MAX` in each link's conf, a `static_assert` in
  `zsock_zephyr.cc`, and the eventfd count in [`modules/toit/Kconfig`](../modules/toit/Kconfig).

**Zephyr sizes the TCP send window from the TX buffer pool.**
- Seen: a 1000-byte write was accepted and 117 bytes arrived.
- Fix: `CONFIG_NET_BUF_TX_COUNT` in [`prj_thread.conf`](../zephyr/prj_thread.conf).

### Links

**"Link up" is only a start.** `net.open` must wait until the link can carry a packet.
- Seen: C6 on Thread: the first exchange after every boot failed; the address once read `::`.
- Cause: starting Thread returns before the node is a child and before its address exists. WiFi likewise
  returns before the DHCP lease.
- Fix: poll the role, or the lease, before `net.open` returns. Fork, `system/extensions/zephyr/network.toit`.
  The `::` address is **open** (#21), and echoes still drop in the first 30 s after an attach (#18).

**OpenThread: init, set the link mode, then run.**
- Seen: sockets failed `ENETDOWN`.
- Cause: `openthread_init` restores stored settings, so the mode and poll period are set after it and before
  `openthread_run`; that call does not always bring the interface up.
- Fix: `PRIMITIVE(thread_up)` in the fork's `src/resources/ztoit.cc`, with `CONFIG_OPENTHREAD_MANUAL_START`
  and `CONFIG_OPENTHREAD_SLAAC` (without the second there is no routable address).

**OpenThread shares Mbed TLS's heap with everything else.**
- Seen: C6 from erased settings: the first attach after the VM started sent about 140 frames, received 4, and
  the node stayed detached. An attach before the VM, or with a stored child, worked, which hid it for days.
- Cause: the key derivation allocates from Mbed TLS's heap, which was 512 bytes. It fails silently unless
  `CONFIG_ASSERT` is set, and the keys are garbage.
- Fix: `CONFIG_MBEDTLS_HEAP_SIZE` in [`prj_thread.conf`](../zephyr/prj_thread.conf). The value is not measured:
  **open** (#20). Record: [design/2026-11-15-thread-first-attach.md](design/2026-11-15-thread-first-attach.md).
- Two rules that came out of it: test an attach from erased OpenThread settings, and run once with
  `CONFIG_ASSERT=y` before bisecting a silent failure.

**Closing a link can cut work in flight.** An app's `close` dropped the link under the agent's check-in, 3 of
17 times. ztoit calls a hook, `ztoit_link_going_down`, before a link goes down.

### TLS and crypto

**TLS needs the clock set before the link is reported up.** Certificate dates are refused while the clock is
unset, and Toit's `set-real-time-clock` did nothing until `OS::set_real_time` reached `sys_clock_settime`.
Over LTE the clock comes from the network before `net.open` returns
([`modules/toit/lte/lte_link.c`](../modules/toit/lte/lte_link.c), `clock_set`); other links have no time
source yet (#80).

**`crypto.random` repeated itself.** It fell back to `std::random_device`. Fix: `sys_csrand_get`, fork,
`src/primitive_crypto_random.cc`. Boards with no secure source get a timer-based generator.

**Kconfig lines can be ignored without a word.** With OpenThread in the build, `CONFIG_PSA_WANT_*` lines in a
conf had no effect, because OpenThread's security config makes those symbols promptless, and the VM's bignum
went missing. Fix: `select` them from the module's Kconfig. A missing symbol can still compile a crypto
feature out silently: **open** (#43).

**Mbed TLS 4 (Zephyr 4.5).** Legacy headers moved to `private/`; Bluetooth turns on the P-256-M driver, which
drops bignum (`CONFIG_MBEDTLS_PSA_P256M_DRIVER_ENABLED=n` in
[`crypto_mbedtls4.conf`](../zephyr/crypto_mbedtls4.conf)); Toit's RSA and EC primitives are stubs: **open** (#70).

### Console and debugging

**A USB CDC console drops output until the host opens it.** Wait for DTR, but not for ever: on a wall
supply there is no host. `wait_for_console` in [`zephyr/src/main.cc`](../zephyr/src/main.cc).

**A fatal error on a USB console prints nothing and looks like a hang.** The default handler halts with
interrupts locked. [`zephyr/src/fatal_dump.c`](../zephyr/src/fatal_dump.c) (`-DFATAL_DUMP=ON`) reports it at the
next boot. `CONFIG_LOG_MODE_IMMEDIATE` stalls USB enumeration.

**Without `ZEPHYR_BASE`, CMake picks whichever Zephyr the PC has registered**, here Nordic's, and the build
fails far from the cause. [`zephyr/CMakeLists.txt`](../zephyr/CMakeLists.txt) refuses to configure without it.

## One SoC or board

| Part | Seen | Cause and fix |
|---|---|---|
| ESP32 | every `print` faulted | the ROM linker script binds `fflush` to ROM newlib, which faults on a picolibc `FILE`. [`esp32_fflush.c`](../zephyr/src/esp32_fflush.c), `--wrap=fflush` |
| ESP32 | "AP not found" after a reboot, until a hard reset | a CPU reset leaves the radio associated: `esp_wifi_stop` before `sys_reboot` |
| ESP32 | link overflow of the second DRAM bank | `.noinit` maps there and the Toit arena fills it; keep other `__noinit` data and static thread stacks out |
| ESP32 (Zephyr 4.5) | no `gpio_pin_get_config` | the GPIO resource remembers the flags it configured. Fork, `src/resources/gpio_zephyr.cc` |
| ESP32-C6 | UDP frames not sent on Thread | energy-detect CCA reports busy. **Open** (#18) |
| ESP32-C6 | assert builds stop | the 802.15.4 driver nests its critical section from the ISR. **Open** (#5) |
| ESP32-C6 | I2S drops every other block | the DMA "busy" bit. **Open** (#73) |
| ESP32-C6 DevKitC | I2C dead | the board's devicetree enables `spi2` on the `i2c0` pins: disabled in the overlay |
| nRF52840 with USB | 802.15.4 panics about 1.5 s after boot, 6 of 6 | the HF crystal is already running, and the clock-ready notification arrives inside the start call. [`patches/`](../patches/), applied by hand to Zephyr (#23, #26) |
| nRF52840 | kernel clock froze, later a usage fault | a debugger halted the running chip. Read memory without halting |
| nRF52840 dongle | lost track of which port is which | it enters DFU only from its RESET pin and re-enumerates: name ports by id, [`tools/nrf-flash.sh`](../tools/nrf-flash.sh) |
| nRF9160 | no network for 30 minutes, looks like no coverage | about seven resets without `AT+CFUN=0` trip the modem's reset-loop guard. Flash once; repeat tests in one boot |
| nRF9160 | sockets forgotten | a modem crash: the node reboots (`nrf_modem_fault_handler`) |
| nRF9160 | `no-delay` throws, a zero-byte send fails, a second `connect` on a UDP socket is refused | offloaded sockets differ from Zephyr's own. Fork, `src/resources/tcp_zephyr.cc`; DNS opens a new socket per server |
| Thingy:91 | 3.3 V rail and charger off after a power cycle | the PMIC's factory settings had hidden it; set at boot in `board.c`. Zephyr's ADP5360 driver would switch off the chip's own supply: **open** (#75) |
| XIAO nRF54L15 | sensor interrupt never seen | the input driver's 30 ms debounce swallowed a pulse of a few ms: `debounce-interval-ms` in the overlay |
