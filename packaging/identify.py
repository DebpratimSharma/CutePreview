"""Bind a local build to its own upstream executable and any known distribution build."""
import hashlib
import os
import re
import tempfile
from pathlib import Path
import subprocess
import sys


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def revision(tree):
    return subprocess.check_output(["git", "-C", tree / "src", "rev-parse", "HEAD"], text=True).strip()


def known():
    for row in Path("packaging/targets").read_text().splitlines():
        name, commit, sha = row.split()
        yield name, commit, sha


def stock_digest(deb, commit):
    def field(key):
        return subprocess.check_output(["dpkg-deb", "-f", deb, key], text=True).strip()

    match = re.match(r"1\.0~git[0-9]+\.([0-9a-f]{7,40})-", field("Version"))
    if (field("Package") != "cutefish-compositor" or field("Architecture") != "amd64"
            or not match or not commit.startswith(match.group(1))):
        sys.exit("Stock package does not match the selected compositor source.")
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["dpkg-deb", "-x", deb, tmp], check=True)
        return digest(Path(tmp) / "usr/bin/cutefish-compositor")


if __name__ == "__main__":
    tree = Path(sys.argv[1]).resolve()
    base = tree / "build/cutefish-compositor"
    fingerprint = Path("build/fork")
    rev = revision(tree)
    identity = f"{tree}\n{rev}\n{digest(base)}\n"
    if fingerprint.exists() and fingerprint.read_text() != identity:
        sys.exit("Compositor build changed. Run make clean before switching builds.")
    if not fingerprint.exists():
        fingerprint.write_text(identity)
    hashes = {digest(base)}
    for _, commit, sha in known():
        if commit == rev:
            hashes.add(sha)
    if os.environ.get("STOCK_DEB"):
        hashes.add(stock_digest(os.environ["STOCK_DEB"], rev))
    Path("build/targets").write_text("".join(f"{sha} cutefish-compositor\n" for sha in sorted(hashes)))
