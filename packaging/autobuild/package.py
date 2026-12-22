"""Package the optional stock Cutefish rebuild service and local patch sources."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

here = Path("packaging/autobuild")
version = "1.1.0"
output = Path(f"build/cute-preview-autobuild_{version}_amd64.deb")
deps = ["cute-preview (>= 1.2.0)", "systemd", "init-system-helpers", "ca-certificates",
        "dbus-daemon", "libgl1-mesa-dri", "libegl-mesa0"]
deps.extend(Path("packaging/stock-deps").read_text().split())


def copy(source, dest, mode=0o644):
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, dest)
    dest.chmod(mode)


os.umask(0o022)
with tempfile.TemporaryDirectory(dir="build") as tmp:
    root = Path(tmp) / "package"
    control = root / "DEBIAN"
    app = root / "usr/lib/cute-preview-autobuild"
    units = root / "usr/lib/systemd/system"
    doc = root / "usr/share/doc/cute-preview-autobuild"
    for hook in ["postinst", "prerm", "postrm"]:
        copy(here / hook, control / hook, 0o755)
    copy(here / "triggers", control / "triggers")
    for suffix in ["service", "timer"]:
        name = f"cute-preview-rebuild.{suffix}"
        copy(here / name, units / name)
    for name in ["manager.py", "build.sh", "notify.py"]:
        copy(here / name, app / name)
    for pattern in ["Makefile", "dock.patch", "new-window.patch", "link.py", "src/*.cpp",
                    "src/*.h", "src/*.c", "data/cute-preview.*", "tests/core.c",
                    "tests/settings.cpp", "tests/dock.cpp", "tests/headless.sh",
                    "packaging/identify.py", "packaging/targets"]:
        for path in Path(".").glob(pattern):
            copy(path, app / "project" / path)
    copy("LICENSE", doc / "copyright")
    copy("NOTICE.md", doc / "NOTICE.md")
    copy("LICENSES/Cutefish-BSD-3-Clause.txt", doc / "LICENSES/Cutefish-BSD-3-Clause.txt")
    (control / "control").write_text(f"""Package: cute-preview-autobuild
Version: {version}
Architecture: amd64
Section: x11
Priority: optional
Maintainer: Debpratim Sharma <116699235+DebpratimSharma@users.noreply.github.com>
Depends: {', '.join(deps)}
Homepage: https://github.com/DebpratimSharma/CutePreview
Description: Rebuild CutePreview after stock Cutefish 1.0 nightly updates
 Downloads matching Cutefish sources from GitHub after compositor updates,
 builds and tests the bundled dock patches and refreshes the rollback copy.
 Shows native rebuild notifications in active Cutefish sessions.
 Requires systemd and network access. Affects all users at next login.
""")
    subprocess.run(["dpkg-deb", "--root-owner-group", "-Zxz", "--build", root, output], check=True)
print(f"{hashlib.sha256(output.read_bytes()).hexdigest()}  {output.name}")
