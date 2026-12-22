"""Run the privileged rebuild logic as an ordinary user in a disposable root."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "packaging/autobuild"))
import manager
import notify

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


class NotificationTest(unittest.TestCase):
    def test_active_cutefish_desktops_only(self):
        sessions = [{"class": "user", "session": str(i), "uid": uid}
                    for i, uid in enumerate([1000, 1000, 1001, 1002, 1003, 1004])]
        info = "User={}\nActive=yes\nRemote=no\nType=wayland\nDesktop=Cutefish"
        with mock.patch.object(notify, "loginctl", side_effect=[
            json.dumps(sessions), info.format(1000), info.format(1000),
            info.format(1001).replace("Active=yes", "Active=no"),
            info.format(1002).replace("Remote=no", "Remote=yes"),
            info.format(1003).replace("Cutefish", "Other"),
            subprocess.CalledProcessError(1, "loginctl")
        ]):
            self.assertEqual(notify.desktops(), {1000})

    @mock.patch.object(notify, "send")
    @mock.patch.object(notify, "desktops", return_value={1000})
    def test_failure_only_after_unsuccessful_service(self, desktops, send):
        for result in ["success", "exec-condition"]:
            with mock.patch.dict(os.environ, SERVICE_RESULT=result):
                notify.notify("failed")
        desktops.assert_not_called()
        with mock.patch.dict(os.environ, SERVICE_RESULT="exit-code"):
            notify.notify("failed")
        send.assert_called_once_with(1000, "failed")

    @mock.patch.object(notify.subprocess, "run")
    @mock.patch.object(notify.pwd, "getpwuid", return_value=mock.Mock(pw_gid=1001))
    def test_user_bus_and_icon(self, account, run):
        for event in ("start", "ready", "failed"):
            notify.send(1000, event)
            args, options = run.call_args
            self.assertIn("--address=unix:path=/run/user/1000/bus", args[0])
            self.assertIn("org.freedesktop.Notifications", args[0])
            self.assertIn("/usr/local/share/cute-preview/cute-preview.svg", args[0])
            self.assertIn(notify.MESSAGES[event][0], args[0])
            self.assertEqual((options["user"], options["group"], options["extra_groups"]),
                             (1000, 1001, []))

    @mock.patch.object(notify, "desktops", return_value=[1000, 1001])
    @mock.patch.object(notify, "send", side_effect=[OSError("offline"), None])
    def test_unreachable_session_does_not_block_others(self, send, desktops):
        with mock.patch("sys.stderr"):
            notify.notify("ready")
        self.assertEqual(send.call_args_list, [mock.call(1000, "ready"), mock.call(1001, "ready")])


if __name__ == "__main__":
    unittest.main()
