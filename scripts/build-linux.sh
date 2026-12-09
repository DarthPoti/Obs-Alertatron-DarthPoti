#!/usr/bin/env bash
# Alertatron by DarthPoti - compila el plugin para Linux x86_64 (fase 0)
# Copyright (C) 2026 DarthPoti
# SPDX-License-Identifier: GPL-3.0-or-later
# Requiere: gcc, libobs-dev, libcurl4-openssl-dev
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION=${VERSION:-0.0.0-fase0}
OUT="$ROOT/build/linux/alertatron"
rm -rf "$OUT"; mkdir -p "$OUT/bin/64bit" "$OUT/data"
gcc -shared -fPIC -O2 -std=gnu11 -Wall -Wno-unused-parameter -DALERTATRON_VERSION="\"$VERSION\"" \
  -I"${OBS_INC:-/usr/include/obs}" "$ROOT"/src/*.c -o "$OUT/bin/64bit/alertatron.so" \
  -lobs -lcurl -lpthread -lm
cp -r "$ROOT/data/." "$OUT/data/"
echo "Listo: $OUT (copiar a ~/.config/obs-studio/plugins/)"
