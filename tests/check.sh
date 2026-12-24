#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run from the repository root after building the emulator.
set -eu
out="build/tests/$(uname -s)"
mkdir -p "$out"
case "$(uname -s)" in
  Darwin) strip="-Wl,-dead_strip" ;;
  *) strip="-Wl,--gc-sections" ;;
esac
for name in layers freeze meter quality thunder usb_capture clock load; do
  echo "Testing $name"
  set -- "tests/$name.c"
  if [ "$name" != usb_capture ] && [ "$name" != clock ]; then set -- "$@" tests/dsp.c; fi
  cc -O2 -Iplatform -ffunction-sections -fdata-sections "$strip" -fsanitize=undefined \
    -fsanitize-undefined-trap-on-error "$@" -o "$out/$name"
  if [ "$name" = load ]; then
    JAM=1 "$out/load" 8 1 1 1
  else
    "$out/$name"
  fi
done
node tests/release.cjs
node tests/layers.cjs
python3 tests/pair.py
python3 tests/radio.py
node tests/duo.cjs
