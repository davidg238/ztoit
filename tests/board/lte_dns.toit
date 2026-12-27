// UDP both ways over the board's link without a server of ours (ztoit#76): DNS queries
// for example.com to a public resolver. A reply counts if it carries the query's id,
// no error and at least one answer. Then a lookup whose first server is silent (ztoit#81). lte_echo.toit is the full test.
import io
import net
import net.modules.dns
import net.udp

RESOLVER ::= "1.1.1.1"
COUNT ::= 20
MAX-LOST ::= 1
REPLY-TIMEOUT-MS ::= 5_000
QUESTION ::= #[7, 'e', 'x', 'a', 'm', 'p', 'l', 'e', 3, 'c', 'o', 'm', 0, 0, 1, 0, 1]  // A, IN.

main:
  start := Time.monotonic-us
  network := net.open
  print "LTE-DNS link up in $((Time.monotonic-us - start) / 1_000) ms"
  answered := 0
  total := 0
  longest := 0
  try:
    socket := network.udp-open
    socket.connect (net.SocketAddress (net.IpAddress.parse RESOLVER) 53)
    COUNT.repeat: | i/int |
      time := query socket (random 0x1_0000)
      if time:
        answered++
        total += time
        longest = max longest time
      else:
        print "LTE-DNS lost $i"
      sleep --ms=200
    socket.close
    silent-first network
  finally:
    network.close
  if answered > 0: print "LTE-DNS mean $(total / answered / 1_000) ms, longest $(longest / 1_000) ms"
  print "LTE-DNS $(answered >= COUNT - MAX-LOST ? "PASS" : "FAIL") $answered of $COUNT"

/** Looks up a name with a first server that never answers: 192.0.2.1 is for documentation only. */
silent-first network/net.Client -> none:
  start := Time.monotonic-us
  address := null
  error := catch: address = (dns.DnsClient ["192.0.2.1", RESOLVER]).get "example.com" --network=network
  print "LTE-DNS silent first server $(error ? "FAIL: $error" : "PASS: $address") in $((Time.monotonic-us - start) / 1_000) ms"

/** The round-trip time in microseconds, or null if no good reply came. */
query socket/udp.Socket id/int -> int?:
  header := ByteArray 12
  io.BIG-ENDIAN.put-uint16 header 0 id
  header[2] = 1  // Recursion desired.
  header[5] = 1  // One question.
  start := Time.monotonic-us
  catch --unwind=(: it != DEADLINE-EXCEEDED-ERROR):
    with-timeout --ms=REPLY-TIMEOUT-MS:
      socket.write header + QUESTION
      while true:
        reply := socket.read
        if reply and reply.size >= 12 and (io.BIG-ENDIAN.uint16 reply 0) == id:
          good := reply[2] & 0x80 != 0 and reply[3] & 0x0f == 0 and (io.BIG-ENDIAN.uint16 reply 6) > 0
          return good ? Time.monotonic-us - start : null
  return null
