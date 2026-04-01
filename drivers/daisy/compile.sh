#!/bin/sh

TOOLCHAIN_FILE="$PWD/lib/libDaisy/cmake/toolchains/stm32h750xx.cmake"

cmake -B build "$@" -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_FILE" "$@" && (cd build && make -j4)
