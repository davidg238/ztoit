# ztoit's Toit fork and upstream Toit: where they differ

Started 2026-11-26. Fork: toit `wip-plan2-fix-a` (pushed as `zephyr-port`), based on upstream `master` of
2026-10-31 (`315ea422`). Upstream has its own Zephyr port open as toitlang/toit #3322–#3333; compared here at
`bdc3e3fe` (the base of #3397).

## Decision

- **ztoit maintains its own fork.** Fixes to the VM, compiler and core libraries come across from upstream
  `master` by `git cherry-pick -x`; the Zephyr layer is ztoit's own.
- **Hardware comes from Zephyr's devicetree and drivers**, not from drivers rewritten in Toit (zephyr-port.md,
  addendum 2026-11-14 "peripherals come from Zephyr"). That is the main reason the two ports differ in shape.
- **Several SoC families, one port.** nRF first, ESP32-C6 second; the WROOM-32 is kept while it costs little.
- **Name collisions with upstream's port are not worked on** until that port is on upstream `master`. Cost: if
  it lands, the module name `zephyr` must be settled (see "Collisions") before the next pick that touches it.

## Side by side

| Seam | Upstream port | ztoit fork | Why ztoit differs |
|---|---|---|---|
| Targets | nRF5340 (the flash backend asserts it) | nRF52840, nRF54L15, ESP32-C6, ESP32; RAM registry where no flash driver | several SoCs is a goal |
| Build | Zephyr app inside the Toit repo (`toolchains/zephyr`), newlib | Zephyr module + app in ztoit, picolibc | one board package per hardware revision lives in ztoit |
| Platform macros | `TOIT_ZEPHYR` plus a new `TOIT_EMBEDDED` | `TOIT_ZEPHYR` from `__ZEPHYR__`; `TOIT_FREERTOS` reused as "embedded" | fewer edits to shared files |
| Current thread | `k_thread_custom_data` | from `k_current_get()` (`Thread::current` in `os_zephyr.cc`) | Espressif's WiFi adapter owns the custom-data slot |
| Thread stacks | `k_thread_stack_alloc` (`CONFIG_DYNAMIC_THREAD`) | `aligned_alloc` at `Z_KERNEL_STACK_OBJ_ALIGN` | no second kernel heap; valid while `CONFIG_USERSPACE` is off |
| Toit heap pages | `memalign` from the libc heap; GC range = all SRAM | static arena with a page map; GC range = the arena | GC metadata sized to the arena; the arena can sit in the ESP32's second DRAM bank |
| Real time | software offset over uptime | `sys_clock_settime` | |
| Flash registry writes | word at a time, never reprograms a written word, journaled page rewrite, recovery at boot | `flash_write`; erase only dirty pages; cache flush on Espressif | see "Reviewed" |
| Event sources | timer + one Zephyr source | timer, keys, sockets or the BLE-UDP relay | |
| Peripherals | Toit's `gpio`, `uart`, `i2c`, `spi`, `adc`, `pwm`, watchdog, reset reasons, BLE | one `zephyr` module over devicetree devices: sensors, LEDs, keys, mic, LC3, UART RX, speech, observe | the decision above |
| Networking | none | TCP, UDP, WiFi, Thread, UDP over BLE | |
| Mbed TLS | Toit's own copy; threading, time and entropy hooks in `os_zephyr.cc` | Zephyr's module | |
| Deployment | firmware envelopes, deploy over the debug probe | agent over CoAP (nodus-toit design), faber | |

