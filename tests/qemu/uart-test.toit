// Toit's standard uart library on the port (ztoit#62), under QEMU with
// zephyr/boards/qemu_riscv32.overlay: an emulated UART (`zephyr,uart-emul`)
// whose TX is looped back to its RX, which the overlay's ztoit,buses node
// gives pins 2 (tx) and 3 (rx), both in reserved-pins; its node label is
// uart_emul0. tests/qemu/uart-drain.c empties the emulator's TX FIFO.
// Written against `uart` (and `gpio` for the pins), then `ztoit.Uart`.
import gpio
import uart
import ztoit
import expect show *

TX ::= 2
RX ::= 3
LABEL ::= "uart_emul0"
RX-SIZE ::= 768        // The receive ring (lib/uart.toit's sizes).
RX-LARGE-SIZE ::= 4096 // With --large-buffers.

main:
  test-pins
  test-options
  test-echo
  test-flush
  test-overfill
  test-overfill-large
  test-label
  test-directions
  test-close-reopen
  test-ztoit-uart

open -> uart.Port:
  return uart.Port --tx=TX --rx=RX --baud-rate=115200

// Reads until $n bytes have come, or fails after 2 s.
read-exactly port/uart.Port n/int -> ByteArray:
  result := #[]
  with-timeout --ms=2000:
    while result.size < n:
      result += port.in.read
  return result

test-pins:
  // Only the pins the board gave the controller open it.
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=RX --rx=TX --baud-rate=9600)
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=TX --rx=4 --baud-rate=9600)
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=0 --baud-rate=9600)
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --rx=1 --baud-rate=9600)
  port := open
  try:
    // One open port per controller, by pins or by label.
    expect-equals "ALREADY_IN_USE" (catch: open)
    expect-equals "ALREADY_IN_USE" (catch: uart.Port --rx=RX --baud-rate=9600)
    expect-equals "ALREADY_IN_USE" (catch: uart.Port LABEL --baud-rate=9600)
    // The port holds its pins, also against --allow-restricted.
    expect-equals "ALREADY_IN_USE" (catch: gpio.Pin TX --allow-restricted --input)
    expect-equals "ALREADY_IN_USE" (catch: gpio.Pin RX --allow-restricted --input)
  finally:
    port.close
  // Without the flag a UART pin is restricted, as on a board.
  expect-equals "RESTRICTED_PIN" (catch: gpio.Pin TX --input)
  // Pins are numbers only: a gpio.Pin is refused, as in i2c.
  pin := gpio.Pin TX --allow-restricted --input
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=pin --rx=RX --baud-rate=9600)
  pin.close
  // The refused ports claimed nothing.
  open.close

