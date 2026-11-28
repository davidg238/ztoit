// Toit's standard uart library on a real board (ztoit#62): the ESP32-C6
// devkit's uart1 with TX GPIO2 jumpered to RX GPIO11 (the silk labels sit one
// pin off), routed by tests/board/uart_loop.overlay. Echo at two baud rates,
// more than the 256-byte transmit ring, a flush, and an overfilled receive
// ring whose drop count is read with the port open. Prints "UART-LOOP PASS"
// at the end; a failed expectation throws.
import gpio
import uart
import expect show *

TX ::= 2
RX ::= 11
RX-SIZE ::= 768  // The receive ring (lib/uart.toit's sizes).

main:
  print "UART-LOOP start"
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=RX --rx=TX --baud-rate=115200)
  expect-equals "INVALID_ARGUMENT" (catch: uart.Port --tx=6 --rx=7 --baud-rate=115200)
  port := uart.Port --tx=TX --rx=RX --baud-rate=9600
  expect-equals "ALREADY_IN_USE" (catch: uart.Port "uart1" --baud-rate=9600)
  expect-equals "ALREADY_IN_USE" (catch: gpio.Pin TX --allow-restricted --input)
  echo port "9600"
  port.baud-rate = 115200
  expect-equals 115200 port.baud-rate
  echo port "115200"
  long := ByteArray 600: it & 0xff
  port.out.write long
  expect-equals long (read-exactly port long.size)
  print "600 bytes ok"
  expect-equals 0 port.errors
  // Overfill: nothing reads while the ring fills. flush returns when the
  // transmit ring is empty; the UART's own FIFO may still be shifting.
  data := ByteArray RX-SIZE + 100: it & 0xff
  port.out.write data --flush
  sleep --ms=100
  print "errors after overfill: $port.errors"
  expect-equals 100 port.errors
  expect-equals data[..RX-SIZE] (read-exactly port RX-SIZE)
  expect-equals 100 port.errors
  print "overfill ok"
  port.close
  // By label: the child's controller, both its pins.
  3.repeat:
    port = uart.Port "uart1" --baud-rate=115200
    port.out.write #[it, 0x55, 0xaa]
    expect-equals #[it, 0x55, 0xaa] (read-exactly port 3)
    port.close
  print "reopen ok"
  print "UART-LOOP PASS"

echo port/uart.Port label/string:
  port.out.write "ztoit"
  expect-equals "ztoit".to-byte-array (read-exactly port 5)
  print "echo $label ok"

// Reads until $n bytes have come, or fails after 2 s.
read-exactly port/uart.Port n/int -> ByteArray:
  result := #[]
  with-timeout --ms=2000:
    while result.size < n:
      result += port.in.read
  return result
