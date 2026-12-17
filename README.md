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

## Other clients

The same contract, generated for other platforms. The contract itself is described in the
[headless guides](https://github.com/se7enxweb/exponential/tree/main/doc/eng-us/headless) and on
[eZpedia](https://ezpedia.exponential.earth/en/exp/headless).

- **TypeScript**: typed client for browsers, Node.js and edge runtimes. `npm install @exponentialcms/client-typescript` from [npm](https://www.npmjs.com/package/@exponentialcms/client-typescript), source [exponentialcms-client-typescript](https://github.com/se7enxweb/exponentialcms-client-typescript).
- **Dart and Flutter**: client for Dart and Flutter apps on every Flutter platform. `dart pub add exponentialcms_client` from [pub.dev](https://pub.dev/packages/exponentialcms_client), source [exponentialcms-client-dart](https://github.com/se7enxweb/exponentialcms-client-dart).
- **PHP**: client for PHP applications. `composer require se7enxweb/exponentialcms-client-php` from [Packagist](https://packagist.org/packages/se7enxweb/exponentialcms-client-php), source [exponentialcms-client-php](https://github.com/se7enxweb/exponentialcms-client-php).
- **Python**: client for Python, also from PyQt and PyGObject applications. `pip install exponentialcms-client` from [PyPI](https://pypi.org/project/exponentialcms-client/), source [exponentialcms-client-python](https://github.com/se7enxweb/exponentialcms-client-python).
- **Swift and Objective-C**: Swift package for Linux and Apple platforms, with an Objective-C bridge and SwiftUI examples. `.package(url: "https://github.com/se7enxweb/exponentialcms-client-swift.git", from: "0.0.2")` from [Swift Package Index](https://swiftpackageindex.com/se7enxweb/exponentialcms-client-swift), source [exponentialcms-client-swift](https://github.com/se7enxweb/exponentialcms-client-swift).
- **.NET (C#)**: client for .NET 8 and .NET Standard 2.0 (.NET Framework 4.6.2+, Unity, MAUI). `dotnet add package ExponentialCMS.Client` from [NuGet](https://www.nuget.org/packages/ExponentialCMS.Client), source [exponentialcms-client-dotnet](https://github.com/se7enxweb/exponentialcms-client-dotnet).
- **PowerShell**: module on the .NET client for Windows PowerShell 5.1 and PowerShell 7. `Install-Module ExponentialCMS` from [PowerShell Gallery](https://www.powershellgallery.com/packages/ExponentialCMS), source [exponentialcms-powershell](https://github.com/se7enxweb/exponentialcms-powershell).
- **Rust**: async client on reqwest and Tokio, with an optional blocking feature ([docs.rs](https://docs.rs/exponentialcms-client/0.0.1/exponentialcms_client/)). `cargo add exponentialcms-client` from [crates.io](https://crates.io/crates/exponentialcms-client), source [exponentialcms-client-rust](https://github.com/se7enxweb/exponentialcms-client-rust).
- **Go**: client on the standard library's net/http. `go get github.com/se7enxweb/exponentialcms-client-go@v0.0.1` from [pkg.go.dev](https://pkg.go.dev/github.com/se7enxweb/exponentialcms-client-go), source [exponentialcms-client-go](https://github.com/se7enxweb/exponentialcms-client-go).
- **Zig**: native client on std.http.Client and std.json for Zig 0.17 and 0.16. `zig fetch --save git+https://github.com/se7enxweb/exponentialcms-client-zig#v0.0.1` from [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-zig/releases), source [exponentialcms-client-zig](https://github.com/se7enxweb/exponentialcms-client-zig).
- **WebAssembly (WASI)**: WASI 0.2 component built from the Rust client on wasi-http, for wasmtime, jco (Node.js and browsers), Spin and wasmCloud. `wkg oci pull ghcr.io/se7enxweb/exponentialcms-client-wasm:0.0.1` from [GitHub Container Registry](https://github.com/se7enxweb/exponentialcms-client-wasm/pkgs/container/exponentialcms-client-wasm), source [exponentialcms-client-wasm](https://github.com/se7enxweb/exponentialcms-client-wasm).
- **Kotlin and Java**: client for Android (API 24+) and the JVM (11+). `implementation("earth.exponential:exponentialcms-client:0.0.1")` from [Maven Central](https://central.sonatype.com/artifact/earth.exponential/exponentialcms-client), source [exponentialcms-client-kotlin](https://github.com/se7enxweb/exponentialcms-client-kotlin).
- **Java**: pure Java client for Java 11+ on java.net.http and Jackson, synchronous and CompletableFuture, with a JPMS module. `implementation("earth.exponential:exponentialcms-client-java:0.0.1")` from [Maven Central](https://central.sonatype.com/artifact/earth.exponential/exponentialcms-client-java), source [exponentialcms-client-java](https://github.com/se7enxweb/exponentialcms-client-java).
- **Ruby**: client for Ruby 3.1+ on Faraday 2. `gem install exponentialcms-client` from [RubyGems](https://rubygems.org/gems/exponentialcms-client), source [exponentialcms-client-ruby](https://github.com/se7enxweb/exponentialcms-client-ruby).
- **Elixir and Erlang**: client on Req and Finch with Telemetry events, and the module exponentialcms for Erlang and rebar3. `{:exponentialcms_client, "~> 0.0.1"}` from [Hex](https://hex.pm/packages/exponentialcms_client), source [exponentialcms-client-elixir](https://github.com/se7enxweb/exponentialcms-client-elixir).
- **Lua**: client for Lua 5.1 to 5.4 and LuaJIT, on OpenResty (lua-resty-http), LuaSocket and Neovim. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-lua/releases), source [exponentialcms-client-lua](https://github.com/se7enxweb/exponentialcms-client-lua).
- **Perl**: CPAN distribution for Perl 5.16 and later, on HTTP::Tiny, LWP or Mojo::UserAgent. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-perl/releases), source [exponentialcms-client-perl](https://github.com/se7enxweb/exponentialcms-client-perl).
- **Tcl**: package for Tcl 8.6 and 9, on the http and tls packages. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-tcl/releases), source [exponentialcms-client-tcl](https://github.com/se7enxweb/exponentialcms-client-tcl).
- **R**: R package on httr2, with content lists as data frames (tibbles when installed). From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-r/releases), source [exponentialcms-client-r](https://github.com/se7enxweb/exponentialcms-client-r).
- **Julia**: Julia package ExponentialCMS on HTTP.jl and JSON3, with typed results. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-julia/releases), source [exponentialcms-client-julia](https://github.com/se7enxweb/exponentialcms-client-julia).
- **D**: DUB package on Phobos (std.net.curl, std.json) for DMD and LDC on Linux, macOS and Windows. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-d/releases), source [exponentialcms-client-d](https://github.com/se7enxweb/exponentialcms-client-d).
- **C++/Qt**: library for KDE and other Qt 5 and Qt 6 applications, built with CMake. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-qt/releases), source [exponentialcms-client-qt](https://github.com/se7enxweb/exponentialcms-client-qt).
- **Vala/GObject**: library for GNOME applications, built with Meson. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-vala/releases), source [exponentialcms-client-vala](https://github.com/se7enxweb/exponentialcms-client-vala).
- **Haiku**: native C++ on the Network Kit, with a HaikuPorts recipe. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-haiku/releases), source [exponentialcms-client-haiku](https://github.com/se7enxweb/exponentialcms-client-haiku).
- **Amiga**: C89 library for AmigaOS 3.x with HTTPS through AmiSSL, also AmigaOS 4.x and MorphOS, as LHA archives. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-amiga/releases), source [exponentialcms-client-amiga](https://github.com/se7enxweb/exponentialcms-client-amiga).
- **C++/WinRT**: header-only client for Windows 10 1809+ desktop and packaged apps, with a vcpkg port. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-cppwinrt/releases), source [exponentialcms-client-cppwinrt](https://github.com/se7enxweb/exponentialcms-client-cppwinrt).
- **C++**: standard C++17 library on libcurl and nlohmann/json for Linux, macOS and Windows, with a CMake package, pkg-config, a vcpkg port and a Conan recipe. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-cpp/releases), source [exponentialcms-client-cpp](https://github.com/se7enxweb/exponentialcms-client-cpp).
- **C for Windows**: WinHTTP client from Windows 7 SP1 to 11, with a legacy build for Windows 2000 to Vista. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-win32/releases), source [exponentialcms-client-win32](https://github.com/se7enxweb/exponentialcms-client-win32).
- **C for DOS**: client for 32-bit DOS with DJGPP and Watt-32, TLS through Mbed TLS. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-dos/releases), source [exponentialcms-client-dos](https://github.com/se7enxweb/exponentialcms-client-dos).
- **C for POSIX and embedded systems** (this repo): libexponentialcms for Linux, the BSDs, macOS and illumos (libcurl or Mbed TLS) and for ESP-IDF, Zephyr and FreeRTOS with lwIP, with expcat and the curses reader expread; the canonical copy of the shared C core. From [GitHub releases](https://exponential.gateway.scarf.sh/exponentialcms-client-c/releases), source [exponentialcms-client-c](https://github.com/se7enxweb/exponentialcms-client-c).
- **COBOL**: batch programs on fixed-length records generated from the contract: GnuCOBOL 3.x on libexponentialcms (Linux, the BSDs, macOS, Windows) and a z/OS Enterprise COBOL set on the Client Web Enablement Toolkit (HWTHTTP, HWTJSON). From [GitHub releases](https://github.com/se7enxweb/exponentialcms-client-cobol/releases), source [exponentialcms-client-cobol](https://github.com/se7enxweb/exponentialcms-client-cobol).
- **Scala**: client for Scala 3 and 2.13 on sttp client 4 and circe, for any sttp backend (JDK HTTP client, Futures, cats-effect, ZIO). `libraryDependencies += "earth.exponential" %% "exponentialcms-client-scala" % "0.0.1"` from [Maven Central](https://central.sonatype.com/artifact/earth.exponential/exponentialcms-client-scala_3), source [exponentialcms-client-scala](https://github.com/se7enxweb/exponentialcms-client-scala).
- **Flutter example**: a reader app built on the Dart client, source [exponentialcms-example-flutter](https://github.com/se7enxweb/exponentialcms-example-flutter).
- **Swift server example**: a Vapor web server that renders a site and serves JSON for apps, built on the Swift client, source [exponential-swift-server](https://github.com/se7enxweb/exponential-swift-server).

### Tools

- **Command line and shells**: `exp`, the content tree as a file system, with an interactive shell and completion for bash, zsh and fish. `pipx install exponentialcms-cli` from [PyPI](https://pypi.org/project/exponentialcms-cli/), source [exponentialcms-cli](https://github.com/se7enxweb/exponentialcms-cli).
- **DuckDB extension**: table functions exp_children, exp_search, exp_content, exp_resolve and exp_classes, with filter pushdown, paging and secrets. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-duckdb/releases), source [exponentialcms-duckdb](https://github.com/se7enxweb/exponentialcms-duckdb).
- **PostgreSQL foreign data wrapper**: foreign tables exp_locations, exp_content and exp_search, IMPORT FOREIGN SCHEMA per content class, qual and LIMIT pushdown. From [GitHub releases](https://github.com/se7enxweb/exponentialcms-pg-fdw/releases), source [exponentialcms-pg-fdw](https://github.com/se7enxweb/exponentialcms-pg-fdw).

<img referrerpolicy="no-referrer-when-downgrade" src="https://static.scarf.sh/a.png?x-pxid=869297bb-1dda-405a-a9e2-5536a4422dde" alt="" />

## Versions

The first version is 0.0.1 (`VERSION`). A version is a tag `v<version>` on `main`; a published version is never
changed or replaced.

## Licensing

MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later, at your choice. See [LICENSING.md](LICENSING.md).