test-options:
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=TX --rx=RX --rts=0 --baud-rate=9600)
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=TX --rx=RX --cts=1 --baud-rate=9600)
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=TX --rx=RX --invert-tx --baud-rate=9600)
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=TX --rx=RX --invert-rx --baud-rate=9600)
  expect-equals "INVALID_ARGUMENT"
      (catch: uart.Port --tx=TX --rx=RX --mode=uart.Port.MODE-IRDA --baud-rate=9600)
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=TX --rx=RX --data-bits=4 --baud-rate=9600)
  expect-equals "UNIMPLEMENTED" (catch: uart.Port.console)
  port := uart.Port --tx=TX --rx=RX --baud-rate=9600 --data-bits=7 --stop-bits=uart.Port.STOP-BITS-2 --parity=uart.Port.PARITY-EVEN
  try:
    expect-equals 9600 port.baud-rate
    port.baud-rate = 19200
    expect-equals 19200 port.baud-rate
    expect-equals "UNIMPLEMENTED" (catch: port.out.write #[1] --break-length=10)
  finally:
    port.close

test-echo:
  port := open
  try:
    port.out.write #[1, 2, 3]
    expect-equals #[1, 2, 3] (read-exactly port 3)
    // More than the 256-byte transmit ring in one write.
    data := ByteArray 600: it & 0xff
    port.out.write data
    expect-equals data (read-exactly port data.size)
    port.out.write "hello"
    expect-equals "hello".to-byte-array (read-exactly port 5)
    expect-equals 0 port.errors
  finally:
    port.close

test-flush:
  port := open
  try:
    data := ByteArray 300: it & 0xff
    port.out.write data --flush
    // Flushed: the bytes left the transmit ring, so they are back.
    sleep --ms=10
    expect-equals data (read-exactly port data.size)
    port.out.flush
    expect-equals 0 port.errors
  finally:
    port.close

// Bytes that find the receive ring full are dropped and counted; the count
// is readable with the port open and the ring's bytes are still there.
overfill port/uart.Port ring-size/int:
  extra := 100
  data := ByteArray ring-size + extra: it & 0xff
  port.out.write data --flush
  sleep --ms=50
  expect-equals extra port.errors
  expect-equals (data[..ring-size]) (read-exactly port ring-size)
  // Nothing more: the dropped bytes are gone.
  expect-equals DEADLINE-EXCEEDED-ERROR (catch: with-timeout --ms=100: port.in.read)
  expect-equals extra port.errors
  // Never reset: an echo after the overfill adds nothing.
  port.out.write #[7]
  expect-equals #[7] (read-exactly port 1)
  expect-equals extra port.errors

test-overfill:
  port := open
  try:
    overfill port RX-SIZE
  finally:
    port.close

test-overfill-large:
  port := uart.Port --tx=TX --rx=RX --baud-rate=115200 --large-buffers
  try:
    overfill port RX-LARGE-SIZE
  finally:
    port.close

test-label:
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port "uart_none" --baud-rate=9600)
  port := uart.Port LABEL --baud-rate=9600
  try:
    expect-equals 9600 port.baud-rate
    // Both pins the child names are the port's.
    expect-equals "ALREADY_IN_USE" (catch: gpio.Pin TX --allow-restricted --input)
    expect-equals "ALREADY_IN_USE" (catch: gpio.Pin RX --allow-restricted --input)
    port.out.write #[4, 5, 6]
    expect-equals #[4, 5, 6] (read-exactly port 3)
    // A device-path port is a HostPort, without control lines here.
    expect-equals "UNIMPLEMENTED" (catch: (port as uart.HostPort).read-control-flags)
  finally:
    port.close

// A pin not given is not claimed, and its direction is not started.
test-directions:
  rx-only := uart.Port --rx=RX --baud-rate=115200
  try:
    pin := gpio.Pin TX --allow-restricted --input
    pin.close
    expect-equals "INVALID_STATE" (catch: rx-only.out.write #[1])
    rx-only.out.flush  // Nothing to send.
  finally:
    rx-only.close
  tx-only := uart.Port --tx=TX --baud-rate=115200
  try:
    pin := gpio.Pin RX --allow-restricted --input
    pin.close
    tx-only.out.write #[1, 2, 3] --flush
  finally:
    tx-only.close
  // No receiver took them: they wait in the UART's FIFO for the next port,
  // as in a real UART's.
  port := open
  try:
    expect-equals #[1, 2, 3] (read-exactly port 3)
  finally:
    port.close

test-close-reopen:
  port := open
  port.close
  expect-equals "CLOSED" (catch: port.out.flush)
  expect-equals null port.in.read
  // Closed: the pins are free.
  pin := gpio.Pin TX --allow-restricted --input
  pin.close
  3.repeat:
    port = open
    port.out.write #[it]
    expect-equals #[it] (read-exactly port 1)
    port.close

// ztoit.Uart is uart.Port by label. It only receives, so the test sends
// through the port it wraps (port_, the loopback's other end).
test-ztoit-uart:
  u := ztoit.Uart LABEL --baud=9600
  expect-equals "ALREADY_IN_USE" (catch: ztoit.Uart LABEL --baud=9600)
  expect-equals 0 u.dropped
  u.port_.out.write #[1, 2, 3]
  expect-equals #[1, 2, 3] u.read
  data := ByteArray RX-SIZE + 10: it & 0xff
  u.port_.out.write data --flush
  sleep --ms=50
  expect-equals 10 u.dropped
  received := #[]
  while received.size < RX-SIZE: received += u.read
  expect-equals data[..RX-SIZE] received
  expect-equals 10 u.close
  expect-equals 10 u.dropped
  expect-equals 10 u.close
  expect-equals "ALREADY_CLOSED" (catch: u.read)
  // Closed: the UART opens again.
  u = ztoit.Uart LABEL --baud=9600
  expect-equals 0 u.close
