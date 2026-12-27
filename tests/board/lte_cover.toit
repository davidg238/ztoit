// The antenna covered during a run (ztoit#76), by hand: an echo every 2 s for 10
// minutes, beside a second socket that nobody reads. Prints each change between
// answered and lost, each error, and the CPU time left to the program. After an
// error it closes and opens again; it must never stop printing before DONE.
import net
import net.udp

import .lte-echo as lte-echo
import .lte-echo-server

RUN-US ::= 600 * 1_000_000
PERIOD-MS ::= 2_000
REPORT-EVERY ::= 5

main:
  answered := 0
  lost := 0
  errors := 0
  number := 0
  up := false
  while Time.monotonic-us < RUN-US:
    error := catch:
      network := net.open
      try:
        idle := connect_ network
        socket := connect_ network
        while Time.monotonic-us < RUN-US:
          time := lte-echo.echo socket 2 number++ 32
          if time: answered++
          else: lost++
          if (time != null) != up:
            up = time != null
            say "$(up ? "answered again" : "lost") at $(number - 1)"
          if number % REPORT-EVERY == 0: say "$answered answered, $lost lost, work $work_"
          sleep --ms=PERIOD-MS
        socket.close
        idle.close
      finally:
        network.close
    if error:
      errors++
      up = false
      say "error: $error"
      sleep --ms=PERIOD-MS
  say "DONE $answered answered, $lost lost, $errors errors"

say text/string -> none:
  print "LTE-COVER $(Time.monotonic-us / 1_000_000) s: $text"

connect_ network/net.Client -> udp.Socket:
  socket := network.udp-open
  socket.connect (net.SocketAddress (net.IpAddress.parse SERVER) PORT)
  return socket

/** Loop turns in half a second: falls if another thread spins. */
work_ -> int:
  end := Time.monotonic-us + 500_000
  count := 0
  while Time.monotonic-us < end: count++
  return count
