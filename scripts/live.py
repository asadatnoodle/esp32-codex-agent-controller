"""Read local Codex Desktop activity. Send a live agent list and eye states over USB."""
import argparse
from dataclasses import dataclass, field
from datetime import datetime
import json
import os
from pathlib import Path
import sqlite3
import re
import secrets
import unicodedata
import time

if __package__:
    from .bridge import open_known
    from .permission import Inbox, COMMAND, address
else:
    from bridge import open_known
    from permission import Inbox, COMMAND, address

import serial
from serial.tools.list_ports import comports

# Order is the wire contract with eyes::Phase.
PHASES = ("idle", "thinking", "working", "review", "blocked", "finished", "stopped")
STALE = 20 * 60
TAIL = 2 * 1024 * 1024


def label(value, size):
    # The round display font is ASCII. Never send tabs, controls, paths or links.
    raw = str(value or "").replace("…", "...").replace("’", "'").replace("–", "-").replace("—", "-")
    raw = re.sub(r'https?://\S+|(?:^|\s)/\S+|\S+@\S+|[A-Za-z0-9_-]{32,}', ' ... ', raw)
    raw = unicodedata.normalize("NFKD", raw).encode("ascii", "ignore").decode()
    raw = " ".join(re.sub(r"[^ -~]", " ", raw).split())
    return raw if len(raw) <= size else raw[:size-3].rstrip()+"..."


@dataclass(frozen=True)
class Agent:
    ident: str
    project: str
    title: str
    phase: str
    activity: str


@dataclass
class Turn:
    active: bool = False
    last: float = 0
    tools: set = field(default_factory=set)
    waiting: set = field(default_factory=set)
    working_until: float = 0
    result: str = ""
    result_until: float = 0

    summary: str = ""
    action: str = ""
    reason: str = ""

    def describe(self, phase):
        if phase == "review":
            return self.reason or "Input requested in Codex"
        if phase == "blocked":
            return "Check the error in Codex"
        return self.summary or self.action or {
            "working": "Using a tool", "thinking": "Working on this chat",
            "finished": "Turn finished", "stopped": "Turn interrupted",
        }.get(phase, "No recent activity")

    def event(self, record):
        # Only read the public progress label. Never format raw commands, reasoning or chat messages.
        p = record.get("payload")
        if not isinstance(p, dict):
            return
        kind, event = record.get("type"), p.get("type")
        if kind not in ("event_msg", "response_item"):
            return
        stamp = datetime.fromisoformat(record["timestamp"]).timestamp()
        if kind == "event_msg" and event == "task_started":
            self.__init__()
            self.active = True
        elif kind == "event_msg" and event in ("task_complete", "turn_aborted", "task_failed", "turn_failed"):
            self.active = False
            self.tools.clear()
            self.waiting.clear()
            self.result = {"task_complete": "finished", "turn_aborted": "stopped"}.get(event, "blocked")
            self.result_until = stamp + 4
            return
        elif not self.active:
            # A new observer can attach in the middle of a very large turn.
            if self.result or not (kind == "response_item" and event in
                    ("function_call", "custom_tool_call", "reasoning")):
                return
            self.active = True
        self.last = stamp
        call = p.get("call_id")
        if kind == "event_msg" and event == "item_completed":
            item = p.get("item") or {}
            item_type = item.get("type")
            if item_type == "McpToolCall" and item.get("tool") == "update_running_summary":
                args = item.get("arguments") or {}
                labels = args.get("labels") if isinstance(args, dict) else None
                if isinstance(labels, list) and len(labels) in (2, 3) and all(isinstance(x, str) for x in labels):
                    self.summary = label(" ".join(labels[::2]), 108)
            elif item_type in ("FileChange", "CommandExecution", "ImageView", "WebSearch"):
                self.action = {"FileChange":"Editing files", "CommandExecution":"Running commands",
                               "ImageView":"Inspecting an image", "WebSearch":"Searching the web"}[item_type]
        if kind == "response_item":
            if event in ("function_call", "custom_tool_call"):
                name = p.get("name")
                if name == "request_user_input_async":
                    self.reason = "Question from Codex"
                    self.waiting.add("async")
                elif name == "request_user_input":
                    self.reason = "Reply needed in Codex"
                    self.waiting.add(call)
                else:
                    self.tools.add(call)
                    self.working_until = stamp + 2
            elif event in ("function_call_output", "custom_tool_call_output"):
                if call in self.tools:
                    self.working_until = stamp + 1.6
                self.tools.discard(call)
                self.waiting.discard(call)
            elif event == "message" and p.get("role") == "user":
                self.waiting.discard("async")
        elif event in ("exec_approval_request", "apply_patch_approval_request", "request_user_input"):
            self.reason = {"exec_approval_request": "Command approval needed",
                           "apply_patch_approval_request": "File edit approval needed"}.get(event, "Reply needed in Codex")
            self.waiting.add(call or "approval")
        elif event in ("exec_approval_response", "apply_patch_approval_response", "request_user_input_response"):
            self.waiting.discard(call or "approval")
        elif event == "error":
            self.result, self.result_until = "blocked", stamp + 4

    def phase(self, now):
        if self.active and now - self.last < STALE:
            if self.waiting:
                return "review"
            if self.result == "blocked" and self.result_until > now:
                return "blocked"
            return "working" if self.tools or self.working_until > now else "thinking"
        return self.result if self.result_until > now else "idle"


