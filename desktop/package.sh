#!/usr/bin/env bash
# Run via make deb on Debian 13 after building native binaries.
set -euo pipefail
pkg=nova-desktop
version=1.4.0
arch=$(dpkg --print-architecture)
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
chmod 755 "$root"
mkdir -p "$root/DEBIAN" "$root/usr/bin" dist
cat > "$root/DEBIAN/control" <<EOF
Package: $pkg
Version: $version
Section: utils
Priority: optional
Architecture: $arch
Maintainer: sezercoder-bot <239643264+sezercoder-bot@users.noreply.github.com>
Depends: libc6 (>= 2.38), libgcc-s1, libstdc++6 (>= 14), libqt6core6t64 (>= 6.8), libqt6gui6, libqt6widgets6, qt6-qpa-plugins, libsqlite3-0, libzip5, python3 (>= 3.10)
Recommends: qt6-wayland
Homepage: https://github.com/sezercoder-bot/nova-core
Description: Analyze text and review local task history
EOF
install -Dm644 LICENSE "$root/usr/share/doc/$pkg/copyright"
install -Dm644 "desktop/$pkg.desktop" "$root/usr/share/applications/$pkg.desktop"
install -Dm644 "desktop/$pkg.svg" "$root/usr/share/icons/hicolor/scalable/apps/$pkg.svg"
install -Dm755 build/nova-desktop "$root/usr/lib/$pkg/$pkg"
install -Dm644 build/ask.py "$root/usr/lib/$pkg/ask.py"
ln -s "../lib/$pkg/$pkg" "$root/usr/bin/$pkg"
strip --strip-unneeded "$root/usr/lib/$pkg/$pkg"
dpkg-deb --root-owner-group --build "$root" "dist/${pkg}_${version}_$arch.deb"
