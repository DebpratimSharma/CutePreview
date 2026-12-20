#!/bin/sh
# Use dpkg's alternate root and a private status database, without root access.
set -eu
export PATH="$PATH:/usr/sbin:/sbin"
[ "$(id -u)" != 0 ] || { echo 'Run these tests as a regular user.' >&2; exit 1; }
[ "$#" -ge 2 ] || { echo 'Usage: tests/deb.sh PACKAGE.deb ORIGINAL...' >&2; exit 1; }
deb=$(realpath "$1")
shift
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir -p "$root/var/lib/dpkg/info" "$root/usr/bin" "$root/usr/share"
for dependency in cutefish-compositor cutefish-toolkit cutefish-framework libc-bin; do
    touch "$root/var/lib/dpkg/info/$dependency.list"
    printf 'Package: %s\nStatus: install ok installed\nArchitecture: amd64\nVersion: 1.0\nMaintainer: Test <test@example.com>\nDescription: Test fixture\n\n' "$dependency"
done > "$root/var/lib/dpkg/status"
package() {
    fakeroot dpkg --root="$root" --log="$root/dpkg.log" --force-not-root --force-script-chrootless "$@"
}
binary=$root/usr/bin/cutefish-compositor
state=$root/var/lib/cute-preview
payload=$root/usr/lib/cute-preview
printf 'unsupported\n' > "$binary"
if package -i "$deb" > "$root/failure" 2>&1; then exit 1; fi
grep -q 'Unsupported Cutefish compositor' "$root/failure" || { cat "$root/failure"; exit 1; }
test ! -e "$state"
test ! -e "$payload"
for original do
    install -m755 "$original" "$binary"
    package -i "$deb"
    sha=$(sha256sum "$original" | cut -d' ' -f1)
    variant=$(awk -v digest="$sha" '$3 == digest {print $1}' packaging/targets)
    test -n "$variant"
    cmp "$binary" "$payload/build/$variant"
    cmp "$original" "$state/cutefish-compositor.original"
    cmp "$root/usr/local/bin/cute-preview" "$payload/build/cute-preview"
    package -i "$deb"
    cmp "$original" "$state/cutefish-compositor.original"
    package -r cute-preview
    cmp "$binary" "$original"
    test ! -e "$state"
    test ! -e "$payload"
    test ! -e "$root/usr/local/bin/cute-preview"
    test ! -e "$root/usr/share/applications/cute-preview.desktop"
    if [ "$variant" = customres-41ec9bb ]; then
        # Migrate from the initial single-compositor script, then restore.
        mkdir -m 700 "$state"
        cp "$original" "$state/cutefish-compositor.original"
        printf 'older CutePreview build\n' > "$binary"
        sha256sum "$binary" | cut -d' ' -f1 > "$state/installed.sha256"
        package -i "$deb"
        cmp "$binary" "$payload/build/$variant"
        package -r cute-preview
        cmp "$binary" "$original"
    fi
    echo "$variant package install, reinstall and removal passed."
done
