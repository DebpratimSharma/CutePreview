"""Send a short-lived rebuild alert through the logged-in user's Cutefish bus."""
import json
import os
import pwd
import subprocess
import sys

MESSAGES = {
    "start": ("Rebuilding CutePreview", "Wait for “CutePreview is ready” before restarting.", 8000),
    "ready": ("CutePreview is ready", "You can restart now, or sign out and back in to use previews.", 15000),
    "failed": ("CutePreview rebuild stopped", "Previews aren't ready yet. AutoBuild will retry.", 12000),
}


def loginctl(*args):
    return subprocess.check_output(
        ["/usr/bin/loginctl", "--no-pager", *args], text=True, timeout=3)


def desktops():
    users = set()
    for row in json.loads(loginctl("list-sessions", "--json=short")):
        if row.get("class") not in ("user", "user-early", "user-light"):
            continue
        try:
            info = loginctl("show-session", row["session"], "-p", "Active", "-p", "Remote",
                            "-p", "Desktop", "-p", "Type", "-p", "User")
        except subprocess.SubprocessError:
            continue  # The session may have ended since it was listed.
        fields = dict(line.split("=", 1) for line in info.splitlines())
        if (fields.get("Active") == "yes" and fields.get("Remote") == "no"
                and fields.get("Type") == "wayland"
                and "cutefish" in fields.get("Desktop", "").lower().split(":")
                and fields.get("User") == str(row["uid"]) and row["uid"] > 0):
            users.add(row["uid"])
    return users


def send(uid, event):
    title, body, duration = MESSAGES[event]
    # Drop all system credentials before connecting to the user's socket.
    subprocess.run([
        "/usr/bin/busctl", f"--address=unix:path=/run/user/{uid}/bus",
        "--auto-start=no", "--timeout=2s", "--quiet", "call",
        "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
        "org.freedesktop.Notifications", "Notify", "susssasa{sv}i", "CutePreview", "0",
        "/usr/local/share/cute-preview/cute-preview.svg", title, body,
        "0", "1", "desktop-entry", "s", "cute-preview", str(duration),
    ], user=uid, group=pwd.getpwuid(uid).pw_gid, extra_groups=[], env={"LANG": "C.UTF-8"},
        check=True, timeout=3)


def notify(event):
    # ExecStopPost also runs after successful jobs and skipped timer checks.
    if event == "failed" and os.environ.get("SERVICE_RESULT") in (None, "success", "exec-condition"):
        return
    for uid in desktops():
        try:
            send(uid, event)
        except (KeyError, OSError, subprocess.SubprocessError) as error:
            print(f"Could not notify user {uid}: {error}", file=sys.stderr)


if __name__ == "__main__":
    notify(sys.argv[1])
