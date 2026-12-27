// A DNS lookup goes on to the next server when one is silent, on a network whose UDP
// sockets refuse a second connect, as the nRF9160's modem does (ztoit#81). No real network.
import expect show *
import io
import net
import net.modules.dns
import net.udp

SILENT ::= "192.0.2.1"
GOOD ::= "192.0.2.2"
ANSWER ::= net.IpAddress.parse "1.2.3.4"

main:
  test-next-server
  test-single-server-lost-query

test-next-server:
  network := FakeNetwork
  client := dns.DnsClient [SILENT, GOOD]
  expect-equals ANSWER (client.get "one.test" --network=network)
  expect-equals 0 network.open-sockets
  // The client stays with the server that answered.
  before := network.connects
  expect-equals ANSWER (client.get "two.test" --network=network)
  expect-equals (before + 1) network.connects

test-single-server-lost-query:
  network := FakeNetwork --lose=1
  expect-equals ANSWER ((dns.DnsClient [GOOD]).get "one.test" --network=network)
  // An answer that is only late must still find its socket.
  expect-equals 1 network.connects
  expect-equals 0 network.open-sockets

class FakeNetwork implements udp.Interface:
  lose/int := ?  // How many queries to the good server to lose.
  connects := 0
  open-sockets := 0

  constructor --.lose=0:

  udp-open --port/int?=null -> udp.Socket:
    open-sockets++
    return FakeSocket this

class FakeSocket implements udp.Socket:
  network_/FakeNetwork
  server_/net.SocketAddress? := null
  query_/ByteArray? := null
  closed_ := false

  constructor .network_:

  connect address/net.SocketAddress -> none:
    if server_: throw "Socket is already connected"
    server_ = address
    network_.connects++

  write data/io.Data from/int=0 to/int=data.byte-size -> int:
    query_ = ByteArray (to - from): data.byte-at from + it
    return to - from

  receive -> udp.Datagram:
    if server_.ip.stringify == SILENT or network_.lose > 0:
      if server_.ip.stringify == GOOD: network_.lose--
      sleep --ms=60_000  // The client's timeout ends this.
    id := io.BIG-ENDIAN.uint16 query_ 0
    name := (dns.decode-packet query_).questions[0].name
    reply := dns.create-dns-packet [dns.Question name dns.RECORD-A] [dns.AResource name 120 ANSWER]
        --id=id
        --is-response
    return udp.Datagram reply server_

  close -> none:
    if closed_: return
    closed_ = true
    network_.open-sockets--

  local-address -> net.SocketAddress: unreachable
  send datagram/udp.Datagram -> none: unreachable
  read -> ByteArray?: unreachable
  mtu -> int: return 1500
  broadcast -> bool: return false
  broadcast= value/bool: unreachable
