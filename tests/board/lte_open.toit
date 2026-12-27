// net.open over LTE (ztoit#76): opens and closes the link 5 times and prints how
// long each took. Without a SIM it prints the error, and goes on running.
import net

ROUNDS ::= 5

main:
  passed := 0
  ROUNDS.repeat: | round/int |
    start := Time.monotonic-us
    error := catch:
      network := net.open
      print "LTE-OPEN $round: $network.name in $((Time.monotonic-us - start) / 1_000) ms"
      network.close
      passed++
    if error: print "LTE-OPEN $round: $error after $((Time.monotonic-us - start) / 1_000) ms"
    sleep --ms=3_000
  print "LTE-OPEN $(passed == ROUNDS ? "PASS" : "FAIL") $passed of $ROUNDS"
