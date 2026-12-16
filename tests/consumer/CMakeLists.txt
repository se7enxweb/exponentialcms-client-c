# A project that uses the installed CMake package: cmake -S tests/consumer -B build/consumer -DCMAKE_PREFIX_PATH=<prefix>
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
cmake_minimum_required(VERSION 3.18)
project(consumer C)
find_package(ExponentialCMS 0.0.1 REQUIRED)
add_executable(consumer main.c)
target_link_libraries(consumer PRIVATE ExponentialCMS::exponentialcms)
add_executable(consumer_static main.c)
target_link_libraries(consumer_static PRIVATE ExponentialCMS::exponentialcms_static)
