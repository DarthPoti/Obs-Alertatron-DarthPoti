#!/usr/bin/env bash
# Alertatron by DarthPoti - compila el plugin para macOS (Apple Silicon e Intel)
# Copyright (C) 2026 DarthPoti
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Ejecutar en macOS con Xcode Command Line Tools.
# Uso: OBS_SRC=/ruta/obs-studio QT_DIR=/ruta/qt6-obs-deps [VERSION=1.0.0] scripts/build-macos.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${OBS_SRC:?Indica OBS_SRC (codigo de OBS Studio)}"
VERSION=${VERSION:-1.0.0}
OUT="$ROOT/build/macos"
NAME="Alertatron-$VERSION-macos"
BUNDLE="$OUT/$NAME/alertatron.plugin"
rm -rf "$OUT"; mkdir -p "$OUT/shim" "$OUT/obj" "$BUNDLE/Contents/MacOS" "$BUNDLE/Contents/Resources"

cat > "$OUT/shim/obsconfig.h" <<'H'
#pragma once
#define OBS_RELEASE_CANDIDATE 0
#define OBS_BETA 0
H

ARCH="-arch arm64 -arch x86_64 -mmacosx-version-min=11.0"
QTDEF=""
if [ -n "${QT_DIR:-}" ] && [ -d "$QT_DIR/lib/QtWidgets.framework" ]; then
  # panel y guia: cabeceras del Qt de obs-deps; los simbolos de Qt los pone
  # OBS al cargar el plugin (-undefined dynamic_lookup)
  QF="$QT_DIR/lib"
  for f in guide-qt panel-qt; do
    clang++ $ARCH -O2 -std=c++17 -fPIC -Wall -DQT_NO_DEBUG \
      -F"$QF" -I"$QF/QtCore.framework/Headers" -I"$QF/QtGui.framework/Headers" -I"$QF/QtWidgets.framework/Headers" \
      -I"$OBS_SRC/libobs" -c "$ROOT/src/$f.cpp" -o "$OUT/obj/$f.o"
  done
else
  echo "AVISO: sin QT_DIR; no habra panel ni guia"
  QTDEF="-DCT_NO_QT"
fi
for f in "$ROOT"/src/*.c; do
  clang $ARCH -O2 -std=gnu11 -Wall -Wno-unused-parameter -Wno-missing-braces $QTDEF -DALERTATRON_VERSION="\"$VERSION\"" -DALERTATRON_UPDATER_POSIX \
    -I"$OUT/shim" -I"$OBS_SRC/libobs" -I"$OBS_SRC/UI/obs-frontend-api" \
    -c "$f" -o "$OUT/obj/$(basename "${f%.c}").o"
done
clang++ $ARCH "$OUT"/obj/*.o -bundle -undefined dynamic_lookup -lcurl -o "$BUNDLE/Contents/MacOS/alertatron"

cp -r "$ROOT/data/." "$BUNDLE/Contents/Resources/"
cat > "$BUNDLE/Contents/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleName</key><string>alertatron</string>
  <key>CFBundleIdentifier</key><string>com.darthpoti.alertatron</string>
  <key>CFBundleExecutable</key><string>alertatron</string>
  <key>CFBundlePackageType</key><string>BNDL</string>
  <key>CFBundleShortVersionString</key><string>$VERSION</string>
  <key>CFBundleVersion</key><string>$VERSION</string>
  <key>NSHumanReadableCopyright</key><string>Copyright (C) 2026 DarthPoti - GPL-3.0-or-later</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
</dict></plist>
PL
# firma local (sin cuenta de Apple Developer): necesaria para cargar en Apple Silicon
codesign --force --deep --sign - "$BUNDLE"

cp "$ROOT/LICENSE" "$ROOT/README.md" "$OUT/$NAME/"
cat > "$OUT/$NAME/instalar.command" <<'SH'
#!/bin/bash
# Alertatron by DarthPoti - instala el plugin para tu usuario (doble clic)
set -e
cd "$(dirname "$0")"
DEST="$HOME/Library/Application Support/obs-studio/plugins"
mkdir -p "$DEST"
rm -rf "$DEST/alertatron.plugin"
cp -R alertatron.plugin "$DEST/"
xattr -r -d com.apple.quarantine "$DEST/alertatron.plugin" 2>/dev/null || true
echo "Alertatron instalado. Abre OBS: Herramientas > CodePoti > Alertatron > Panel de alertas."
SH
chmod +x "$OUT/$NAME/instalar.command"
cat > "$OUT/$NAME/LEEME-PRIMERO.txt" <<'TXT'
Alertatron by DarthPoti - instalacion en Mac

1. Cierra OBS.
2. Haz doble clic en instalar.command.

Si macOS dice que no se puede abrir y ofrece "Trasladar a la papelera":
(pasa porque el plugin aun no esta firmado con un certificado de pago de Apple)
  a. Pulsa "Hecho" (no lo mandes a la papelera).
  b. Abre Ajustes del Sistema > Privacidad y seguridad, baja hasta el final
     y pulsa "Abrir igualmente" junto al aviso de instalar.command.
  c. Vuelve a hacer doble clic en instalar.command y pulsa "Abrir".

Si no aparece "Abrir igualmente":
  abre Terminal, escribe   xattr -dr com.apple.quarantine   (con un espacio
  al final), arrastra esta carpeta a la ventana, pulsa Intro y vuelve a abrir
  instalar.command.
TXT
(cd "$OUT" && ditto -c -k --keepParent "$NAME" "$NAME.zip")
echo "Listo: $OUT/$NAME.zip"
