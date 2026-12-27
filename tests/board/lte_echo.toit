// UDP echo over the board's link (ztoit#76): 100 datagrams one by one, a 1200-byte
// one, then the link closed and opened again and 10 more. The server is in
// lte_echo_server.toit, git-ignored: copy lte_echo_server.toit.example.
import io
import net
import net.udp

import .lte-echo-server

COUNT ::= 100
AFTER-REOPEN ::= 10
MAX-LOST ::= 5  // Of COUNT. LTE may lose a datagram; the test is of the port.
REPLY-TIMEOUT-MS ::= 5_000
SMALL ::= 32
LARGE ::= 1_200

late_ := 0  // Replies that came after their REPLY-TIMEOUT-MS: counted as lost, but the network kept them.

main:
  run "LTE-ECHO"

/** Whether the test passed. */
run label/string --count/int=COUNT -> bool:
  id := random 0x1_0000_0000
  first := round label id 0 --count=count --large
  sleep --ms=3_000  // Reopened at once, the link never goes down.
  second := round label id 1_000 --count=AFTER-REOPEN
  pass := first >= count - MAX-LOST and second >= AFTER-REOPEN - 1
  print "$label $(pass ? "PASS" : "FAIL") $first of $count, after reopening $second of $AFTER-REOPEN, $late_ came late"
  late_ = 0
  return pass

/** Opens the link, echoes $count datagrams numbered from $base, and closes it. */
round label/string id/int base/int --count/int --large/bool=false -> int:
  start := Time.monotonic-us
  network := net.open
  print "$label link up in $((Time.monotonic-us - start) / 1_000) ms"
  returned := 0
  total := 0
  longest := 0
  try:
    socket := network.udp-open
    socket.connect (net.SocketAddress (net.IpAddress.parse SERVER) PORT)
    count.repeat: | i/int |
      time := echo socket id (base + i) SMALL
      if time:
        returned++
        total += time
        longest = max longest time
      else:
        print "$label lost $(base + i)"
    if returned > 0: print "$label $returned of $count, mean $(total / returned / 1_000) ms, longest $(longest / 1_000) ms"
    if large:
      time := echo socket id (base + count) LARGE
      print "$label $LARGE bytes: $(time ? "$(time / 1_000) ms" : "lost")"
    socket.close
  finally:
    network.close
  return returned

/** The round-trip time in microseconds, or null if the reply did not come. Skips late replies to earlier ones. */
echo socket/udp.Socket id/int number/int size/int -> int?:
  payload := ByteArray size: it & 0xff
  io.BIG-ENDIAN.put-uint32 payload 0 id
  io.BIG-ENDIAN.put-uint32 payload 4 number
  start := Time.monotonic-us
  catch --unwind=(: it != DEADLINE-EXCEEDED-ERROR):
    with-timeout --ms=REPLY-TIMEOUT-MS:
      socket.write payload
      while true:
        reply := socket.read
        if reply == payload: return Time.monotonic-us - start
        if reply and reply.size >= 8 and (io.BIG-ENDIAN.uint32 reply 0) == id: late_++
  return null
