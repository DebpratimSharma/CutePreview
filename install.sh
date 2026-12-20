#!/bin/sh
# Fresh install, idempotent upgrade, or restore. Never restart a live desktop.
set -eu
cd "$(dirname "$0")"
fail() { printf '%s\n' "$*" >&2; exit 1; }
digest() { sum=$(sha256sum "$1") || return 1; printf '%s\n' "${sum%% *}"; }

root=
if [ "${1:-}" = --stage ]; then
    [ "$#" -ge 2 ] || fail 'Usage: ./install.sh --stage DIR [install|remove]'
    root=$(realpath -e "$2")
    [ "$root" != / ] && [ -d "$root" ] || fail 'A staging folder is required.'
    shift 2
else
    [ "$(id -u)" -eq 0 ] || fail 'Run sudo ./install.sh or sudo ./uninstall.sh'
fi
[ "$#" -le 1 ] || fail 'Choose install or remove.'
base=ec8a06be38c6eafd232842e551955fc3c662d1d82e0ef2a98033db5222c771c9
compositor=$root/usr/bin/cutefish-compositor
app=$root/usr/local/bin/cute-preview
icon=$root/usr/local/share/cute-preview/cute-preview.svg
desktop=$root/usr/share/applications/cute-preview.desktop
state=$root/var/lib/cute-preview
backup=$state/cutefish-compositor.original
record=$state/installed.sha256
pending=$state/pending.sha256
[ -f "$compositor" ] && [ ! -L "$compositor" ] || fail 'Expected a regular Cutefish compositor binary.'
current=$(digest "$compositor")

# Preserve the first backup even when upgrading an earlier release.
existing=false
if [ -e "$state" ] || [ -L "$state" ]; then
    [ -d "$state" ] && [ ! -L "$state" ] && [ -f "$backup" ] && [ "$(digest "$backup")" = "$base" ] ||
        fail 'Original compositor backup missing or changed. Nothing overwritten.'
    existing=true
    # A power loss between the two atomic renames may leave the new hash pending.
    if [ "$current" != "$base" ] && [ "$current" != "$(cat "$record" 2>/dev/null || true)" ] &&
       [ "$current" != "$(cat "$pending" 2>/dev/null || true)" ]; then
        fail 'Compositor changed outside CutePreview. Nothing overwritten. Backup retained.'
    fi
elif [ "$current" != "$base" ]; then
    fail 'The system compositor differs from the supported build. Nothing overwritten.'
fi

tmp=$(mktemp "$root/usr/bin/.cute-preview.XXXXXXXX")
trap 'rm -f "$tmp"' EXIT
case "${1:-install}" in
install)
    [ -x build/cute-preview ] && [ -x build/cutefish-compositor ] || fail 'Build missing. Run make test first.'
    sha256sum -c build/tested.sha256 || fail 'Package verification failed. Rebuild or extract the package again.'
    install -m755 build/cutefish-compositor "$tmp"
    if [ "$existing" = false ]; then
        for f in "$app" "$desktop" "$icon"; do
            if [ -e "$f" ] || [ -L "$f" ]; then fail "Already exists: $f"; fi
        done
        mkdir -p "$root/var/lib"
        mkdir -m 700 "$state"
        install -m755 "$compositor" "$backup"
        [ "$(digest "$backup")" = "$base" ] || fail 'Backup verification failed.'
    elif [ -f "$pending" ] && [ "$current" = "$(cat "$pending")" ]; then
        mv -fT "$pending" "$record"
    fi
    install -Dm755 build/cute-preview "$app"
    install -Dm644 data/cute-preview.svg "$icon"
    install -Dm644 data/cute-preview.desktop "$desktop"
    digest "$tmp" > "$pending"
    mv -fT "$tmp" "$compositor"
    mv -fT "$pending" "$record"
    printf '%s\n' 'Installed Dock Previews and New Window. Sign out and back in to start them.'
    ;;
remove)
    if [ "$existing" = false ]; then
        printf '%s\n' 'CutePreview is already uninstalled.'
        exit 0
    fi
    if [ "$current" != "$base" ]; then
        install -m755 "$backup" "$tmp"
        [ "$(digest "$tmp")" = "$base" ] || fail 'Restore verification failed. Backup retained.'
        mv -fT "$tmp" "$compositor"
    fi
    rm -f "$app" "$icon" "$desktop" "$record" "$pending" "$backup"
    rmdir "$state"
    rmdir "$(dirname "$icon")" 2>/dev/null || true
    printf '%s\n' 'Original compositor restored. Sign out and back in to finish.'
    ;;
*) fail 'Choose install or remove.' ;;
esac
