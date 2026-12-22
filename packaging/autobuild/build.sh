#!/bin/sh
# systemd runs this step as an unprivileged, transient user.
set -eu
[ "$(id -u)" != 0 ] || exit 1
job=$1
out=$2
project=$3
rev=$(head -n1 "$job")
case "$rev" in ''|*[!0-9a-f]*) exit 1 ;; esac
[ "${#rev}" -ge 7 ] && [ "${#rev}" -le 40 ] || exit 1
work=$(mktemp -d /var/tmp/cp.XXXXXXXX)
trap 'rm -rf "$work"' EXIT
cd "$work"
export HOME="$work" XDG_RUNTIME_DIR="$work" GIT_TERMINAL_PROMPT=0
export LIBGL_ALWAYS_SOFTWARE=1 __EGL_VENDOR_LIBRARY_FILENAMES=/usr/share/glvnd/egl_vendor.d/50_mesa.json
echo "Building CutePreview for stock Cutefish $rev"
git clone --quiet --filter=blob:none --no-checkout https://github.com/cutefishos/cutefish-compositor.git src
commit=$(git -C src rev-parse --verify "$rev^{commit}")
case "$commit" in "$rev"*) ;; *) echo 'Revision mismatch' >&2; exit 1 ;; esac
git -C src merge-base --is-ancestor "$commit" origin/HEAD
git -C src checkout --quiet --detach "$commit"
cmake -G 'Unix Makefiles' -S src -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build --parallel "${JOBS:-3}" --target cutefish-compositor
cp -R "$project" project
cd project
make FORK="$work" check
strip --strip-unneeded build/cutefish-compositor build/cute-preview
for binary in build/cutefish-compositor build/cute-preview; do
    result=$(LC_ALL=C ldd -r "$binary" 2>&1)
    case "$result" in *'not found'*|*'undefined symbol'*) echo "$result" >&2; exit 1 ;; esac
done
dbus-run-session -- sh tests/headless.sh
install -m 755 build/cutefish-compositor build/cute-preview "$out/"