class Session:
    def __init__(self, path):
        self.path = path
        self.inode = self.offset = 0
        self.turn = Turn()

    def poll(self):
        info = self.path.stat()
        if info.st_ino != self.inode or info.st_size < self.offset:
            self.inode = info.st_ino
            self.offset = 0
            self.turn = Turn()
        if info.st_size == self.offset:
            return
        with self.path.open("rb") as stream:
            if self.offset == 0 and info.st_size > TAIL:
                stream.seek(info.st_size - TAIL)
                stream.readline()
                self.offset = stream.tell()
            stream.seek(self.offset)
            while stream.tell() < info.st_size:
                line = stream.readline()
                if not line.endswith(b"\n"):
                    break  # Writer hasn't finished this record. Retry it next poll.
                self.offset = stream.tell()
                try:
                    self.turn.event(json.loads(line))
                except (ValueError, TypeError, KeyError, AttributeError):
                    continue


def aggregate(turns, now):
    phases = [t.phase(now) for t in turns]
    waiting = phases.count("review")
    active = sum(t.active and now - t.last < STALE for t in turns)
    for phase in ("review", "blocked", "working", "thinking"):
        if phase in phases:
            return phase, active, waiting
    recent = [t for t in turns if t.result and t.result_until > now]
    return (max(recent, key=lambda t: t.result_until).result if recent else "idle", active, waiting)


