# libexponentialcms as a Zephyr library: the portable core and the Zephyr transport (HTTP client, TLS sockets).
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
if(CONFIG_EXPONENTIALCMS)
  set(EXP_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)
  zephyr_library_named(exponentialcms)
  zephyr_library_sources(
    ${EXP_ROOT}/src/exp_json.c
    ${EXP_ROOT}/src/exp_client.c
    ${EXP_ROOT}/src/exp_api.c
    ${EXP_ROOT}/src/exp_net_zephyr.c)
  zephyr_include_directories(${EXP_ROOT}/include)
  zephyr_library_include_directories(${EXP_ROOT}/src)
  zephyr_library_compile_definitions(EXP_NATIVE_HTTP)
endif()
