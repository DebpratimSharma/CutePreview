#!/bin/sh
set -eu
stage=$(mktemp -d "$PWD/build/stage.XXXXXXXX")
trap 'rm -rf "$stage"' EXIT
binary=$stage/usr/bin/cutefish-compositor
state=$stage/var/lib/cute-preview
backup=$state/cutefish-compositor.original
original=$1
patched=${2:-build/cutefish-compositor}
refuse() {
    if "$@" >/dev/null 2>&1; then echo "Unexpected success: $*" >&2; exit 1; fi
}

# Unknown executables, including modified copies, must never be adopted.
install -Dm755 "$original" "$binary"
printf 'unknown\n' >> "$binary"
refuse ./install.sh --stage "$stage"
test ! -e "$state"
install -m755 "$original" "$binary"
./install.sh --stage "$stage"
cmp "$backup" "$original"
cmp "$binary" "$patched"
cmp "$stage/usr/local/bin/cute-preview" build/cute-preview
cmp "$stage/usr/share/applications/cute-preview.desktop" data/cute-preview.desktop
cmp "$stage/usr/local/share/cute-preview/cute-preview.svg" data/cute-preview.svg

printf 'corrupt\n' >> "$backup"
refuse ./install.sh --stage "$stage"
refuse ./uninstall.sh --stage "$stage"
cmp "$binary" "$patched"
install -m755 "$original" "$backup"

# Upgrade a previously recorded installation. The first version tracked only
# the installed hash and accepted one specific CustomRes base.
if grep -q '^ec8a06be38c6eafd232842e551955fc3c662d1d82e0ef2a98033db5222c771c9$' "$state/original.sha256"; then
    rm "$state/original.sha256"
fi
printf 'previous build\n' >> "$binary"
sha256sum "$binary" | cut -d' ' -f1 > "$state/installed.sha256"
./install.sh --stage "$stage" install
cmp "$binary" "$patched"
mv "$state/installed.sha256" "$state/pending.sha256"
./install.sh --stage "$stage"
cmp "$backup" "$original"

./uninstall.sh --stage "$stage"
cmp "$binary" "$original"
test ! -e "$state"
test ! -f "$stage/usr/local/bin/cute-preview"
test ! -f "$stage/usr/share/applications/cute-preview.desktop"
test ! -f "$stage/usr/local/share/cute-preview/cute-preview.svg"
./uninstall.sh --stage "$stage"

# Keep an external update, save the old backup and remove the app cleanly.
./install.sh --stage "$stage"
printf 'unmanaged update\n' > "$binary"
refuse ./install.sh --stage "$stage"
./uninstall.sh --stage "$stage"
grep -q 'unmanaged update' "$binary"
cmp "$stage"/var/lib/cute-preview.original.* "$original"
test ! -e "$state"
printf '%s\n' 'Staged installation, upgrade, rollback and external replacement passed.'
