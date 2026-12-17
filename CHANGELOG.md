# Changelog

## 0.0.2 (2026-12-17)

- Updated: The client is generated from the kernel's core contract `share/api/exponential-core.openapi.json` (schema
  `32822b8b68a6`, published by se7enxweb/exponential since `d867300022`, before `da5fb4df49c5`), the read API with
  the editorial, media and access feature sets. The scripts take `CONTRACT=core|extended` (default core).
- Added: The operations of the editorial, media and access feature sets: drafts, versions, diff, locks, locations,
  translations, approval, scheduling, preview tokens, uploads, image aliases and focal points, access checks.
- Updated: `GET /resolve` takes `urlAlias`; `path` is deprecated and still accepted.
- Updated: `Content` is one object schema instead of an `allOf`, every cacheable GET takes `If-None-Match`, and
  eztags fields carry `<field>_tags`.
- Added: Every operation of the contract is generated, not only GET: POST, PUT, PATCH and DELETE take their request
  body as JSON text (`body_json`, sent as `application/json`). List query parameters are a pointer and a count, sent
  comma separated; boolean query parameters are `int` (-1: absent).
- Added: `if_none_match` on every cacheable GET (sent as If-None-Match), `exp_client_etag()` and
  `exp_client_not_modified()`: a 304 answer returns NULL and is reported as not modified.
- Added: `exp_client_problem()`: the RFC 9457 problem of the last error answer, decoded (type, title, status,
  detail, code, requestId).
- Added: `exp_resolve()` sends the alias as `urlAlias` and as the deprecated `path` (a kernel before the 6.0.15
  contract knows only `path`); `expcat resolve` uses it. `exp_client_request()` sends any method with a JSON body.
- Updated: The shared C core: the transports (libcurl, sockets, ESP-IDF, Zephyr) send the method, the JSON body and
  If-None-Match and read the ETag (`ExpHttpRequest` has `method`, `body`, `if_none_match` and `etag`); CORE.md lists
  what the copies take in their next release.
- Updated: The generated signatures: every cacheable GET has `if_none_match` as its last argument (pass NULL), and
  `exp_resolve_path()` takes `url_alias` before `path`. Programs written for 0.0.1 add the NULL.
- Added: Tests: a POST with a JSON body, a POST without one, If-None-Match and 304, a comma separated list, /resolve
  with urlAlias and path, and 401, 403 and 404 problems decoded.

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
