# libexponentialcms on embedded systems

The same core as on POSIX systems (`src/exp_json.c`, `src/exp_client.c`, the generated `src/exp_api.c`), with the
transport of the platform. An answer is read into one buffer on the heap and parsed into an arena there: plan for
the largest answer the program asks for (a list of 25 items with their fields is typically 20 to 60 KiB; ask for
fewer items with `limit`), plus the TLS stack's own buffers.

## ESP-IDF (`esp-idf/`)

- `esp-idf/exponentialcms/`: the component (`idf_component.yml`, `Kconfig`): the core and `src/exp_net_esp_idf.c`,
  esp_http_client with esp-tls; the root certificates come from ESP-IDF's certificate bundle
  (`CONFIG_MBEDTLS_CERTIFICATE_BUNDLE`), or from `exp_net_set_ca_pem()`.
- `esp-idf/examples/expcat/`: joins the Wi-Fi network of `menuconfig` ("Example: Wi-Fi and site") and logs the
  version and the children of the content root.

```sh
cd embedded/esp-idf/examples/expcat
idf.py set-target esp32 && idf.py menuconfig && idf.py build flash monitor
```

In your own project: `set(EXTRA_COMPONENT_DIRS <path>/embedded/esp-idf/exponentialcms)` and
`PRIV_REQUIRES exponentialcms`. `CONFIG_EXPONENTIALCMS_MAX_ANSWER_KB` caps an answer (default 256).
Certificate verification can only be skipped when the project enables `CONFIG_ESP_TLS_INSECURE` and
`CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY`.

## Zephyr (`zephyr/`, `../zephyr/module.yml`)

- The repository is a Zephyr module: `zephyr/module.yml` at its root points to `embedded/zephyr` (CMake and
  Kconfig). `CONFIG_EXPONENTIALCMS=y` builds the core and `src/exp_net_zephyr.c`: Zephyr's HTTP client
  (`http_client_req`) over its sockets, https:// through TLS sockets (`CONFIG_NET_SOCKETS_SOCKOPT_TLS`, Mbed TLS).
- The root certificate is a TLS credential: register it with `tls_credential_add()` under
  `CONFIG_EXPONENTIALCMS_TLS_SEC_TAG` (default 7401), or give the PEM text to `exp_net_set_ca_pem()`.
- `zephyr/west.yml`: a workspace with Zephyr v4.5.0 and this repository; `zephyr/samples/expcat`: the sample.

```sh
west init -m https://github.com/se7enxweb/exponentialcms-client-c --mf embedded/zephyr/west.yml ws
cd ws && west update
west build -b frdm_k64f exponentialcms-client-c/embedded/zephyr/samples/expcat
```

Or, in an existing workspace: `west build ... -- -DEXTRA_ZEPHYR_MODULES=<path to this repository>`.

## FreeRTOS + lwIP + Mbed TLS (`freertos-lwip/`)

The socket transport (`src/exp_net_socket.c`) built with `EXP_LWIP`: lwIP's socket API (getaddrinfo, receive
timeouts) and Mbed TLS 3.6. `fetch.sh` takes FreeRTOS-Kernel V11.2.0, lwIP 2.2.1 and Mbed TLS 3.6.8; the
`Makefile` builds `build/expcat.elf` for a Cortex-M4F (1 MiB flash, 256 KiB RAM; `cortex-m4.ld`) with
arm-none-eabi-gcc and newlib-nano.

```sh
cd embedded/freertos-lwip && ./fetch.sh && make
```

