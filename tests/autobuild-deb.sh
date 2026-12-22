#!/bin/sh
# Exercise the real dpkg trigger and rollback in a disposable package database.
set -eu
[ "$(id -u)" != 0 ] && [ "$#" = 5 ] || {
    echo "Run unprivileged: $0 CORE.deb ADDON.deb OLD_STOCK NEW_STOCK TESTED_OUTPUT_DIR" >&2
    exit 1
}
export PATH="$PATH:/usr/sbin:/sbin"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
root=$tmp/root
db=$root/var/lib/dpkg
stock=$tmp/stock
mkdir -p "$db/info" "$root/run/cute-preview-build" "$stock/DEBIAN" "$stock/usr/bin"
# Stand in for unrelated system packages. No compiler or service is installed here.
for name in cutefish-framework cutefish-toolkit libc-bin $(dpkg-deb -f "$2" Depends | tr ',' '\n' | awk 'NR>1 {print $1}'); do
    touch "$db/info/$name.list"
    printf 'Package: %s\nStatus: install ok installed\nVersion: 1.0\nArchitecture: amd64\nMaintainer: Test <test@example.com>\nDescription: fixture\n\n' "$name"
done >"$db/status"
package() {
    fakeroot dpkg --root="$root" --log="$tmp/log" --force-not-root --force-script-chrootless "$@"
}
upgrade() {
    printf 'Package: cutefish-compositor\nVersion: %s\nArchitecture: amd64\nMaintainer: Test <test@example.com>\nDescription: fixture\n' "$1" >"$stock/DEBIAN/control"
    install -m755 "$2" "$stock/usr/bin/cutefish-compositor"
    (cd "$stock" && md5sum usr/bin/cutefish-compositor >DEBIAN/md5sums)
    dpkg-deb --root-owner-group -Znone --build "$stock" "$tmp/stock.deb"
    package -i "$tmp/stock.deb"
}
step() {
    PYTHONPATH="$root/usr/lib/cute-preview-autobuild" python3 -B -c 'import manager, sys
from pathlib import Path
assert manager.run(sys.argv[2], Path(sys.argv[1])) == int(sys.argv[3])' "$root" "$1" "$2"
}
upgrade 0.9 "$3"
package -i "$1" "$2"
timer=$root/etc/systemd/system/timers.target.wants/cute-preview-rebuild.timer
test -L "$timer"
step prepare 1
upgrade 1.0~git20261221075056.8645efb-1+ci20261221105301 "$4"
grep ' trigproc cute-preview-autobuild' "$tmp/log"
step prepare 0
cp "$5/cute-preview" "$5/cutefish-compositor" "$root/run/cute-preview-build/"
step activate 0
cmp "$root/usr/bin/cutefish-compositor" "$5/cutefish-compositor"
cmp "$root/var/lib/cute-preview/cutefish-compositor.original" "$4"
step prepare 1
package -r cute-preview-autobuild
test ! -L "$timer"
cmp "$root/usr/bin/cutefish-compositor" "$5/cutefish-compositor"
package -r cute-preview
cmp "$root/usr/bin/cutefish-compositor" "$4"
test ! -e "$root/var/lib/cute-preview"
echo 'Compositor trigger, rebuild activation, add-on removal and latest stock restore passed.'
