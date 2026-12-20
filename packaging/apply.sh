#!/bin/sh
# Shared by the portable installer and the Debian package maintainer scripts.
# The caller selects the installation root and changes to the payload folder.
set -eu
fail() { printf '%s\n' "$*" >&2; exit 1; }
digest() { sum=$(sha256sum "$1") || return 1; printf '%s\n' "${sum%% *}"; }

root=$1
action=$2
compositor=$root/usr/bin/cutefish-compositor
app=$root/usr/local/bin/cute-preview
icon=$root/usr/local/share/cute-preview/cute-preview.svg
desktop=$root/usr/share/applications/cute-preview.desktop
state=$root/var/lib/cute-preview
backup=$state/cutefish-compositor.original
record=$state/installed.sha256
pending=$state/pending.sha256
[ -f "$compositor" ] && [ ! -L "$compositor" ] || fail 'Expected /usr/bin/cutefish-compositor to be a regular file.'
current=$(digest "$compositor")
base=$current
existing=false
managed=true
if [ -e "$state" ] || [ -L "$state" ]; then
    [ -d "$state" ] && [ ! -L "$state" ] && [ -f "$backup" ] && [ ! -L "$backup" ] ||
        fail 'Original compositor backup missing. Nothing overwritten.'
    if [ -f "$state/original.sha256" ]; then
        base=$(cat "$state/original.sha256")
    else
        # The first, CustomRes-only installer did not store the original hash.
        base=ec8a06be38c6eafd232842e551955fc3c662d1d82e0ef2a98033db5222c771c9
    fi
    [ "$(digest "$backup")" = "$base" ] || fail 'Original backup changed. Nothing overwritten.'
    existing=true
    if [ "$current" != "$base" ] && [ "$current" != "$(cat "$record" 2>/dev/null || true)" ] &&
       [ "$current" != "$(cat "$pending" 2>/dev/null || true)" ]; then
        managed=false
    fi
fi

case "$action" in
install|check)
    "$managed" || fail 'Compositor updated separately. Remove CutePreview before reinstalling.'
    if [ "$action" = install ]; then
        sha256sum --quiet -c build/tested.sha256 || fail 'Package verification failed.'
        targets=$(cat build/targets)
    else
        targets=$3
    fi
    variant=$(printf '%s\n' "$targets" | awk -v hash="$base" '$1 == hash {print $2}')
    case "$variant" in
        ''|*[!a-z0-9-]*) fail "Unsupported Cutefish compositor ($base). Nothing overwritten." ;;
    esac
    if ! "$existing"; then
        for f in "$app" "$desktop" "$icon"; do
            if [ -e "$f" ] || [ -L "$f" ]; then fail "Already exists: $f"; fi
        done
    fi
    printf 'Detected %s.\n' "$variant"
    [ "$action" != check ] || exit 0
    source=build/$variant
    [ -x "$source" ] && [ -x build/cute-preview ] || fail 'Missing package binaries.'
    # Detect missing libraries and unresolved toolkit symbols before switching.
    for exe in "$source" build/cute-preview; do
        deps=$(LC_ALL=C ldd -r "$exe" 2>&1) || fail "$deps"
        case "$deps" in *'not found'*|*'undefined symbol'*) fail "$deps" ;; esac
    done
    ;;
remove)
    if ! "$existing"; then
        printf '%s\n' 'CutePreview is already uninstalled.'
        exit 0
    fi
    ;;
*) fail 'Invalid operation.' ;;
esac

tmp=$(mktemp "$root/usr/bin/.cute-preview.XXXXXXXX")
trap 'rm -f "$tmp"' EXIT
if [ "$action" = install ]; then
    install -m755 "$source" "$tmp"
    if ! "$existing"; then
        mkdir -p "$root/var/lib"
        first=$(mktemp -d "$root/var/lib/.cute-preview.XXXXXXXX")
        install -m755 "$compositor" "$first/cutefish-compositor.original"
        [ "$(digest "$first/cutefish-compositor.original")" = "$base" ] || fail 'Backup verification failed.'
        printf '%s\n' "$base" > "$first/original.sha256"
        mv -T "$first" "$state"
    elif [ -f "$pending" ] && [ "$current" = "$(cat "$pending")" ]; then
        mv -fT "$pending" "$record"
    fi
    install -Dm755 build/cute-preview "$app"
    install -Dm644 data/cute-preview.svg "$icon"
    install -Dm644 data/cute-preview.desktop "$desktop"
    digest "$tmp" > "$pending"
    [ "$(digest "$compositor")" = "$current" ] || fail 'Compositor changed during installation.'
    mv -fT "$tmp" "$compositor"
    mv -fT "$pending" "$record"
    printf '%s\n' 'Installed CutePreview. Sign out and back in to start it.'
else
    if ! "$managed"; then
        # A newer OS package wins. Save the old backup apart from active state.
        saved=$(mktemp "$root/var/lib/cute-preview.original.XXXXXXXX")
        mv -fT "$backup" "$saved"
        printf 'Kept the externally updated compositor. Previous backup saved at %s\n' "$saved"
    elif [ "$current" != "$base" ]; then
        install -m755 "$backup" "$tmp"
        [ "$(digest "$tmp")" = "$base" ] || fail 'Restore verification failed. Backup retained.'
        [ "$(digest "$compositor")" = "$current" ] || fail 'Compositor changed during removal.'
        mv -fT "$tmp" "$compositor"
    fi
    rm -f "$app" "$icon" "$desktop" "$record" "$pending" "$backup" "$state/original.sha256"
    rmdir "$state"
    rmdir "$(dirname "$icon")" 2>/dev/null || true
    printf '%s\n' 'Removed CutePreview. Sign out and back in to finish.'
fi
