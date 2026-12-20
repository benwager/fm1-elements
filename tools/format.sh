#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
for f in src/*.c src/*.h tests/*.c tests/*.h; do
  case "$f" in src/plates.h|src/voice_data.h|src/rift_data.h) continue ;; esac
  clang-format -i "$f"
done
ruff format tests tools/voices.py tools/rift.py tools/scenes.py
