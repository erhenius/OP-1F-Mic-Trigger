#!/bin/sh
# Regenerate the target-only GCC arithmetic from a Blackfin GCC build with libgcc.
set -eu
tools="${1:?pass the bin directory of the pinned Blackfin toolchain}"
file="${2:?pass a new output file path}"
lib="$("$tools/bfin-elf-g++" -print-libgcc-file-name)"
test -f "$lib"
"$tools/bfin-elf-ld" -r -o "$file" -u ___divdi3 -u ___udivdi3 -u ___divsi3 -u ___udivsi3 \
    -u ___muldi3 -u ___modsi3 -u ___umodsi3 "$lib"
"$tools/bfin-elf-objcopy" --strip-debug "$file"