2026-11-27: Toit's `gpio`, `i2c`, `uart` and `spi` are being added beside the device module, on pins fixed by
devicetree (zephyr-port.md, addendum 2026-11-27, #62).

## Collisions

Same path, different content: `src/os_zephyr.cc`, `src/flash_registry_zephyr.cc`, `src/vm_zephyr.cc`,
`src/compiler/propagation/type_primitive_zephyr.cc`, `system/extensions/zephyr/boot.toit`. Same name, different
meaning: `TOIT_ZEPHYR` (and the `mutex.h` branches), `MODULE_ZEPHYR` in `primitive.h`, and `import zephyr`
(upstream `lib/zephyr/zephyr.toit` holds reset reasons; ztoit's `lib/zephyr.toit` is the device API every app
imports). The file collisions resolve as "keep ours". The module name is the one with a cost: a rename touches
the primitive module, the library and one import line per app.

**2026-11-27: renamed.** ztoit's module and library are now `ztoit` (`MODULE_ZTOIT`, `lib/ztoit.toit`, `import ztoit`),
so `MODULE_ZEPHYR` and `import zephyr` no longer collide. The file collisions and `TOIT_ZEPHYR` remain. Text above
this line, and older design docs, say `zephyr` for the same module.

## Reviewed 2026-11-26

**Flash writes on nRF: sound as built.** Upstream's journal exists because Nordic's NVMC limits how often a word
may be programmed between erases, and a rewrite in place would exceed it. In the fork no word is programmed
twice:
- A program install erases its pages, writes the body past the header, then writes the header once
  (`write_image_chunk`, `FlashAllocation::commit`). `allocate` and `write_non_header_pages` follow the same order.
- The only rewrite-in-place path is `region_write`, and the Zephyr system program installs no storage service
  (`system/extensions/zephyr/boot.toit`), so no app can reach it.
- Zephyr's `soc_flash_nrf` driver refuses a write that is not word-aligned unless
  `CONFIG_SOC_FLASH_NRF_EMULATE_ONE_BYTE_WRITE_ACCESS` is set, and ztoit does not set it: a misaligned write is
  an error, not a second programming of a word.
- Condition: before flash regions (`storage.Region`) are offered on an NVMC part, `write_chunk` needs upstream's
  guard or an equivalent. The nRF54L15's RRAM has no such limit.

**Thread lookup: sound as built, with one sharp edge.** `Thread::current` is called only by `Locker`
(`mutex.cc`). Every `Locker` in the Zephyr sources runs on a thread Toit spawned or on the system thread; the
callbacks that run on Zephyr's threads (input, L2CAP receive, net_mgmt, the UART ISR) use atomics, `k_mutex` and
semaphores. The reason for not using custom data still holds on Zephyr 4.5 (`esp_adapter.c` uses it). The edge:
a `Locker` taken on a thread Toit did not spawn would read a `ThreadData` that is not there instead of failing
cleanly. Upstream's custom-data lookup fails with a FATAL in that case.

## Tests

2026-11-26: the Toit test suite did not run on the port. Since 2026-12-26 it does, under QEMU: the count and
what does not pass are in [`docs/tests.md`](../tests.md) (#61). The Toit host suite also runs on the fork
(`ninja -C build/host check_slow`): it covers the VM, compiler and libraries the fork shares with upstream, and
none of the Zephyr layer.

## Picks from upstream

Branch `upstream-picks-20261126` at `9aedce8b` (worktree `~/workspaceToit/toit-v2.0.0-picks`), 2026-11-26: 32
upstream commits picked with `-x` in upstream order, plus one fork commit. Merged into `wip-plan2-fix-a`
as `6cd05d94` the same day.

| Upstream PR | What | Note for the port |
|---|---|---|
| #3318 | bounds and type checks in primitives and fast paths | edits files the fork also edits; applied clean |
| #3342 | length of the wide non-local return bytecode | length table only; bytecode and image formats unchanged |
| #3289 | EC618 peripherals, shared watchdog module | taken because #3348 does not apply without it; adds modules `one_wire` and `watchdog` before `zephyr`; also types integer literals independently of the host's word size |
| #3350 | lost wakeup when cancelling a task that is processing messages | |
| #3341, #3348 | type propagator: non-local branches, precise primitive types | system image 4.2 KB smaller; the fork's rules ported in `2bc0e9f2` |
| #3346, #3349, #3352, #3394 | tests, LSP rename, test wrapper | host only |
| #3361, #3375, #3382 | smi arithmetic: MIN / -1, subtraction overflow, wrapping without undefined behaviour | |
| #3372–#3374, #3376–#3379, #3381, #3383–#3393 | message, encoder, TISON, UTF-8 and finalizer hardening | #3384 and #3387 concern 32-bit targets with a 64-bit host |

Skipped: #3319, #3343, #3351, #3369 (ESP-IDF BLE, CI, ethernet).

Evidence: the host suite fails the same 3 tests on the picks as on `ba2fef2d` (socat and valgrind not installed,
one multicast timeout) and passes the 59 tests the picks add. An nRF52840 Thread build and a C6 Thread + agent
build compile with no new warnings; flash is 2.7 KB and 4.0 KB smaller than the same builds from `ba2fef2d`.

Consequences of merging:
- **The `zephyr` module's number moves**, because `M(zephyr)` stays last in `primitive.h` and two modules now sit
  before it. An image compiled by the older SDK calls the wrong primitives on the newer VM: every image is
  rebuilt, installed apps included, and `tools/fork-sdk.sh` is rerun. This recurs whenever upstream adds a module.
- **The stock v2.0.0 binary in the SDK keeps the old length** for the wide non-local return. Only
  `tools/snapshot.toit` reads that table (decoding and disassembly), not image conversion.
- **An image from the older SDK still installs.** On the bench porta's goal re-installed an app compiled before
  the merge and it ran, because it calls no `zephyr` primitive. Nothing refuses such an image at install.

Bench, C6 on Thread with the agent, merged fork: boot, both images installed, Thread attach, echo, pull and
push, then a fetch, verify, reboot and install of an app from porta, which ran. The host suite on the merge
commit fails the same 3 tests.

## Addendum 2026-12-27: upstream's port is on `master` (#84)

Upstream's Zephyr port landed on 2026-12-08 (toitlang/toit #3323–#3328, nRF5340). Compared here at upstream
`da28ef29` (2026-12-27) against the fork's `zephyr-port` at `87c241be`. The table under "Side by side" still
holds except where this addendum says otherwise.

**Sizes.** Upstream is 140 commits past v2.0.0; the fork is 90, of which 32 are picks. The fork's own commits
touch 26 shared files (`git log v2.0.0..zephyr-port --invert-grep --grep='cherry picked from'`); everything
else they add is Zephyr-only. A trial merge of upstream `master` into `zephyr-port`
(`git merge-tree --write-tree`) gives 30 conflicts: 14 in content, 16 files that both sides added.

**Decision: no rebase, no merge.** The 16 files are two designs of the same seam, so a merge is a choice per
file followed by a re-test of every board. The fork stays as decided above. The condition in the fourth
decision ("until that port is on upstream `master`") is now met: the remaining collisions are the file names
and `TOIT_ZEPHYR`, and they cost nothing while nothing is merged. Open for David: pick the 108 upstream
commits the fork lacks, as on 2026-11-26, or leave them.

**Picks measured, later that day** (upstream `887c5993`, a trial worktree, discarded). Most of the commits the fork
lacks pick cleanly onto `zephyr-port`. Those that conflict are upstream's port and its groundwork, commits that
touch only that port's files, and four in shared code. Not measured: whether the result builds or passes a test.
The figures and the commit numbers are on #77. Picks are made when a fix the work needs lands upstream.

### What changed upstream since 2026-11-26

| Seam | Upstream at `da28ef29` |
|---|---|
| C library | picolibc (`toolchains/zephyr/prj.conf`), no longer newlib |
| Zephyr | Toitware's fork of v4.4.1, fetched by `tools/zephyr/setup.sh` |
| Foreign threads | `Thread::current_or_null` and `Thread::set_current` (#3450, 2026-12-24): the C API may be called from a thread the VM did not create |
| Storage | a storage service over the registry (`system/extensions/zephyr/storage.toit`) |
| Fatal errors | `k_sys_fatal_error_handler` reboots (`CONFIG_TOIT_REBOOT_ON_FATAL_ERROR`); a VM error exit reboots after 1 s |
| Sleep | `power-off` with a wake pin, `sleep-and-restart`, reset reasons (`lib/zephyr/zephyr.toit`) |
| Deployment | firmware envelope, the app images as a replaceable extension at the end of flash |
| Not landed | BLE (#3329–#3331 are a separate stack); no sockets, no radio link, no install over the air |

### What each port has that the other lacks

| Only in ztoit | Only upstream |
|---|---|
| TCP and UDP over Zephyr sockets; Thread, WiFi, LTE, UDP over BLE | `spi`, `adc`, `pwm` |
| TLS on Zephyr's Mbed TLS 4, certificate dates over LTE | watchdog (ztoit: #63), reset reasons, power-off and timed sleep |
| nRF52840, nRF54L15, nRF9160, ESP32-C6, ESP32, RP2350B, QEMU | storage service; the journaled NVMC write (ztoit: #60) |
| Signed installs over the air (the agent) | firmware envelopes; reboot on a fatal error |
| Toit's test suite under QEMU (`docs/tests.md`) | a clean failure, and a way in, for a thread the VM did not spawn (ztoit: #59) |
| Devices from devicetree: sensors, keys, microphone, LC3 | run-time pin routing on Nordic parts; UART on the async API |

Shared since 2026-11-27: `gpio_zephyr.cc`, `pins_zephyr.*`, `event_sources/zephyr.*` and `zephyr_error`, taken
from upstream's port. Two of those files are identical today; `gpio_zephyr.cc` differs where the fork
remembers a pin's flags (Espressif's driver has no `gpio_pin_get_config`).

### Lessons ztoit paid for, against upstream's port

Each is recorded where the last column says. "Would meet it" is read from upstream's source, not run.
The lessons themselves, with symptom, cause and fix and without the comparison, are in
[`docs/lessons.md`](../lessons.md).

| Lesson | Where it bit | Upstream's port today | Record |
|---|---|---|---|
| The current `Thread` cannot live in `k_thread_custom_data`: Espressif's WiFi adapter owns that one slot. `__thread` was one shared global on the ESP32 under Zephyr 4.2 | WROOM-32 with WiFi | uses the slot (`current_thread` in `os_zephyr.cc`, with a comment that foreign threads must not use it): would meet it on the first Espressif WiFi build | "Side by side" above |
| Toit's pages need their own arena with a page map: a general heap puts a header before each block, so page-aligned blocks are never adjacent (a 48 KB arena gave 5 pages of 12) | WROOM-32 | `memalign` from the libc heap, GC range all of SRAM: works with 512 KB, wasteful below that | zephyr-port.md, `allocate_pages` |
| A primitive allocates its result before it consumes input: an allocation failure reruns the primitive after a GC, and a datagram already read is gone | C6 and dongle soaks, UDP echoes lost | no sockets yet; the rule applies to any read primitive | #18 |
| A level-triggered `zsock_poll` reports an errored fd for ever: disarm on error, close only on the poll thread | Thingy:91, 59 % CPU after a link loss | no sockets yet | #76 |
| Poll, fd and eventfd limits are sized before the network starts; Zephyr's defaults are 3 and 4 | two networked containers, `ENOMEM` | no sockets yet | #47 |
| Link up is only a start: wait for the role and the address (Thread), or the lease (WiFi), before `net.open` returns | C6, first exchange after boot failed | no links yet | #32, #21 |
| OpenThread shares Mbed TLS's heap with the VM: at 512 B the first attach after the VM starts derives garbage keys, silently unless `CONFIG_ASSERT` | C6 from erased settings | own Mbed TLS copy; open question when Thread arrives | 2026-11-15-thread-first-attach.md, #20 |
| OpenThread: init, set the link mode, then run; `openthread_run` does not always bring the interface up | C6, sockets `ENETDOWN` | no Thread | #4, #10 |
| A memory-mapped registry behind a flash cache reads stale after a write: flush or invalidate the mapping | WROOM-32 and C6, 32 of 32 pages | nRF5340 only (asserted); would meet it on Espressif | zephyr-port.md 2026-11-17, #33 |
| The program image must be `const` in flash: as RAM `.data` it starved the heap that thread stacks come from | nRF52840 dongle stalled | met: images are assembled into a flash section | zephyr-port.md |
| Blocking bus work on the VM thread stops every Toit task | C6, dead I2C bus, 56 s | met: a worker thread per bus (ztoit: #71) | #71 |
| A USB CDC console drops output until the host opens it, and a fatal prints nothing | nRF52840 dongle | UART console; would meet it on a USB-only board | `wait_for_console`, `fatal_dump.c` |
| `crypto.random` fell back to `std::random_device` and repeated | first crypto use | met: `EntropyMixer` over the entropy device | `primitive_crypto_random.cc` |
| TLS date checks need the clock set before the link is reported up, and `set-real-time-clock` must reach it | Thingy:91 | has a settable software clock; no time source yet | #80 |
| Radio and Bluetooth work queues overflow Zephyr's default stacks | dongle, XIAO | not reached | #47, #51 |
| Zephyr sizes the TCP send window from the TX buffer pool: a 1000 B write sent 117 B | Thread | no sockets yet | #4 |
| nRF52840 802.15.4 panics when the HF crystal is already running (USB): needs a patched Zephyr | dongle, 6 of 6 boots | not this SoC | #23, #26 |
| ESP32: `fflush` binds to ROM newlib and faults on a picolibc `FILE` | WROOM-32, every print | not this SoC; would meet it | `esp32_fflush.c` |

### Where ztoit is the weaker of the two

Found by reading both; none is fixed here.

- **A thread Toit did not spawn** (#59): `Thread::current` computes `CONTAINER_OF` on a `k_thread` that is not
  inside a `ThreadData` and reads whatever is there. Upstream fails cleanly and, since #3450, lets such a thread in.
- **NVMC writes** (#60): sound only because no storage service is installed ("Reviewed 2026-11-26"). Upstream's
  journal removes the condition.
- **No watchdog and no reboot on a fatal error** (#63): `fatal_dump.c` reports at the next boot but is off by
  default (`-DFATAL_DUMP=ON`).
- **`OS::getenv`, `setenv` and `unsetenv` are `UNIMPLEMENTED()`** in the fork's `os_zephyr.cc`, which aborts;
  upstream answers null and false.
- **`SystemImage.stop-all` and `delete` are `unreachable`** in `boot.toit`; upstream throws a message.
- **Spawned threads are created without `K_FP_REGS`** (`Thread::spawn`); upstream passes it. Read, not run: the
  two ztoit boards with `CONFIG_FPU` are Cortex-M, where the kernel marks a thread at its first FP instruction,
  so the flag would matter first on an FPU part of another architecture.
