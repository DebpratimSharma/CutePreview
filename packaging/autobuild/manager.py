"""Privileged steps only. Never run git, build scripts or generated binaries here."""
import ctypes
import fcntl
import hashlib
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile
import time

COMPOSITOR = "usr/bin/cutefish-compositor"
APP = "usr/local/bin/cute-preview"
STATE = "var/lib/cute-preview"
JOB = "run/cute-preview-job"
OUTPUT = "run/cute-preview-build"
BACKUP = "cutefish-compositor.original"


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def snapshot(root):
    state = root / STATE
    binary = root / COMPOSITOR
    require(state.is_dir() and not state.is_symlink(), "Missing CutePreview state")
    require(binary.is_file() and not binary.is_symlink(), "Expected regular compositor")
    data = binary.read_bytes()
    current = sha(data)
    installed = (state / "installed.sha256").read_text().strip()
    if current == installed:
        return None
    require(not (state / "pending.sha256").exists(), "Incomplete manual install")
    original = (state / "original.sha256").read_text().strip()
    require(sha((state / BACKUP).read_bytes()) == original, "Backup verification failed")
    targets = root / "usr/lib/cute-preview/build/targets"
    if any(line.startswith(original + " customres-") for line in targets.read_text().splitlines()):
        print("Leaving CustomRes under manual control.")
        return None

    db = root / "var/lib/dpkg"
    packages = subprocess.check_output([
        "dpkg-query", f"--admindir={db}", "-W",
        "-f=${Package} ${db:Status-Status} ${Architecture} ${Version}\\n",
        "cutefish-compositor", "cutefish-framework", "cutefish-toolkit", "cute-preview",
        "cute-preview-autobuild"
    ], text=True)
    versions = {}
    for row in packages.splitlines():
        name, status, arch, version = row.split()
        require(status == "installed" and arch in ("amd64", "all"), f"{name} is not ready")
        versions[name] = version
    match = re.fullmatch(r"1\.0~git[0-9]+\.([0-9a-f]{7,40})-.+", versions["cutefish-compositor"])
    require(match, "Unsupported Cutefish nightly version")
    # Use dpkg's local file manifest to distinguish stock updates from local replacements.
    manifest = (db / "info/cutefish-compositor.md5sums").read_text().splitlines()
    checksum = hashlib.md5(data, usedforsecurity=False).hexdigest()
    require(f"{checksum}  {COMPOSITOR}" in manifest, "Compositor differs from the stock package")
    return f"{match[1]}\n{current}\n{installed}\n{original}\n{packages}"


def prepare(root):
    job = root / JOB
    job.unlink(missing_ok=True)
    metadata = snapshot(root)
    if metadata is None:
        return False
    with job.open("x") as output:
        output.write(metadata)
    job.chmod(0o644)
    return True


def artifact(directory, name):
    fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=directory)
    with os.fdopen(fd, "rb") as stream:
        info = os.fstat(fd)
        require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and
                64 <= info.st_size <= 128 * 1024 * 1024, f"Invalid build output {name}")
        data = stream.read(info.st_size)
    require(len(data) == info.st_size and data.startswith(b"\x7fELF\x02\x01") and
            data[18:20] == b"\x3e\x00", f"Expected amd64 ELF for {name}")
    return data


def executable(path, data):
    path.write_bytes(data)
    path.chmod(0o755)


def exchange(first, second):
    # Keep the three rollback files together, even if interrupted during activation.
    libc = ctypes.CDLL(None, use_errno=True)
    at_fdcwd, rename_exchange = -100, 2
    if libc.renameat2(at_fdcwd, os.fsencode(first), at_fdcwd, os.fsencode(second), rename_exchange):
        error = ctypes.get_errno()
        raise OSError(error, os.strerror(error))


def activate(root):
    job = root / JOB
    metadata = job.read_text()
    binary, app, state = (root / path for path in (COMPOSITOR, APP, STATE))
    directory = os.open(root / OUTPUT, os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        patched = artifact(directory, binary.name)
        settings = artifact(directory, app.name)
    finally:
        os.close(directory)
    require(snapshot(root) == metadata, "Installation changed during build, discarding result")
    stock = binary.read_bytes()
    require(sha(stock) == metadata.splitlines()[1], "Stock executable changed")
    require(app.is_file() and not app.is_symlink(), "Missing CutePreview settings app")
    with (tempfile.TemporaryDirectory(dir=binary.parent) as bins,
          tempfile.TemporaryDirectory(dir=app.parent) as apps,
          tempfile.TemporaryDirectory(dir=state.parent) as staging):
        new = Path(staging)
        executable(new / BACKUP, stock)
        (new / "original.sha256").write_text(sha(stock) + "\n")
        (new / "installed.sha256").write_text(sha(patched) + "\n")
        executable(Path(bins) / binary.name, patched)
        executable(Path(apps) / app.name, settings)
        require(sha((new / BACKUP).read_bytes()) == sha(stock), "New backup verification failed")
        exchange(new, state)
        os.replace(Path(apps) / app.name, app)
        os.replace(Path(bins) / binary.name, binary)
    job.unlink()
    print("CutePreview rebuilt successfully. Sign out and back in to use it.")


def run(action, root=Path("/")):
    # The trigger runs inside dpkg. Wait for it to finish, then release its lock
    # while compiling. Recheck the entire snapshot under the lock at activation.
    with (root / "var/lib/dpkg/lock").open("r+") as lock:
        for attempt in range(181):
            try:
                fcntl.lockf(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                break
            except BlockingIOError:
                if attempt == 180:
                    raise
                time.sleep(1)
        if action == "prepare":
            if not prepare(root):
                return 1  # systemd ExecCondition skip
        elif action == "activate":
            activate(root)
        else:
            raise ValueError(action)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(run(sys.argv[1]))
    except Exception as error:
        print(f"CutePreview rebuild stopped: {error}", file=sys.stderr)
        sys.exit(255)
