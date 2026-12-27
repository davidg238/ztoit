// TCP over the board's link (ztoit#78), every step in one boot: a step that fails is
// reported and the next one still runs. The server is tools/gateway/tcp_echo6.py, at the
// address in lte_echo_server.toit (git-ignored: copy lte_echo_server.toit.example).
// Nordic's modem library has no half-close and gives no socket addresses: those steps
// may answer "not supported", but must not hang or fail in another way.
import net
import net.tcp

import .lte-echo-server

ROUNDS ::= 100
SMALL ::= 32
CHUNK ::= 1_024
SIZES ::= [1_000, 1_400, 4_000, 16_000]  // From below one segment to many.
STEP-MS ::= 60_000
UNSUPPORTED ::= ["Not supported", "Operation not supported on socket"]

failed_ := 0

main:
  run "LTE-TCP"

/** Whether every step passed. */
run label/string --rounds/int=ROUNDS -> bool:
  failed_ = 0
  start := Time.monotonic-us
  network := net.open
  print "$label link up in $((Time.monotonic-us - start) / 1_000) ms"
  try:
    // What the socket's options answer. Each on its own: one may be unsupported.
    step label "no-delay" network: | s/tcp.Socket | s.no-delay = true; "$s.no-delay"
    step label "peer address" network --may-lack: | s/tcp.Socket | "port $s.peer-address.port"
    step label "local address" network --may-lack: | s/tcp.Socket | "port $s.local-address.port"
    step label "$rounds echoes" network: | s/tcp.Socket | echoes s rounds
    step label "two writes at once" network: | s/tcp.Socket |
      // About one round trip if the stack sends the second write without waiting for the first's ACK.
      begin := Time.monotonic-us
      2.repeat: s.out.write (ByteArray SMALL)
      received := 0
      while received < 2 * SMALL: received += s.in.read.size
      "both back in $((Time.monotonic-us - begin) / 1_000) ms"
    SIZES.do: | size/int |
      step label "$size B" network: | s/tcp.Socket | echo s size; "same bytes back"
    step label "server closes" network: | s/tcp.Socket |
      s.out.write "ztoit-close\n"
      "$(read-to-end s) B, then the end"
    step label "server resets" network: | s/tcp.Socket |
      s.out.write "ztoit-reset\n"
      error := catch: read-to-end s
      if not error: throw "no error"
      if error == DEADLINE-EXCEEDED-ERROR: throw error
      "read threw $error"
    step label "half-close" network --may-lack: | s/tcp.Socket |
      s.out.write (ByteArray 1_000)
      s.out.close
      size := read-to-end s
      if size != 1_000: throw "$size of 1000 B"
      "$size B, then the end"
  finally:
    network.close
  print "$label $(failed_ == 0 ? "PASS" : "FAIL, $failed_ steps")"
  return failed_ == 0

/** Runs $block on a connection of its own; it returns what to print. */
step label/string name/string network/net.Client --may-lack/bool=false [block] -> none:
  start := Time.monotonic-us
  connected := null
  result := null
  error := catch:
    with-timeout --ms=STEP-MS:
      socket := network.tcp-connect SERVER PORT
      connected = (Time.monotonic-us - start) / 1_000
      try:
        result = block.call socket
      finally:
        socket.close
  lacks := may-lack and UNSUPPORTED.contains error
  if error and not lacks: failed_++
  total := (Time.monotonic-us - start) / 1_000
  print "$label $(lacks ? "lacks" : error ? "FAIL" : "ok") $name: $(error or result) (connected in $connected ms, $total ms in all)"

echoes socket/tcp.Socket count/int -> string:
  total := 0
  longest := 0
  count.repeat:
    start := Time.monotonic-us
    echo socket SMALL
    time := Time.monotonic-us - start
    total += time
    longest = max longest time
  return "mean $(total / count / 1_000) ms, longest $(longest / 1_000) ms"

/** Sends $size bytes and checks that the same come back. */
echo socket/tcp.Socket size/int -> none:
  // Written from a task: the server stops reading once our receive window is full.
  write-error := null
  writer := task::
    write-error = catch:
      chunk := ByteArray CHUNK: it & 0xff
      for at := 0; at < size; at += CHUNK:
        socket.out.write chunk[..min CHUNK (size - at)]
  try:
    received := 0
    while received < size:
      data := socket.in.read
      if not data: throw "closed after $received of $size B ($write-error)"
      data.do: if it != received++ & 0xff: throw "wrong byte at $(received - 1)"
    if received != size: throw "$received B back"
  finally:
    writer.cancel

read-to-end socket/tcp.Socket -> int:
  size := 0
  while data := socket.in.read: size += data.size
  return size
