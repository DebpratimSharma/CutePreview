"""Build one offline Debian package from tested, separate CutePreview trees."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from identify import digest, known

version = "1.2.0"
output = Path(f"build/cute-preview_{version}_amd64.deb")
output.parent.mkdir(exist_ok=True)
variants = {rev: (name, sha) for name, rev, sha in known()}


def script(path, contents):
    path.write_text("#!/bin/sh\nset -eu\n" + contents)
    path.chmod(0o755)


def binary(src, dest):
    shutil.copyfile(src, dest)
    dest.chmod(0o755)
    subprocess.run(["strip", "--strip-unneeded", dest], check=True)


def assemble(root):
    control = root / "DEBIAN"
    app = root / "usr/lib/cute-preview"
    doc = root / "usr/share/doc/cute-preview"
    build = app / "build"
    for directory in [control, build, doc]:
        directory.mkdir(parents=True)
    (app / "data").mkdir()
    for name in ["cute-preview.desktop", "cute-preview.svg"]:
        shutil.copyfile(Path("data") / name, app / "data" / name)
    shutil.copyfile("packaging/apply.sh", app / "apply.sh")
    shutil.copyfile("LICENSE", doc / "copyright")
    shutil.copyfile("NOTICE.md", doc / "NOTICE.md")
    targets = []
    for path in sys.argv[1:]:
        tree = Path(path)
        subprocess.run(["sha256sum", "--quiet", "-c", "build/tested.sha256"], cwd=tree, check=True)
        for name in ("src", "data"):
            for file in Path(name).iterdir():
                if file.is_file() and digest(file) != digest(tree / file):
                    sys.exit(f"Stale build in {tree}: {file} differs")
        for file in ["dock.patch", "new-window.patch", "link.py"]:
            if digest(Path(file)) != digest(tree / file):
                sys.exit(f"Stale build in {tree}: {file} differs")
        work = tree / "build"
        fork, rev, _ = (work / "fork").read_text().splitlines()
        name, sha = variants.pop(rev)
        if f"{sha} cutefish-compositor" not in (work / "targets").read_text().splitlines():
            sys.exit(f"Build missing its expected target: {name}")
        targets.append(f"{sha} {name}\n")
        binary(work / "cutefish-compositor", build / name)
        if not (build / "cute-preview").exists():
            binary(work / "cute-preview", build / "cute-preview")
        for notice in (Path(fork) / "src").glob("LICENSE*"):
            dest = doc / ("LICENSE.cutefish" if notice.name == "LICENSE" else notice.name)
            if dest.exists() and digest(dest) != digest(notice):
                sys.exit(f"Conflicting notices for {notice.name}")
            shutil.copyfile(notice, dest)
    if variants:
        sys.exit(f"Missing tested variants: {list(variants.values())}")
    table = "".join(sorted(targets))
    (build / "targets").write_text(table)
    files = sorted(build.iterdir()) + sorted((app / "data").iterdir())
    (build / "tested.sha256").write_text("".join(f"{digest(f)}  {f.relative_to(app)}\n" for f in files))
    (control / "control").write_text(f"""Package: cute-preview
Version: {version}
Section: x11
Priority: optional
Architecture: amd64
Maintainer: Debpratim Sharma <116699235+DebpratimSharma@users.noreply.github.com>
Depends: cutefish-compositor, cutefish-toolkit, cutefish-framework, libc-bin
Homepage: https://github.com/DebpratimSharma/CutePreview
Description: Window previews and New Window for the Cutefish 1.0 dock
 Selects a matching stock or CustomRes compositor and saves a backup.
 Affects all users at next login. Remove the package to restore the backup.
""")
    # Validate before unpacking, including when upgrading a legacy installation.
    script(control / "preinst", """case "$1" in install|upgrade) ;; *) exit 0 ;; esac
set -- "${DPKG_ROOT:-}" check '""" + table + "'\n" + Path("packaging/apply.sh").read_text())
    for hook, action, operation in [("postinst", "configure", "install"), ("prerm", "remove", "remove")]:
        script(control / hook, f"""[ "$1" = {action} ] || exit 0
cd "${{DPKG_ROOT:-}}/usr/lib/cute-preview"
exec sh ./apply.sh "${{DPKG_ROOT:-}}" {operation}
""")
    subprocess.run(["dpkg-deb", "--root-owner-group", "-Zxz", "-z5", "--build", root, output], check=True)


with tempfile.TemporaryDirectory(dir="build") as staging:
    root = Path(staging) / "package"
    assemble(root)
print(f"{digest(output)}  {output.name}")
