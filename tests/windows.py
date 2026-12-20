"""Check real Cutefish client launch behavior in a disposable Wayland session."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

project = Path(__file__).resolve().parents[1]
service = "org.cutefish.WindowDebug1"


def windows():
    result = subprocess.check_output([
        "busctl", "--address=" + os.environ["DBUS_SESSION_BUS_ADDRESS"], "--json=short",
        "call", service, "/org/cutefish/WindowDebug1", service, "ListWindows",
    ])
    return [w for w in json.loads(json.loads(result)["data"][0]) if not w["popup"]]


def wait_for(check):
    for _ in range(60):
        if check():
            return
        time.sleep(.1)
    raise RuntimeError("Test windows did not appear in the headless session")


with tempfile.TemporaryDirectory(dir=project / "build") as runtime:
    env = dict(os.environ, HOME=runtime, XDG_RUNTIME_DIR=runtime, XDG_CONFIG_HOME=runtime,
               XDG_DATA_HOME=runtime + "/data", XDG_CACHE_HOME=runtime + "/cache",
               WAYLAND_DISPLAY="window-test", LIBGL_ALWAYS_SOFTWARE="1")
    for key in ("WAYLAND_SOCKET", "DISPLAY", "XDG_ACTIVATION_TOKEN"):
        env.pop(key, None)
    processes = []

    def launch(*args):
        processes.append(subprocess.Popen(args, env=env, cwd=runtime))

    try:
        launch(project / "build/cutefish-compositor", "--no-drm", "--no-xwayland",
               "--socket", env["WAYLAND_DISPLAY"])
        wait_for(lambda: (Path(runtime) / env["WAYLAND_DISPLAY"]).is_socket())
        for app, flags in [("cutefish-text-editor", ["--new-window"]), ("cutefish-terminal", []),
                           ("cutefish-filemanager", [])]:
            def ids():
                return {w["id"] for w in windows() if w["appId"] == app}
            launch(app)
            wait_for(lambda: len(ids()) == 1)
            original = ids()
            launch(app, *flags)
            wait_for(lambda: len(ids()) == 2 and original < ids())
            print(app, "opened a second window and kept the first.")
    finally:
        for process in reversed(processes):
            if process.poll() is None:
                process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
