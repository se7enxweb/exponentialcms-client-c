# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
idf_component_register(SRCS "main.c" PRIV_REQUIRES exponentialcms esp_wifi esp_netif esp_event nvs_flash)
