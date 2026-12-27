// What Toit's TLS needs from Mbed TLS and Zephyr has no Kconfig symbol for
// (CONFIG_MBEDTLS_USER_CONFIG_FILE, set in zephyr/prj_tls.conf).
// The VM looks up the root certificate for a connection when it is needed,
// so that installed roots stay unparsed in flash.
#define MBEDTLS_X509_TRUSTED_CERTIFICATE_CALLBACK
// Session tickets, to resume a connection without a full handshake. Zephyr's
// symbol wants TLS 1.3, Mbed TLS has them for 1.2 as well.
#define MBEDTLS_SSL_SESSION_TICKETS
