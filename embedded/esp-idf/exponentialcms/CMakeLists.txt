# libexponentialcms as an ESP-IDF component: the portable core and the esp_http_client transport (TLS through
# esp-tls, root certificates from the certificate bundle). Add this directory to EXTRA_COMPONENT_DIRS and
# REQUIRES exponentialcms.
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
set(EXP_ROOT ${CMAKE_CURRENT_LIST_DIR}/../../..)
idf_component_register(
  SRCS "${EXP_ROOT}/src/exp_json.c" "${EXP_ROOT}/src/exp_client.c" "${EXP_ROOT}/src/exp_api.c"
       "${EXP_ROOT}/src/exp_net_esp_idf.c"
  INCLUDE_DIRS "${EXP_ROOT}/include"
  PRIV_INCLUDE_DIRS "${EXP_ROOT}/src"
  PRIV_REQUIRES esp_http_client mbedtls)
target_compile_definitions(${COMPONENT_LIB} PRIVATE EXP_NATIVE_HTTP)
