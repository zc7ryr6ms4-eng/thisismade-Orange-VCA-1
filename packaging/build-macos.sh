#!/usr/bin/env bash
# Baut den macOS-Installer aus dem fertigen VST3 und CLAP (vorher: cmake --build build --config Release).
# Aufruf: packaging/build-macos.sh [VERSION]  ->  dist/thisismade-Orange-VCA-1-VERSION-macOS.pkg
# Die Plugins werden ad hoc signiert, aber nicht von Apple notarisiert.
set -euo pipefail

VERSION="${1:-1.1.0}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VST3="$ROOT/build/thisismadeOrangeVCA1_artefacts/Release/VST3/thisismade Orange VCA-1.vst3"
CLAP="$ROOT/build/thisismadeOrangeVCA1_artefacts/Release/CLAP/thisismade Orange VCA-1.clap"
STAGE="$ROOT/dist/macos-root"
OUT="$ROOT/dist/thisismade-Orange-VCA-1-${VERSION}-macOS.pkg"

[ -d "$VST3" ] || { echo "VST3 nicht gefunden: $VST3" >&2; exit 1; }
[ -d "$CLAP" ] || { echo "CLAP nicht gefunden: $CLAP" >&2; exit 1; }

rm -rf "$STAGE"
mkdir -p "$STAGE/Library/Audio/Plug-Ins/VST3" "$STAGE/Library/Audio/Plug-Ins/CLAP"
cp -R "$VST3" "$STAGE/Library/Audio/Plug-Ins/VST3/"
cp -R "$CLAP" "$STAGE/Library/Audio/Plug-Ins/CLAP/"
codesign --force --deep --sign - "$STAGE/Library/Audio/Plug-Ins/VST3/thisismade Orange VCA-1.vst3"
codesign --force --deep --sign - "$STAGE/Library/Audio/Plug-Ins/CLAP/thisismade Orange VCA-1.clap"

pkgbuild --root "$STAGE" \
         --identifier io.github.thisismade.orangevca1.pkg \
         --version "$VERSION" \
         --install-location / \
         "$OUT"
rm -rf "$STAGE"
echo "$OUT"
