#!/bin/sh
set -eu
cd "$(dirname "$0")"
usage() { echo 'Usage: ./install.sh [install|remove]' >&2; exit 1; }

# Tests never invoke sudo, APT or any download.
if [ "${1:-}" = --stage ]; then
    [ "$#" -ge 2 ] && [ "$#" -le 3 ] || usage
    root=$(realpath -e "$2")
    [ "$root" != / ] && [ -d "$root" ] || usage
    case "${3:-install}" in install|remove) exec sh packaging/apply.sh "$root" "${3:-install}" ;; *) usage ;; esac
fi

[ "$#" -le 1 ] || usage
action=${1:-install}
pkg=cute-preview_1.2.0_amd64.deb
case "$action" in install|remove) ;; *) usage ;; esac
as_root() {
    if [ "$(id -u)" = 0 ]; then "$@"; else sudo "$@"; fi
}
if [ "$action" = remove ]; then
    if [ "$(dpkg-query -W -f='${db:Status-Status}' cute-preview 2>/dev/null || true)" = installed ]; then
        as_root apt-get remove cute-preview
    else
        as_root sh packaging/apply.sh '' remove
    fi
elif [ -f build/targets ] && [ ! -f "build/$pkg" ]; then
    as_root sh packaging/apply.sh '' install
else
    # Source checkouts can use the published, checksum-pinned package.
    dir=$(mktemp -d)
    trap 'rm -f "$dir/$pkg"; rmdir "$dir"' EXIT
    if [ -f "$pkg" ]; then
        cp "$pkg" "$dir/$pkg"
    elif [ -f "build/$pkg" ]; then
        cp "build/$pkg" "$dir/$pkg"
    else
        url="https://github.com/DebpratimSharma/CutePreview/raw/refs/tags/v1.2.0/$pkg"
        if command -v curl >/dev/null 2>&1; then
            curl --proto '=https' --proto-redir '=https' -fLsS --retry 2 -o "$dir/$pkg" "$url"
        else
            wget --https-only -O "$dir/$pkg" "$url"
        fi
    fi
    (cd "$dir" && sha256sum -c -) <packaging/release.sha256
    as_root apt-get install --reinstall "$dir/$pkg"
fi
