#!/bin/sh
# Optional source build for a stock Cutefish nightly, without replacing the desktop.
set -eu
cd "$(dirname "$0")"
[ "$(id -u)" != 0 ] || { echo 'Run as a regular user.' >&2; exit 1; }
case "$#:${1:-}" in
    0:) ;;
    1:--deps)
        sudo apt-get --no-remove install build-essential git cmake pkgconf patch python3 \
            desktop-file-utils gettext libgtest-dev libwayland-dev wayland-protocols \
            libdrm-dev libgbm-dev libegl-dev libgles-dev libxkbcommon-dev libinput-dev \
            libudev-dev libseat-dev libharfbuzz-dev libfreetype-dev libfontconfig-dev \
            libicu-dev libxcb1-dev libxcb-composite0-dev libxcb-xfixes0-dev libxcb-shape0-dev \
            libxcb-sync-dev libxcb-render0-dev libpam0g-dev libsystemd-dev libpipewire-0.3-dev \
            libglib2.0-dev
        ;;
    *) echo 'Usage: ./build-stock.sh [--deps]' >&2; exit 1 ;;
esac
version=$(dpkg-query -W -f='${Version}' cutefish-compositor)
rev=$(printf '%s\n' "$version" | sed -n 's/^1\.0~git[0-9]*\.\([0-9a-f]\{7,40\}\)-.*/\1/p')
[ -n "$rev" ] || { echo "Unrecognized stock package version: $version" >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
(
    cd "$work"
    apt-get download "cutefish-compositor=$version"
    dpkg-deb -x ./*.deb original
    cmp original/usr/bin/cutefish-compositor /usr/bin/cutefish-compositor || {
        echo 'This build is for an unmodified stock desktop. The installed compositor differs.' >&2
        exit 1
    }
    git clone --filter=blob:none --no-checkout https://github.com/cutefishos/cutefish-compositor.git src
    git -C src checkout --detach "$rev"
    cmake -G 'Unix Makefiles' -S src -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
    cmake --build build -j "${JOBS:-3}" --target cutefish-compositor
)
# Keep all intermediate objects separate from existing builds and personal forks.
mkdir "$work/project"
cp -r src tests packaging docs data *.patch *.sh Makefile link.py README.md NOTICE.md LICENSE LICENSES "$work/project/"
make -C "$work/project" FORK="$work" STOCK_DEB="$(realpath "$work"/*.deb)" package
cp "$work/project/build/CutePreview-Cutefish-1.0-amd64.tar.gz" "CutePreview-$rev.tar.gz"
printf 'Built CutePreview-%s.tar.gz. Extract it and run ./install.sh inside CutePreview.\n' "$rev"
