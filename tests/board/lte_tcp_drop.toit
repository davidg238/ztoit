// The link dropped under an open, idle TCP connection (ztoit#78), as lte_drop.toit does
// for UDP: the VM must keep its CPU time, a read must throw, and a new net.open must work.
import net
import net.tcp

import .lte-drop as lte-drop
import .lte-echo-server
import .lte-tcp as lte-tcp

main:
  network := net.open
  socket := network.tcp-connect SERVER PORT
  lte-tcp.echo socket 32
  read-error socket --ms=1_000  // Leaves the socket armed for reading.
  before := lte-drop.work
  network.close
  sleep --ms=5_000
  after := lte-drop.work
  percent := after * 100 / before
  print "LTE-TCP-DROP work $before before, $after after: $percent %"
  error := read-error socket --ms=10_000
  print "LTE-TCP-DROP read: $error"
  socket.close
  again := lte-tcp.run "LTE-TCP-DROP-ECHO" --rounds=10
  pass := percent >= lte-drop.MIN-PERCENT and error and error != DEADLINE-EXCEEDED-ERROR and again
  print "LTE-TCP-DROP $(pass ? "PASS" : "FAIL")"

read-error socket/tcp.Socket --ms/int -> any:
  return catch: with-timeout --ms=ms: socket.in.read
