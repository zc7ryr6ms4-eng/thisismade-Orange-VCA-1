#!/usr/bin/env bash
# Baut das Debian-Paket aus dem fertigen VST3 (vorher: cmake --build build --config Release).
# Aufruf: packaging/build-deb.sh [VERSION]  ->  dist/thisismade-orange-vca-1_VERSION_amd64.deb
set -euo pipefail

VERSION="${1:-1.0.0}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VST3="$ROOT/build/thisismadeOrangeVCA1_artefacts/Release/VST3/thisismade Orange VCA-1.vst3"
PKG="$ROOT/dist/pkg"
OUT="$ROOT/dist/thisismade-orange-vca-1_${VERSION}_amd64.deb"

[ -d "$VST3" ] || { echo "VST3 nicht gefunden: $VST3" >&2; exit 1; }

rm -rf "$PKG"
mkdir -p "$PKG/DEBIAN" "$PKG/usr/lib/vst3" "$PKG/usr/share/doc/thisismade-orange-vca-1"
cp -r "$VST3" "$PKG/usr/lib/vst3/"
cp "$ROOT/README.md" "$PKG/usr/share/doc/thisismade-orange-vca-1/"
find "$PKG/usr" -type d -exec chmod 755 {} +
find "$PKG/usr" -type f -exec chmod 644 {} +
find "$PKG/usr" -name '*.so' -exec strip --strip-unneeded {} + 2>/dev/null || true

SIZE="$(du -sk "$PKG/usr" | cut -f1)"
cat > "$PKG/DEBIAN/control" <<CONTROL
Package: thisismade-orange-vca-1
Version: ${VERSION}
Section: sound
Priority: optional
Architecture: amd64
Installed-Size: ${SIZE}
Depends: libc6, libstdc++6, libasound2t64 | libasound2, libfreetype6, libfontconfig1, libx11-6, libxext6, libxrandr2, libxinerama1, libxcursor1
Maintainer: thisismade <noreply@github.com>
Homepage: https://github.com/zc7ryr6ms4-eng/thisismade-Orange-VCA-1
Description: thisismade Orange VCA-1 - Class-A-VCA-Kompressor/Limiter (VST3)
 Kompressor mit weichem Knie und nachgeschaltetem Limiter, zwei VU-Metern,
 Stereo-Link, Key-Eingang, Sidechain-Hochpass, Mix und Oversampling.
 Installiert das VST3-Plugin nach /usr/lib/vst3.
CONTROL

dpkg-deb --build --root-owner-group "$PKG" "$OUT"
rm -rf "$PKG"
echo "$OUT"
