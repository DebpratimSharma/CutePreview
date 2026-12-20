#!/bin/sh
set -eu
cd "$(dirname "$0")"
case "$#:${1:-}" in
    0:) exec ./install.sh remove ;;
    2:--stage) exec ./install.sh --stage "$2" remove ;;
    *) printf '%s\n' 'Usage: sudo ./uninstall.sh' >&2; exit 1 ;;
esac