A board fills in what `main.c` marks `BOARD`: the Ethernet driver, the entropy source of Mbed TLS
(`mbedtls_hardware_poll`, from the chip's TRNG: the stand-in in `main.c` is not random), the clock and the console.
The root certificate is PEM text in flash (`exp_net_set_ca_pem()`); there are no files.

## QNX and VxWorks (notes, not built here)

- **QNX Neutrino 7.1 and 8.0**: a POSIX system; the plain Makefile builds with `qcc` (`make CC="qcc -Vgcc_ntoaarch64le"`,
  or `ntox86_64`). libcurl and OpenSSL are part of the QNX SDP, so `TRANSPORT=curl` works; otherwise
  `TRANSPORT=mbedtls` with a Mbed TLS built for the target. Sockets are in `libsocket`: add
  `SYS_LIBS=-lsocket`. Root certificates: `EXP_CA_FILE` or `exp_net_set_ca_file()`, since QNX has no
  standard bundle path.
- **VxWorks 7**: RTPs (real-time processes) are POSIX enough for `src/exp_net_socket.c`: build the core and that
  transport into the RTP with the Wind River toolchain (`wr-cc`), TLS through the Mbed TLS or OpenSSL layer of the
  VxWorks SDK (the OpenSSL one would be a new transport, `exp__conn_*` over `SSL_read`/`SSL_write`). The entropy comes
  from the kernel's random device; root certificates from `exp_net_set_ca_pem()` or a file on the target's file
  system. For a downloadable kernel module (DKM) the same files build; give the client task a stack of 32 KiB or
  more for the TLS handshake.

## Footprint

Measured by the Embedded workflow on 2026-12-16 (its run summary has the full tables). "Library" is what
libexponentialcms leaves in the linked image after unused code is dropped (`--gc-sections`): the examples call
`exp_get_version` and `exp_list_children`, so the decoders of the other operations are not in it. "Image" is the
whole program with its RTOS, IP stack and TLS. String constants that the linker merges across inputs are counted at
their size before merging.

| Target | Toolchain | Library flash | Library RAM (static) | Image flash | Image RAM (static) |
|---|---|---|---|---|---|
| ESP32 (Xtensa), ESP-IDF 5.5.7 | xtensa-esp-elf gcc, -Os | 5,640 B | 4 B | 786 KB (code 602,256 B, data 183,724 B) | IRAM 90,391 B, DRAM 35,220 B |
| ESP32 (Xtensa), ESP-IDF 6.1.1 | xtensa-esp-elf gcc, -Os | 5,613 B | 4 B | 814 KB (code 624,876 B, data 188,828 B) | IRAM 81,319 B, DRAM 38,434 B |
| ESP32-C3 (RISC-V), ESP-IDF 5.5.7 | riscv32-esp-elf gcc, -Os | 7,035 B | 4 B | 862 KB (code 670,440 B, data 191,628 B) | DRAM 107,330 B |
| ESP32-C3 (RISC-V), ESP-IDF 6.1.1 | riscv32-esp-elf gcc, -Os | 6,927 B | 4 B | 887 KB (code 691,570 B, data 195,488 B) | DRAM 98,792 B |
| Cortex-M4F, FreeRTOS 11.2 + lwIP 2.2.1 + Mbed TLS 3.6.8 | arm-none-eabi-gcc 14.2, -Os | 9,416 B | 1,532 B | 315,404 B (Mbed TLS 216 KB, lwIP 55 KB) | 108,380 B (FreeRTOS heap 48 KiB, lwIP 45 KiB) |
| NXP FRDM-K64F (Cortex-M4F), Zephyr 4.5.0 (Mbed TLS 4 / TF-PSA-Crypto) | Zephyr SDK 1.0.1 gcc 14.3, -Os | 7,294 B | 1,032 B | 205,240 B | 178,028 B (heaps: 48 KiB libc, 56 KB Mbed TLS) |

The whole ESP-IDF images are dominated by Wi-Fi, lwIP, Mbed TLS and the full certificate bundle; the library itself
is 5.5 to 9.5 KB on every embedded target (the most where it speaks HTTP/1.1 and TLS itself,
on lwIP). On the heap at run time it needs the answer (a few KB for `version`, 20 to
60 KB for a page of 25 items), its parsed form (about the same again), and the TLS stack's buffers (about 40 KB for
Mbed TLS with 16 KB records).

For comparison, on Linux x86_64 (gcc 15, -Os, nothing dropped): the whole library is 25,155 B of code with the
libcurl transport, 28,814 B with Mbed TLS sockets and 26,023 B without TLS; the generated decoders and operations
are 14,335 B of that.
