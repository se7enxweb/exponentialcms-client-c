# The expcat example for ESP-IDF: joins a Wi-Fi network and reads a site through libexponentialcms.
#   idf.py set-target esp32 && idf.py menuconfig (Example: Wi-Fi and site) && idf.py build flash monitor
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../../exponentialcms)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(expcat)
