#!/bin/sh
# Run only under dbus-run-session. The child never attaches to a display.
set -eu
runtime=$(mktemp -d "$PWD/build/headless.XXXXXXXX")
export HOME="$runtime" XDG_RUNTIME_DIR="$runtime" XDG_CONFIG_HOME="$runtime"
export XDG_DATA_HOME="$runtime/data" XDG_CACHE_HOME="$runtime/cache"
unset DISPLAY WAYLAND_SOCKET
export WAYLAND_DISPLAY=preview-test
build/cutefish-compositor --no-drm --no-xwayland --socket preview-test > build/headless.log 2>&1 &
child=$!
trap 'kill "$child" 2>/dev/null || true; wait "$child" || true; rm -rf "$runtime"' EXIT
for n in $(seq 1 60); do
    kill -0 "$child" || { cat build/headless.log; exit 1; }
    if [ -S "$runtime/preview-test" ]; then
        sleep 1
        kill -0 "$child"
        printf '%s\n' 'Isolated headless compositor started successfully.'
        exit 0
    fi
    sleep 0.1
done
cat build/headless.log
exit 1
