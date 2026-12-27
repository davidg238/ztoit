// Certificate dates over the board's link (ztoit#80), in one boot. The link must set the
// clock, as LTE does, and the VM must check dates (CONFIG_MBEDTLS_HAVE_TIME_DATE).
import esp32 show set-real-time-clock
import net
import net.x509 as net
import tls

STEP-MS ::= 60_000

failed_ := 0

main:
  print "DATES at boot: $Time.now.utc"
  network := net.open
  print "DATES link up: $Time.now.utc"
  step "valid" --expect="connected": connect network "example.com" [SSL-COM-ECC]
  // The server's only fault is its date: valid for one day, 2019-08-15.
  step "expired" --expect="EXPIRED": connect network "expired-ecc-dv.ssl.com" [SSL-COM-ROOT-ECC]
  step "expired, dates not asked for" --expect="connected":
    connect network "expired-ecc-dv.ssl.com" [] --skip
  set-real-time-clock Time.epoch
  step "clock not set" --expect="clock not set": connect network "example.com" [SSL-COM-ECC]
  network.close
  // A new link sets the clock again.
  network = net.open
  print "DATES link up again: $Time.now.utc"
  step "clock set again" --expect="connected": connect network "example.com" [SSL-COM-ECC]
  network.close
  print "DATES $(failed_ == 0 ? "PASS" : "FAIL, $failed_ steps")"

/** Runs $block, whose result or error must contain $expect. */
step name/string --expect/string [block] -> none:
  start := Time.monotonic-us
  result := null
  error := catch --trace=(: not "$it".contains expect): with-timeout --ms=STEP-MS: result = block.call
  answer := "$(error or result)"
  ok := answer.contains expect
  if not ok: failed_++
  print "DATES $(ok ? "ok" : "FAIL") $name: $answer ($((Time.monotonic-us - start) / 1_000) ms)"

connect network/net.Client host/string roots/List --skip/bool=false -> string:
  tcp := network.tcp-connect host 443
  socket/tls.Socket? := null
  try:
    socket = tls.Socket.client tcp
        --server-name=host
        --root-certificates=roots
        --skip-certificate-validation=skip
    socket.handshake
    return "connected"
  finally:
    if socket: socket.close
    else: tcp.close

SSL-COM-ECC ::= net.Certificate.parse """\
-----BEGIN CERTIFICATE-----
MIICOjCCAcCgAwIBAgIQFAP1q/s3ixdAW+JDsqXRxDAKBggqhkjOPQQDAzBOMQsw
CQYDVQQGEwJVUzEYMBYGA1UECgwPU1NMIENvcnBvcmF0aW9uMSUwIwYDVQQDDBxT
U0wuY29tIFRMUyBFQ0MgUm9vdCBDQSAyMDIyMB4XDTIyMDgyNTE2MzM0OFoXDTQ2
MDgxOTE2MzM0N1owTjELMAkGA1UEBhMCVVMxGDAWBgNVBAoMD1NTTCBDb3Jwb3Jh
dGlvbjElMCMGA1UEAwwcU1NMLmNvbSBUTFMgRUNDIFJvb3QgQ0EgMjAyMjB2MBAG
ByqGSM49AgEGBSuBBAAiA2IABEUpNXP6wrgjzhR9qLFNoFs27iosU8NgCTWyJGYm
acCzldZdkkAZDsalE3D07xJRKF3nzL35PIXBz5SQySvOkkJYWWf9lCcQZIxPBLFN
SeR7T5v15wj4A4j3p8OSSxlUgaNjMGEwDwYDVR0TAQH/BAUwAwEB/zAfBgNVHSME
GDAWgBSJjy+j6CugFFR781a4Jl9nOAuc0DAdBgNVHQ4EFgQUiY8vo+groBRUe/NW
uCZfZzgLnNAwDgYDVR0PAQH/BAQDAgGGMAoGCCqGSM49BAMDA2gAMGUCMFXjIlbp
15IkWE8elDIPDAI2wv2sdDJO4fscgIijzPvX6yv/N33w7deedWo1dlJF4AIxAMeN
b0Igj762TVntd00pxCAgRWSGOlDGxK0tk/UYfXLtqc/ErFc2KAhl3zx5Zn6g6g==
-----END CERTIFICATE-----
"""

SSL-COM-ROOT-ECC ::= net.Certificate.parse """\
-----BEGIN CERTIFICATE-----
MIICjTCCAhSgAwIBAgIIdebfy8FoW6gwCgYIKoZIzj0EAwIwfDELMAkGA1UEBhMC
VVMxDjAMBgNVBAgMBVRleGFzMRAwDgYDVQQHDAdIb3VzdG9uMRgwFgYDVQQKDA9T
U0wgQ29ycG9yYXRpb24xMTAvBgNVBAMMKFNTTC5jb20gUm9vdCBDZXJ0aWZpY2F0
aW9uIEF1dGhvcml0eSBFQ0MwHhcNMTYwMjEyMTgxNDAzWhcNNDEwMjEyMTgxNDAz
WjB8MQswCQYDVQQGEwJVUzEOMAwGA1UECAwFVGV4YXMxEDAOBgNVBAcMB0hvdXN0
b24xGDAWBgNVBAoMD1NTTCBDb3Jwb3JhdGlvbjExMC8GA1UEAwwoU1NMLmNvbSBS
b290IENlcnRpZmljYXRpb24gQXV0aG9yaXR5IEVDQzB2MBAGByqGSM49AgEGBSuB
BAAiA2IABEVuqVDEpiM2nl8ojRfLliJkP9x6jh3MCLOicSS6jkm5BBtHllirLZXI
7Z4INcgn64mMU1jrYor+8FsPazFSY0E7ic3s7LaNGdM0B9y7xgZ/wkWV7Mt/qCPg
CemB+vNH06NjMGEwHQYDVR0OBBYEFILRhXMw5zUE044CkvvlpNHEIejNMA8GA1Ud
EwEB/wQFMAMBAf8wHwYDVR0jBBgwFoAUgtGFczDnNQTTjgKS++Wk0cQh6M0wDgYD
VR0PAQH/BAQDAgGGMAoGCCqGSM49BAMCA2cAMGQCMG/n61kRpGDPYbCWe+0F+S8T
kdzt5fxQaxFGRrMcIQBiu77D5+jNB5n5DQtdcj7EqgIwH7y6C+IwJPt8bYBVCpk+
gA0z5Wajs6O7pdWLjwkspl1+4vAHCGht0nxpbl/f5Wpl
-----END CERTIFICATE-----
"""
