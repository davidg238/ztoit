// The link dropped under an open, idle socket (ztoit#76): the VM must keep its CPU
// time, a read must throw, and a new net.open must work. Closing the network while
// keeping the socket turns the radio off, which the modem reports as lost signal is.
import net
import net.udp

import .lte-echo as lte-echo
import .lte-echo-server

MEASURE-MS ::= 3_000
MIN-PERCENT ::= 90  // Of the CPU time left to the program, after against before.

main:
  network := net.open
  socket := network.udp-open
  socket.connect (net.SocketAddress (net.IpAddress.parse SERVER) PORT)
  echoed := (lte-echo.echo socket 1 1 32) != null
  read-error socket --ms=1_000  // Leaves the socket armed for reading.
  before := work
  network.close
  sleep --ms=5_000
  after := work
  percent := after * 100 / before
  print "LTE-DROP work $before before, $after after: $percent %"
  error := read-error socket --ms=10_000
  print "LTE-DROP read: $error"
  socket.close
  again := lte-echo.run "LTE-DROP-ECHO" --count=10
  pass := echoed and percent >= MIN-PERCENT and error and error != DEADLINE-EXCEEDED-ERROR and again
  print "LTE-DROP $(pass ? "PASS" : "FAIL")"

read-error socket/udp.Socket --ms/int -> any:
  return catch: with-timeout --ms=ms: socket.read

/** Loop turns in $MEASURE-MS. */
work -> int:
  end := Time.monotonic-us + MEASURE-MS * 1_000
  count := 0
  while Time.monotonic-us < end: count++
  return count
