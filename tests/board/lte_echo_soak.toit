// lte_echo over and over without a reset (ztoit#76): the modem counts resets and,
// after about seven, joins no network for 30 minutes. Retries a failed net.open.
import .lte-echo as lte-echo

ROUNDS ::= 10
RETRY-MS ::= 120_000

main:
  passed := 0
  done := 0
  while done < ROUNDS:
    error := catch:
      if lte-echo.run "LTE-ECHO": passed++
      done++
      print "LTE-SOAK round $done at $(Time.monotonic-us / 1_000_000) s"
      sleep --ms=3_000
    if error:
      print "LTE-SOAK no round: $error at $(Time.monotonic-us / 1_000_000) s"
      sleep --ms=RETRY-MS
  print "LTE-SOAK $(passed == ROUNDS ? "PASS" : "FAIL") $passed of $ROUNDS"
