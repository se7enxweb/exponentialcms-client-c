# Changelog

## 0.0.1 (2026-12-16)

- Added: libexponentialcms, the C client of the content REST API `/api/content/v1` for POSIX systems: the value
  types and operations (`exp_api.h`, `exp_api.c`) generated from the kernel's core contract (OpenAPI 3.1, schema
  da5fb4df49c5) by `scripts/generate.py`, with the JSON parser and the HTTP/1.1 client of the shared C core, whose
  canonical copy is now this repository (CORE.md).
- Added: The libcurl transport (TLS through the TLS library of the system's curl: OpenSSL, LibreSSL, mbedTLS and
  others), and a socket transport with Mbed TLS 2.28, 3.6 or 4.x for systems without curl, or without TLS (http:// only).
- Added: `exp_net_transport()`, `exp_net_set_ca_file()` and `exp_net_set_ca_pem()`: the transport's name, and root
  certificates from a file or from memory.
- Added: A shared and a static library, a pkg-config file (`libexponentialcms`), a CMake package
  (`find_package(ExponentialCMS)`), a plain POSIX Makefile and CMake, manual pages (section 3 for the API, section
  1 for the tools), `expcat` (command line) and `expread` (curses reader).
- Added: Tests: the parser and the decoders against fixtures, and the transport against a mock HTTP server (plain
  and chunked answers, the API key and siteaccess headers, problems, a refused connection, expcat).
- Added: Embedded: an ESP-IDF component (esp_http_client, esp-tls, the certificate bundle), a Zephyr module (HTTP
  client and TLS sockets, west manifest) and a FreeRTOS + lwIP + Mbed TLS example, with their footprints; notes for
  QNX and VxWorks.
- Added: Packaging recipes, not submitted: a FreeBSD port, an OpenBSD port, a pkgsrc package, Debian packaging,
  a Fedora/RHEL spec, an Alpine APKBUILD, an Arch PKGBUILD and a Homebrew formula.
- Added: CI on GitHub-hosted runners: Linux (gcc and clang, glibc and musl), macOS, FreeBSD, OpenBSD, NetBSD,
  DragonFly BSD, OmniOS and Solaris in virtual machines, the embedded builds in the official ESP-IDF and Zephyr
  containers, and the Debian, Fedora, Alpine and Arch packages. A release carries the source archive and SHA256SUMS.
