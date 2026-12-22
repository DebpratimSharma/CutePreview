"""Run the privileged rebuild logic as an ordinary user in a disposable root."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "packaging/autobuild"))
import manager

STOCK = b"new stock compositor"
OLD = b"previous stock compositor"
PATCHED = b"previous patched compositor"
VERSION = "1.0~git20261221075056.8645efb-1+ci20261221105301"


class UpdateTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.state = self.root / manager.STATE
        self.binary = self.root / manager.COMPOSITOR
        self.app = self.root / manager.APP
        self.db = self.root / "var/lib/dpkg"
        self.out = self.root / manager.OUTPUT
        self.targets = self.root / "usr/lib/cute-preview/build/targets"
        for directory in [self.binary.parent, self.app.parent, self.state, self.db / "info",
                          self.out, self.targets.parent]:
            directory.mkdir(parents=True)
        (self.db / "lock").touch()
        self.targets.write_text(f"{manager.sha(OLD)} stock-previous\n")
        (self.state / manager.BACKUP).write_bytes(OLD)
        (self.state / "original.sha256").write_text(manager.sha(OLD))
        (self.state / "installed.sha256").write_text(manager.sha(PATCHED))
        self.app.write_bytes(b"previous app")
        self.stock(STOCK)

    def stock(self, data, version=VERSION):
        self.binary.write_bytes(data)
        checksum = hashlib.md5(data, usedforsecurity=False).hexdigest()
        (self.db / "info/cutefish-compositor.md5sums").write_text(f"{checksum}  {manager.COMPOSITOR}\n")
        with (self.db / "status").open("w") as status:
            for name in ["cutefish-compositor", "cutefish-toolkit", "cutefish-framework",
                         "cute-preview", "cute-preview-autobuild"]:
                status.write(f"Package: {name}\nStatus: install ok installed\nArchitecture: amd64\n"
                             f"Version: {version}\nMaintainer: Test <test@example.com>\nDescription: test\n\n")

    def artifacts(self):
        for name in [self.binary.name, self.app.name]:
            (self.out / name).write_bytes(Path("/bin/true").read_bytes())

    def test_upgrade_and_uninstall(self):
        self.assertEqual(manager.run("prepare", self.root), 0)
        self.assertEqual((self.root / manager.JOB).read_text().splitlines()[0], "8645efb")
        self.artifacts()
        manager.run("activate", self.root)
        self.assertEqual(self.binary.read_bytes(), Path("/bin/true").read_bytes())
        self.assertEqual((self.state / manager.BACKUP).read_bytes(), STOCK)
        self.assertEqual(manager.run("prepare", self.root), 1)
        subprocess.run(["sh", "packaging/apply.sh", self.root, "remove"], check=True)
        self.assertEqual(self.binary.read_bytes(), STOCK)
        self.assertFalse(self.state.exists())

    def test_no_update_or_customres(self):
        self.binary.write_bytes(PATCHED)
        self.assertFalse(manager.prepare(self.root))
        self.binary.write_bytes(STOCK)
        self.targets.write_text(f"{manager.sha(OLD)} customres-fork\n")
        self.assertFalse(manager.prepare(self.root))

    def test_changed_during_build(self):
        manager.prepare(self.root)
        self.artifacts()
        self.stock(STOCK, VERSION + ".1")
        with self.assertRaisesRegex(RuntimeError, "changed during build"):
            manager.activate(self.root)
        self.assertEqual(self.binary.read_bytes(), STOCK)
        self.assertEqual((self.state / manager.BACKUP).read_bytes(), OLD)

    def test_modified_binary_or_backup(self):
        self.binary.write_bytes(b"unmanaged build")
        with self.assertRaisesRegex(RuntimeError, "differs"):
            manager.prepare(self.root)
        self.stock(STOCK, "2.0")
        with self.assertRaisesRegex(RuntimeError, "Unsupported"):
            manager.prepare(self.root)
        (self.state / manager.BACKUP).write_bytes(b"broken")
        with self.assertRaisesRegex(RuntimeError, "Backup"):
            manager.prepare(self.root)

    def test_failed_build(self):
        manager.prepare(self.root)
        with self.assertRaises(FileNotFoundError):
            manager.activate(self.root)
        (self.out / self.binary.name).symlink_to("/bin/true")
        with self.assertRaises(OSError):
            manager.activate(self.root)
        self.assertEqual(self.binary.read_bytes(), STOCK)
        self.assertEqual(self.app.read_bytes(), b"previous app")
        self.assertEqual((self.state / manager.BACKUP).read_bytes(), OLD)


if __name__ == "__main__":
    unittest.main()
