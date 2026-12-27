// A second program with TCP connections of its own while lte_tcp runs (ztoit#78):
// -DCONTAINERS="…/lte_tcp.toit;…/lte_tcp_second.toit"
import .lte-tcp as lte-tcp

main:
  lte-tcp.run "LTE-TCP-2" --rounds=50
