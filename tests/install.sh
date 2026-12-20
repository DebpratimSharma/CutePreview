#!/bin/sh
set -eu
stage=$(mktemp -d "$PWD/build/stage.XXXXXXXX")
trap 'rm -rf "$stage"' EXIT
binary=$stage/usr/bin/cutefish-compositor
state=$stage/var/lib/cute-preview
backup=$state/cutefish-compositor.original
original=$1
install -Dm755 "$original" "$binary"

./install.sh --stage "$stage"
cmp "$backup" "$original"
cmp "$binary" build/cutefish-compositor
cmp "$stage/usr/local/bin/cute-preview" build/cute-preview
cmp "$stage/usr/share/applications/cute-preview.desktop" data/cute-preview.desktop
cmp "$stage/usr/local/share/cute-preview/cute-preview.svg" data/cute-preview.svg

# Simulate the previous installer, which stored the digest in installed.sha256.
install -m755 /usr/bin/cutefish-compositor "$binary"
if cmp -s "$original" "$binary" || cmp -s build/cutefish-compositor "$binary"; then
    printf 'previous build\n' >> "$binary"
fi
sha256sum "$binary" | cut -d' ' -f1 > "$state/installed.sha256"
./install.sh --stage "$stage" install
cmp "$binary" build/cutefish-compositor
cmp "$backup" "$original"
./install.sh --stage "$stage"
cmp "$backup" "$original"

# An unrelated system upgrade must never be replaced by either operation.
printf 'unmanaged update\n' > "$binary"
if ./install.sh --stage "$stage" 2>/dev/null; then exit 1; fi
if ./uninstall.sh --stage "$stage" 2>/dev/null; then exit 1; fi
grep -q 'unmanaged update' "$binary"
cmp "$backup" "$original"
install -m755 build/cutefish-compositor "$binary"
./uninstall.sh --stage "$stage"
cmp "$binary" "$original"
test ! -e "$state"
test ! -f "$stage/usr/local/bin/cute-preview"
test ! -f "$stage/usr/share/applications/cute-preview.desktop"
test ! -f "$stage/usr/local/share/cute-preview/cute-preview.svg"
./uninstall.sh --stage "$stage"
printf '%s\n' 'Staged install, upgrade and byte-for-byte rollback passed.'