class Desktop:
    def __init__(self, home, cwd=None):
        self.root = (home / "sessions").resolve()
        self.db = sqlite3.connect((home / "state_5.sqlite").resolve().as_uri() + "?mode=ro",
                                  uri=True, timeout=0.3, isolation_level=None)
        self.db.execute("PRAGMA query_only=ON")
        self.sessions = {}
        self.cwd = str(Path(cwd).resolve()) if cwd else None
        self.agents = ()
        self.meta = [r[1] for r in self.db.execute("PRAGMA table_info(threads)")]

    def sample(self, now):
        # Select only recent, non-archived Desktop sessions. Ignore internal
        # approval reviewers. A long-running chat can live in yesterday's folder.
        # Older test indexes and older Desktop builds may lack display names.
        meta = "t.name, t.agent_nickname, t.cwd, t.id, p.name" if "project_id" in self.meta else "NULL,NULL,NULL,NULL,NULL"
        join = "LEFT JOIN projects p ON p.id=t.project_id" if "project_id" in self.meta else ""
        where = "AND t.cwd=?" if self.cwd else ""
        args = (self.cwd,) if self.cwd else ()
        query = f"""
            SELECT t.rollout_path,t.thread_source,t.updated_at_ms,{meta}
            FROM threads t {join} WHERE t.archived=0 AND t.originator='Codex Desktop'
              AND t.thread_source IN ('user','agent_created_thread','automation','subagent')
              {where} ORDER BY t.updated_at_ms DESC LIMIT 96
        """
        current, active, recent = {}, [], []
        for name, source, updated, title, nickname, cwd, ident, project in self.db.execute(query, args):
            if not name:
                continue
            path = Path(name).resolve()
            if not path.is_relative_to(self.root) or path.suffix != ".jsonl":
                continue
            fresh = updated >= (now - STALE) * 1000
            if not fresh and (not ident or source == "subagent" or len(recent) >= 12):
                continue
            session = self.sessions.get(path) or Session(path)
            try:
                session.poll()
            except FileNotFoundError:
                continue
            current[path] = session
            if not ident:
                continue
            turn = session.turn
            phase = turn.phase(now)
            running = turn.active and now-turn.last < STALE
            if not running and (source == "subagent" or len(recent)>=12):
                continue
            if not running:
                phase = turn.result or "idle"
            project = label(project or Path(cwd or "").name, 28) or "Codex"
            title = label(nickname or title, 60) or "Chat " + ident[:6]
            # Keep errors on active turns distinct from terminal failures.
            if phase=="blocked" and not running:
                phase="failed"
            detail = turn.describe("blocked" if phase=="failed" else phase)
            if phase=="review" and turn.summary:
                detail=label(detail+" / "+turn.summary,108)
            (active if running else recent).append(Agent(ident, project, title, phase, detail))
        self.sessions = current
        # Stable while work continues. Only a change of priority moves a card.
        prior = {a.ident:i for i,a in enumerate(self.agents)}
        active.sort(key=lambda a: ({"review":0,"blocked":1}.get(a.phase,2),prior.get(a.ident,999)))
        self.agents = tuple((active+recent)[:96])
        return aggregate([s.turn for s in current.values()], now)


def find_port(serial_number):
    matches = [p.device for p in comports() if (p.vid, p.pid) == (0x1a86, 0x55d3)
               and (not serial_number or p.serial_number == serial_number)]
    if len(matches) != 1:
        raise OSError("Expected one matching USB dial")
    return matches[0]


