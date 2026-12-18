# The shared C core

The Exponential C clients share one portable core. **The canonical copy is the one in this repository**
(`exponentialcms-client-c`, libexponentialcms); the Amiga, Win32 and DOS clients carry copies of it. Their released
versions are never changed to follow this repository (a published version is permanent); a client takes the
canonical core again in its own next release.

## What the core is

| File | What it does |
|---|---|
| `src/exp_json.c`, `include/exponential/exp_json.h` | the arena and the JSON parser (C89, no recursion beyond `EXP_JSON_MAX_DEPTH`) |
| `src/exp_client.c`, `src/exp_internal.h` | the client: base URL, URL building and escaping, HTTP/1.1 over a socket transport (chunked answers, RFC 9457 problems), or the whole exchange through a native HTTP stack (`EXP_NATIVE_HTTP`), and the readers the generated decoders use |
| `scripts/generate.py` | the generator: the contract (OpenAPI 3.1) to `exp_api.h` and `exp_api.c` |
| `src/exp_api.c`, `include/exponential/exp_api.h` | what the generator writes (never edited by hand) |
| `include/exponential/exp_client.h` | the public API of the client; each copy names its platform and its `EXP_CLIENT_NAME` |

A transport is the only part that is written per platform: it gives either a socket (`exp__conn_open`, `_write`,
`_read`, `_close`) or, with `EXP_NATIVE_HTTP`, the whole exchange (`exp__http_native`), plus `exp_net_open`,
`exp_net_close` and `exp_net_error`.

| Transport | Where |
|---|---|
| `src/exp_net_curl.c` | here: POSIX systems through libcurl (`EXP_NATIVE_HTTP`) |
| `src/exp_net_socket.c` | here: BSD sockets on POSIX systems or lwIP, TLS through Mbed TLS 2.28, 3.6 or 4.x |
| `src/exp_net_esp_idf.c` | here: ESP-IDF, esp_http_client (`EXP_NATIVE_HTTP`) |
| `src/exp_net_zephyr.c` | here: Zephyr's HTTP client and TLS sockets (`EXP_NATIVE_HTTP`) |
| `exp_net_amiga.c`, `exp_net_posix.c` | Amiga client: bsdsocket.library and AmiSSL; plain POSIX sockets for its host test |
| `exp_net_winhttp.c` | Win32 client: WinHTTP (`EXP_NATIVE_HTTP`) |
| `exp_net_mbedtls.c`, `exp_seed.c`, `config/exp_mbedtls_config.h` | Win32 legacy build and DOS client: Winsock or Watt-32 sockets with Mbed TLS (shared by those two; `exp_net_socket.c` here is its POSIX and lwIP sibling) |

## The copies at their v0.0.3 releases

Amiga v0.0.3, Win32 v0.0.3 and DOS v0.0.3 carry the canonical core of 0.0.2 (contract schema `32822b8b68a6`):

- The generated layer (`exp_api.c`, `exp_api.h`) is byte for byte the same in all four repositories.
- `exp_json.c`, `exp_json.h`, `exp_client.c`, `exp_internal.h` and `generate.py` are the same code; only their
  comments differ (they name the platform, and Latin-1 as the Amiga's character set).
- `exp_client.h` is the same API; each copy keeps its own platform text, `EXP_CLIENT_NAME`
  (`exponentialcms-client-amiga`, `-win32`, `-dos`) and `EXP_CLIENT_VERSION`.

`scripts/compare-core-copies.sh [tag]` checks this: it compares the copies at a tag (default `v0.0.3`) with the files
here, leaving out comments, blank lines, the docstring of `generate.py` and the `EXP_CLIENT_NAME` and
`EXP_CLIENT_VERSION` definitions, and fails on any other difference.

Each transport implements `exp_net_transport()`, `exp_net_set_ca_file()` and `exp_net_set_ca_pem()`. Where the
platform takes its root certificates elsewhere, a setter returns 0: AmiSSL reads certificates from files (so
`exp_net_set_ca_pem()` returns 0 on the Amiga), and WinHTTP uses the Windows certificate store (both setters return 0).

The copies at v0.0.1 (schema `da5fb4df49c5`) had the core of 0.0.1: no `exp__call()`, no `ExpHttpRequest` method or
body, GET operations only. Released versions are never changed; v0.0.3 took the canonical core again.

The DOS client also has `exp_cp437.c` and `exp_cp437.h` (UTF-8 to code page 437); they belong to that client, not to
the core.

## What the core has since 0.0.2

The canonical core of 0.0.2 (contract schema `32822b8b68a6`), which the copies took in their v0.0.3:

- `exp__call()` (`exp_internal.h`) sends any method (GET, POST, PUT, PATCH, DELETE) with a JSON body and
  If-None-Match; `exp__get()` is `exp__call()` with GET. A 304 answer is NULL with `exp_client_not_modified()` set;
  an error answer keeps its problem, decoded, for `exp_client_problem()` (the core calls the generated
  `exp__dec_problem()`).
- `exp__url_q_bool()`, `exp__url_q_strs()` and `exp__url_q_longs()`: booleans, and lists comma separated.
- `ExpHttpRequest` has `method`, `body`, `body_len`, `if_none_match`, and `etag`/`etag_size` for the ETag of the
  answer; a native transport (WinHTTP in the Win32 client) sends the method, the body with
  `Content-Type: application/json` and If-None-Match, and copies the ETag. A socket transport needs no change.
- `exp_client.h`: `exp_client_etag()`, `exp_client_not_modified()`, `exp_client_problem()`,
  `exp_client_request()` and `exp_resolve()`.
- The generator writes every operation, not only GET, and every cacheable GET takes `if_none_match` last.

## Changing the core

1. Change it here, with a test in `tests/`, and release this repository.
2. Each other client takes the files in its next release, keeps its own `EXP_CLIENT_NAME` and platform text in
   `exp_client.h`, and adds the new transport functions to its transports.
3. When the contract changes, run `scripts/generate.sh` in each client (the Contract workflows do it daily); the
   generated layer stays identical everywhere.
