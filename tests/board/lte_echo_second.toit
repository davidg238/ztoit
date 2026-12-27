// A second program with its own socket while lte_echo runs (ztoit#76):
// -DCONTAINERS="…/lte_echo.toit;…/lte_echo_second.toit"
import .lte-echo as lte-echo

main:
  lte-echo.run "LTE-ECHO-2" --count=50