class Link:
    """Atomic snapshots. Device keys identify a chat, never its changing list position."""
    def __init__(self, usb, inbox=None):
        self.usb = usb
        self.inbox = inbox
        self.decisions = {}
        self.ids = {}
        self.next_key = 1
        self.allowed = {}
        self.last = None
        self.supports_colors = False
        self.sent = 0

    def command(self, command, prefix, seconds=1):
        self.usb.write((command + "\n").encode("ascii"))
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            line = self.usb.read_until(b"\n", 256).decode("ascii", "replace").strip()
            if line.startswith(prefix):
                return line
            if line in ("RESYNC", "ERROR"):
                raise OSError("Dial requested a fresh session")
            self.handle(line)
        raise OSError("Dial did not acknowledge status")

    def handle(self, line):
        match = re.fullmatch(r"DECIDE ([1-9][0-9]{0,9}) (allow|deny)", line)
        if match:
            key, decision = match.groups()
            ident = self.allowed.get(key)
            token = self.decisions.pop(key, None)
            ok = (token is not None and self.inbox.pending.get(ident) is token
                  and self.inbox.finish(ident, decision))
            self.usb.write((("SENT " if ok else "MISSED ")+key+"\n").encode())
            return
        if line.startswith("OPEN "):
            ident = self.allowed.get(line[5:])
            if self.decisions.pop(line[5:], None) is not None:
                self.inbox.finish(ident, "pass")
            try:
                ok = ident is not None and open_known(ident, self.ids)
            except (OSError, ValueError, TimeoutError):
                ok = False
            self.usb.write(b"OPENED\n" if ok else b"FAILED\n")

    def handshake(self):
        for _ in range(5):
            try:
                hello = self.command("STATUS", "DIAL 1 ", .65)
                self.supports_colors = "colors=1" in hello.split()
                if "roster=2" not in hello or "slot=app1" not in hello:
                    raise RuntimeError("This board needs the live agent firmware")
                if self.inbox and "attention=1" not in hello:
                    raise RuntimeError("Update the firmware before enabling decisions")
                return
            except OSError:
                continue
        raise OSError("Dial not ready")

    def sync(self, state, agents):
        pending = {}
        if self.inbox:
            active_ids = {a.ident for a in agents if a.phase in ("working","thinking","review","blocked")}
            self.inbox.poll(active_ids)
            # A physical response may arrive while a roster is being sent.
            # Keep this snapshot coherent, but validate against the live inbox in handle().
            pending = dict(self.inbox.pending)
            if pending:
                agents = tuple(Agent(a.ident, a.project, "Run command?", "permission", self.inbox.command)
                               if a.ident in pending else a for a in agents)
                state = ("review", state[1], sum(a.phase in ("review","permission") for a in agents))
        phase, active, waiting = state
        snapshot = (state, agents, tuple(pending.items()))
        if snapshot == self.last:
            if time.monotonic()-self.sent > 2:
                self.command("BEAT", "ALIVE")
                self.sent = time.monotonic()
            return
        ids, decisions = {}, {}
        self.command(f"BEGIN {PHASES.index(phase)} {len(agents)}", "READY")
        for agent in agents:
            key = self.ids.get(agent.ident)
            if agent.phase=="permission":
                token = pending[agent.ident]
                if self.decisions.get(str(key)) is not token:
                    key = secrets.randbelow(1000000000)+1000000000
                    while key in self.ids.values() or key in ids.values():
                        key = secrets.randbelow(1000000000)+1000000000
                decisions[str(key)] = token
            elif str(key) in self.decisions or (key and key>=1000000000):
                key = None
            if key is None:
                key = self.next_key
                self.next_key += 1
            ids[agent.ident] = key
            status = (PHASES+("failed","permission")).index(agent.phase)
            row = f"ROW {key} {status}\t{agent.project}\t{agent.title}\t{agent.activity}"
            if self.command(row, "ROW OK ") != f"ROW OK {key}":
                raise OSError("Row not acknowledged")
        ack = self.command("COMMIT", "SYNC ")
        if ack != f"SYNC {PHASES.index(phase)} {active} {waiting} {len(agents)}":
            raise OSError("Unexpected roster counts")
        self.ids = ids
        self.decisions = decisions
        self.allowed = {str(key):ident for ident,key in ids.items()}
        self.last, self.sent = snapshot, time.monotonic()
        print(f"Dial confirmed {phase} | {active} active | {waiting} waiting | {len(agents)} synced", flush=True)


def stream(usb, desktop, command=None):
    inbox = Inbox(desktop.cwd, command, address()) if command else None
    link = Link(usb, inbox)
    try:
        link.handshake()
        while True:
            state = desktop.sample(time.time())
            link.sync(state, desktop.agents)
            deadline = time.monotonic()+.35
            while time.monotonic()<deadline:
                link.handle(usb.read_until(b"\n", 256).decode("ascii", "replace").strip())
    finally:
        if inbox:
            inbox.close()
        if usb.is_open:
            try:
                usb.write(b"OFFLINE\n")
            except OSError:
                pass


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", help="Follow only this USB serial number")
    parser.add_argument("--once", "--list-only", action="store_true", help="Print activity counts without opening USB")
    parser.add_argument("--cwd", help="Only include chats in this working directory")
    parser.add_argument("--decision-command", help="Opt in to a matching local PermissionRequest hook")
    args = parser.parse_args()
    if args.decision_command and (not args.serial or not args.cwd or len(args.decision_command)>14
                                  or not COMMAND.fullmatch(args.decision_command)):
        parser.error("Decisions require --serial, --cwd and a literal command of up to 14 characters")
    desktop = Desktop(Path(os.environ.get("CODEX_HOME") or Path.home() / ".codex"), args.cwd)
    if args.once:
        print(*desktop.sample(time.time()))
        return
    previous_error = None
    while True:
        try:
            with serial.Serial(find_port(args.serial), 115200, timeout=.12,
                               write_timeout=1, exclusive=True) as usb:
                stream(usb, desktop, args.decision_command)
        except (OSError, sqlite3.OperationalError) as exc:
            error = type(exc).__name__
            if previous_error != error:
                print(f"Waiting for Codex and the USB dial ({error})", flush=True)
                previous_error = error
            time.sleep(2)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
