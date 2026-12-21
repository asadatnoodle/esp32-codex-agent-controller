"""Optional Codex PermissionRequest hook. Silence leaves the normal prompt in place."""
import argparse
import json
import os
from pathlib import Path
import re
import socket
import sys
import time
from uuid import UUID

# One opt-in command in one trusted working directory. Never abbreviate an action.
COMMAND = re.compile(r"[A-Za-z0-9_-]+(?: [A-Za-z0-9_-]+)*")
WAIT = 40


def eligible(event, cwd, command):
    if not isinstance(event, dict) or event.get("hook_event_name") != "PermissionRequest":
        return False
    tool = event.get("tool_input")
    return (event.get("tool_name") == "Bash" and event.get("cwd") == cwd
            and isinstance(tool, dict) and set(tool) <= {"command", "description"}
            and tool.get("command") == command and len(command) <= 14
            and COMMAND.fullmatch(command) is not None)


def address():
    folder = Path.home()/".codex"/"esp32-dial"
    folder.mkdir(mode=0o700, exist_ok=True)
    st = folder.lstat()
    if folder.is_symlink() or st.st_uid != os.getuid() or st.st_mode & 0o077:
        raise OSError("Expected a private dial directory")
    return str(folder/"permission.sock")


def request(event, cwd, command, path):
    if not eligible(event, cwd, command):
        return None
    ident = str(UUID(event["session_id"]))
    with socket.socket(socket.AF_UNIX) as sock:
        sock.settimeout(WAIT+2)
        sock.connect(path)
        sock.sendall(json.dumps([ident, cwd, command]).encode()+b"\n")
        decision = sock.recv(32)
        if decision not in (b"allow\n", b"deny\n"):
            return None
        sock.sendall(b"received\n")
        return {"hookSpecificOutput": {"hookEventName": "PermissionRequest",
                "decision": {"behavior": decision.decode().strip()}}}


class Inbox:
    """Each waiting hook owns a fresh connection. There is no saved decision."""
    def __init__(self, cwd, command, path):
        self.cwd, self.command, self.path = cwd, command, path
        self.pending = {}
        self.server = socket.socket(socket.AF_UNIX)
        self.server.bind(path)
        self.server.listen(8)
        self.server.setblocking(False)

    def poll(self, active):
        for ident, (client, expiry) in list(self.pending.items()):
            if ident not in active or time.monotonic() >= expiry:
                self.finish(ident, "pass")
        try:
            client, _ = self.server.accept()
        except BlockingIOError:
            return
        client.settimeout(.3)
        try:
            with client.makefile("rb") as incoming:
                ident, cwd, command = json.loads(incoming.readline(2048))
            if (cwd == self.cwd and command == self.command and ident in active
                    and ident not in self.pending and str(UUID(ident)) == ident):
                self.pending[ident] = (client, time.monotonic()+WAIT)
                return
        except (ValueError, TypeError, AttributeError, OSError):
            pass
        client.close()

    def finish(self, ident, decision):
        entry = self.pending.pop(ident, None)
        if not entry:
            return False
        client, expiry = entry
        with client:
            if decision not in ("allow", "deny") or time.monotonic() >= expiry:
                return False
            try:
                client.sendall(decision.encode()+b"\n")
                return client.recv(32) == b"received\n"
            except OSError:
                return False

    def close(self):
        for ident in list(self.pending):
            self.finish(ident, "pass")
        self.server.close()
        Path(self.path).unlink(missing_ok=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cwd", required=True)
    parser.add_argument("--command", required=True)
    args = parser.parse_args()
    try:
        result = request(json.load(sys.stdin), str(Path(args.cwd).resolve()), args.command, address())
        if result:
            print(json.dumps(result))
    except (ValueError, TypeError, AttributeError, KeyError, OSError):
        pass
