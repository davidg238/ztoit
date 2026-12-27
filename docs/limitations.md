# Limitations

What ztoit does not do, or does badly, taken from the open [issues](https://github.com/davidg238/ztoit/issues) on
2026-12-27, the code review of that day included (#85 to #89). One line each; the issue has the measurement and the record. An issue is a photograph of the code on the
day it was filed, so read the issue before relying on a line here. What works is in the [README](../README.md).

## Not built

- Toit's standard `spi`, `adc` and `pwm` libraries; `gpio`, `i2c` and `uart` work on some boards only (#62,
  [boards.md](boards.md)).
- Installs over the air on the nRF52840 dongle and the Thingy:91. Uninstalling over the air. Updating the firmware
  itself over the air.
- A watchdog: a wedged node does not reboot (#63).
- Toit's `storage` service (#60).
- Containers with assets: the install drops the image's metadata bits (#16).
- RSA and EC primitives: they answer UNIMPLEMENTED under Mbed TLS 4 (#70).
- Battery power on the Thingy:91: its power-management chip is left out of the build (#74, #75).
- A camera (#37): the trial app is no longer in the tree, see the issue.
- The compiler is a fork of Toit v2.0.0's; stock Toit tools do not produce images this VM takes.

## Networking

- One link and one address family per build ([boards.md](boards.md), "Links").
- LTE is IPv4 only (#82), with no TCP half-close and no socket addresses. Registered with no address, it may not
  ask again (#89, read from the code).
- WiFi has shown UDP only. Bluetooth LE carries UDP only, through a bonded phone, and holds the fast connection
  interval all the time (#46).
- TLS 1.2 has run over LTE only, and refuses while the clock is not set (#80).
- Sockets: no TCP half-close anywhere, `tcp get_option` and `udp set_option` are unimplemented, `listen` takes
  literal addresses only (#69).
- A Thread node is always a sleepy end device: about 29 kbit/s down on one hop (#53).
- After a Thread attach the first echoes can time out for about 30 s (#18), and the address can read `::` (#21).
- nRF52840 dongle soaks: a few echoes lost in hours (#50, #9, #27), and two stops that are not diagnosed (#8, #12).

## Memory and runtime

- The Toit heap is 80 KB or more on most boards and its size is a build setting; on the WROOM-32 it cannot grow, and
  100 sleeping tasks do not fit (#3, [boards.md](boards.md), "Memory").
- A dead I2C bus blocks every Toit task for the driver's timeout on each transfer (#71).
- `uart` `flush` returns while the driver's own FIFO still holds bytes (#72).
- The microphone gives a program about 200 ms of slack before the driver stops itself (#45).
- ESP32 I2S output on Zephyr 4.5.0 drops every other block, a fault in Zephyr's driver (#73).

## Installs and the agent

- No check that an image was compiled by the SDK the firmware was built from (#58). The build has the same gap: after
  a fork commit an incremental build keeps the old images.
- Rebuilding the firmware's Toit images gives them new ids, and the boot rule then erases the installed programs.
- A built-in image that a newer firmware no longer carries stays installed and runs (#65).
- On the C6, replacing a program once left the old one running beside the new one (#40). A refused install after
  the erase leaves a record that names an erased program, and one flash error counts as a refusal (#39, read from
  the code). A reset during the boot install can install a second copy (#40, read from the code).
- Two goals that are both refused evict each other: staging is erased and pulled again at every check-in (#85, read
  from the code).
- The signature covers the image's hash only, over plain CoAP: an image signed earlier can be offered again, as an
  older version or under another name (#87).
- A failed settings write is not noticed (#86). After 24.8 days up, a fetch loses its grace time when the program
  closes the network (#88).
- A push lost before a later one is acknowledged is never stored (#55).
- A console backlog drains slower than a chatty node prints; the rest is reported as lost lines (#64).
- A slow check-in at link-down holds the VM thread, so UART input can overflow (#56, not observed).

## Building

- Thread builds need `EXTRA_CONF_FILE` by hand; without it the build links and every `net.open` throws (#22).
- A container file whose name is not a C identifier, such as `my-app.toit`, breaks the build (#14, #44).
- A missing Kconfig compiles a `zephyr` or `crypto` feature out silently; the first sign is a runtime error (#43).
- With no containers the system waits forever (#17).
- nRF boards need a patch to Zephyr, not yet reported upstream (#23, #26). Halting a running nRF with a debugger
  faults it (#23).
- ESP32 Thread builds assert with `CONFIG_ASSERT` (#5).
- The RP2350B has not been rebuilt on Zephyr 4.5 (#49). The agent's host tests still need the Zephyr 4.2 tree (#48).

## Tests

- Toit's suite runs under QEMU only, not on a board (#61); what does not pass, and why:
  [tests.md](tests.md). One failure is picolibc's limit on the digits of a double (#66).

Not listed: tracking issues, refactors, and open questions that change nothing for a user (#2, #4, #10, #11, #15, #20, #33,
#57, #59, #77, #83, #84).
