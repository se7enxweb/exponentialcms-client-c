# exponentialcms-client-c

**libexponentialcms**: the C client of the [Exponential](https://github.com/se7enxweb/exponential) content REST API
(`/api/content/v1`), for POSIX systems and embedded devices. A shared and a static library, a pkg-config file, a CMake
package, manual pages, `expcat` (a command line reader) and `expread` (a curses reader).

It is generated from the kernel's headless contract: the core OpenAPI 3.1 document every installation serves at
`/api/openapi.json` and the kernel keeps as `share/api/exponential-core.openapi.json` (copied to `schema/`, with its
source commit and schema hash in `schema/SOURCE.json`). `scripts/generate.py` writes the C layer,
`include/exponential/exp_api.h` and `src/exp_api.c`: a struct and a decoder per object schema, a function per
operation. The library is C89.

This repository holds the **canonical copy of the shared C core** (the JSON parser, the HTTP/1.1 client, the
generator) that the [Amiga](https://github.com/se7enxweb/exponentialcms-client-amiga),
[Win32](https://github.com/se7enxweb/exponentialcms-client-win32) and
[DOS](https://github.com/se7enxweb/exponentialcms-client-dos) clients carry copies of. [CORE.md](CORE.md) lists
what the copies contain and how they differ.

## Transports and TLS

The library is built with one transport; `exp_net_transport()` names it.

| Transport | Systems | TLS |
|---|---|---|
| `curl` (the default) | Linux, the BSDs, macOS, illumos, Solaris, anything with libcurl | whatever curl was built with: OpenSSL, LibreSSL, mbedTLS, wolfSSL, GnuTLS, Secure Transport; the system's root certificates and proxy settings |
| `mbedtls` | POSIX systems without curl; FreeRTOS with lwIP | Mbed TLS 2.28, 3.6 LTS or 4.x over BSD sockets (IPv4 and IPv6); root certificates from the system bundle, `EXP_CA_FILE`, `exp_net_set_ca_file()` or `exp_net_set_ca_pem()` |
| `plain` | the same | none: http:// only |
| `esp-idf` | ESP32 family (ESP-IDF 5.x and 6.x) | esp_http_client and esp-tls, ESP-IDF's certificate bundle |
| `zephyr` | Zephyr 4.x | Zephyr's HTTP client over TLS sockets (Mbed TLS), TLS credentials |

## Install

From the [releases](https://github.com/se7enxweb/exponentialcms-client-c/releases): the source archive
`exponentialcms-client-c-<version>.tar.gz` and `SHA256SUMS`. A download link has the form
`https://exponential.gateway.scarf.sh/exponentialcms-client-c/v<version>/<file>`: it redirects to the file of the
GitHub release and counts the download in the project's download statistics.

```sh
tar xzf exponentialcms-client-c-0.0.1.tar.gz && cd exponentialcms-client-c-0.0.1
make && make check && sudo make install                 # POSIX make: GNU make, bmake, OpenBSD make
cmake -B build && cmake --build build && ctest --test-dir build && sudo cmake --install build   # or CMake
```

Packaging recipes for FreeBSD, OpenBSD, pkgsrc (NetBSD, DragonFly, illumos, SmartOS, OmniOS, Solaris), Debian,
Fedora and RHEL, Alpine, Arch and Homebrew are in `packaging/` and `debian/` (see [Packaging](#packaging)).

## Getting started

```
expcat https://www.example.com version
expcat https://www.example.com children 2
expcat https://www.example.com location 89
expcat https://www.example.com search "annual report" 10
expcat https://www.example.com resolve /About
expread https://www.example.com
```

`EXP_API_KEY=expk_...` sends an API key (without one, the requests run as the anonymous user and read what the
anonymous role may read); `EXP_SITEACCESS=<name>` picks a siteaccess; `EXP_CA_FILE` names a file of root
certificates. `expcat -k` and `expread -k` skip certificate verification, for a test installation only. See
`man expcat` and `man expread`.

### In your program

```c
#include <stdio.h>
#include <exponential/exp_client.h>

int main(void)
{
    ExpClient *client;
    ExpContentPage *page;
    long i;

    if (!exp_net_open()) { fprintf(stderr, "%s\n", exp_net_error()); return 1; }
    client = exp_client_new("https://www.example.com");
    page = exp_list_children(client, 2, NULL, NULL, 10, EXP_UNSET, NULL, NULL, NULL, NULL, EXP_UNSET);
    if (page == NULL) {
        fprintf(stderr, "%s\n", exp_client_error(client));
    } else {
        for (i = 0; i < page->items_count; i++) printf("%s\n", page->items[i]->name);
        exp_free(page);
    }
    exp_client_free(client);
    exp_net_close();
    return 0;
}
```

```sh
cc prog.c $(pkg-config --cflags --libs libexponentialcms)
```

```cmake
find_package(ExponentialCMS 0.0.1 REQUIRED)
target_link_libraries(app PRIVATE ExponentialCMS::exponentialcms)          # or ExponentialCMS::exponentialcms_static
```

- Every operation returns one block of memory (`exp_free()` releases the answer and everything it points to) or
  NULL; `exp_client_error()` says why (the network, TLS, the HTTP status with the problem's title and detail, the
  JSON) and `exp_client_status()` gives the HTTP status.
- Optional parameters: `NULL` for a string, `EXP_UNSET` for an integer. A null or absent field reads as `NULL`,
  `EXP_UNSET`, `-1` (booleans) or `has_<field> == 0` (numbers). Strings are UTF-8.
- A content's `fields` depend on its class and stay JSON (`const ExpJson *`): `exp_json_get()`,
  `exp_json_string()` and the other readers of `exp_json.h` walk them. A rich text field has `text` and `html`.
- `exp_client_served_schema()` is the server's `X-Exponential-Schema`; when it differs from `EXP_SCHEMA_HASH`, the
  site serves a newer contract and the client can be regenerated.
- One `ExpClient` is used by one thread at a time; separate clients may run in parallel once `exp_net_open()` has
  been called (it is not thread-safe itself).
- The operations: `exp_get_version`, `exp_get_content`, `exp_get_content_by_remote_id`, `exp_get_location`,
  `exp_list_children`, `exp_search`, `exp_resolve_path`, `exp_list_classes`, `exp_get_class`,
  `exp_get_open_api_document`, and `exp_client_get()` for any other path. Manual pages: `libexponentialcms(3)`,
  `exp_client_new(3)`, `exp_net_open(3)`, `exp_get_content(3)`, `exp_json_parse(3)`.

## Build

The plain `Makefile` needs only a POSIX make and a C compiler (no autotools, no configure); CMake 3.18 or later is
the other way. Both build the shared and the static library, `expcat`, `expread`, the tests, `libexponentialcms.pc`
(CMake also the package `ExponentialCMS`).

| | Makefile | CMake |
|---|---|---|
| libcurl (default) | `make` | `cmake -B build` |
| Mbed TLS | `make TRANSPORT=mbedtls` (`MBEDTLS_CFLAGS`, `MBEDTLS_LIBS`) | `-DEXP_TRANSPORT=mbedtls` |
| no TLS | `make TRANSPORT=plain` | `-DEXP_TRANSPORT=plain` |
| tests | `make check` | `ctest --test-dir build` |
| strict C89 check of the core | `make c89` | |
| without expread (curses) | `make TOOLS=expcat` | `-DEXP_BUILD_EXPREAD=OFF` |
| install | `make install PREFIX=/usr DESTDIR=...` (`LIBDIR`, `MANDIR`, `PKGCONFIGDIR`) | `cmake --install build --prefix /usr` |

`expread` links ncursesw where pkg-config finds it, else the system's curses (on Solaris use the system's,
with a C standard before C23 for its `curses.h`: `gmake CFLAGS="-O2 -std=gnu11" CURSES_CFLAGS= CURSES_LIBS=-lcurses`). On illumos and Solaris use GNU make (`gmake`). Run `make clean` after
changing `TRANSPORT`.

## Embedded

[`embedded/`](embedded/README.md): an ESP-IDF component with an example, a Zephyr module (west manifest, sample), a
FreeRTOS + lwIP + Mbed TLS example for a Cortex-M4F, notes for QNX and VxWorks, and the footprint of each.

## How it is tested

On GitHub-hosted runners only; nothing runs on a server of ours.

- `tests/test_decode.c`: the JSON parser and the generated decoders against fixtures of the contract.
- `tests/test_http.c`: the transport of the build against a mock HTTP server the test forks on 127.0.0.1: a plain
  and a chunked answer, the query escaping, the API key and siteaccess headers, RFC 9457 problems (401, 404), a
  refused connection, and `expcat` against the same server.
- CI: Linux (gcc and clang; glibc on Ubuntu and musl on Alpine; libcurl, Mbed TLS 2.28, 3.6 and 4.x, no TLS; Makefile and
  CMake), macOS (libcurl and Mbed TLS 3.6), and FreeBSD, OpenBSD, NetBSD, DragonFly BSD, OmniOS and Solaris in
  virtual machines (the native make, `make check`, `make c89`). An installed copy is used through pkg-config and
  through the CMake package. The BSD packing lists are compared with what `make install` stages.
- Embedded: the ESP-IDF example (esp32, esp32c3; ESP-IDF 5.5 and 6.1 containers), the Zephyr sample (Zephyr 4.5
  CI container, frdm_k64f) and the FreeRTOS + lwIP example (arm-none-eabi-gcc) are built, and their footprints are
  written to the run's summary.
- Packages: Debian, Fedora, Alpine and Arch packages are built from the source archive with the recipes here, their
  tests run, and they are installed.
- The source archive is reproducible, and its checksums are the ones the recipes name.

Nothing talks to a live site in CI.

## Packaging

The recipes are ready for the distributions' own review; none has been submitted. The source archive is a GitHub
release asset and does not contain `packaging/` or `debian/`, so their checksums can describe it:
`scripts/dist.sh` builds it and `scripts/packaging-checksums.py` writes the checksums into every recipe.

| System | Recipe | Where it goes |
|---|---|---|
| FreeBSD | `packaging/freebsd/libexponentialcms` (Makefile, pkg-descr, pkg-plist, distinfo) | ports tree `www/libexponentialcms`, through a Bugzilla report |
| OpenBSD | `packaging/openbsd/libexponentialcms` (Makefile, distinfo, pkg/DESCR, pkg/PLIST) | `www/libexponentialcms`, to ports@openbsd.org |
| pkgsrc (NetBSD, DragonFly, illumos, SmartOS, OmniOS, Solaris, macOS) | `packaging/pkgsrc/libexponentialcms` (Makefile, DESCR, PLIST, distinfo, buildlink3.mk) | pkgsrc-wip `wip/libexponentialcms`, then `www/` |
| Debian, Ubuntu | `debian/` (libexponentialcms0, libexponentialcms-dev, exponentialcms-utils) | an ITP bug and a sponsor (mentors.debian.net) |
| Fedora, RHEL (EPEL) | `packaging/rpm/libexponentialcms.spec` | a package review request in Red Hat Bugzilla |
| Alpine | `packaging/alpine/APKBUILD` | `testing/libexponentialcms`, a merge request to aports |
| Arch | `packaging/arch/PKGBUILD` | the AUR |
| Homebrew | `packaging/homebrew/libexponentialcms.rb` | a tap, or a pull request to homebrew-core |

## The contract, and your own classes

The Contract workflow takes the kernel's current core contract every day, validates it as OpenAPI 3.1, regenerates
the C layer and opens a pull request; CI fails when the committed C layer differs from what the contract generates.
The kernel splits its contract into a core and an extended document; this client is generated from the core one.

A site's own content classes are in its document (`https://www.example.com/api/openapi.json`); run
`scripts/generate.py` with that file to generate structs for them as well. Generating needs Python 3; building the
client does not.

## More

- The headless guide: [doc/eng-us/headless](https://github.com/se7enxweb/exponential/tree/main/doc/eng-us/headless)
  in the kernel repository, and [eZpedia: Exponential headless](https://ezpedia.exponential.earth/en/exp/headless).

## Versions

The first version is 0.0.1 (`VERSION`). A version is a tag `v<version>` on `main`; a published version is never
changed or replaced.

## Licensing

MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later, at your choice. See [LICENSING.md](LICENSING.md).
