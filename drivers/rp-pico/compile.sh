#!/bin/sh
# Copyright 2025 Lichen Community Systems Worker Cooperative Canada
# SPDX-License-Identifier: BSD-3-Clause
# This file comes from the Pi Pico project template. See LICENSE-BSD-3-Clause in this directory.


cmake -B build "$@" && (cd build && make -j4)
