import json
from pathlib import Path
import sqlite3
from contextlib import closing
from tempfile import TemporaryDirectory
import unittest

from scripts.live import aggregate, Desktop, STALE, Turn


def event(second, kind, **details):
    channel = "event_msg" if kind in ("task_started", "turn_aborted", "task_complete", "error") else "response_item"
    return {"timestamp": f"1970-01-01T00:00:{second:02d}Z", "type": channel,
            "payload": {"type": kind, **details}}


class ActivityTests(unittest.TestCase):
    def test_multi_chat_priority(self):
        a, b = Turn(), Turn()
        for t in (a, b):
            t.event(event(1, "task_started"))
        self.assertEqual(aggregate([a, b], 1), ("thinking", 2, 0))
        a.event(event(2, "custom_tool_call", call_id="a", name="exec"))
        self.assertEqual(aggregate([a, b], 3), ("working", 2, 0))
        b.event(event(3, "function_call", call_id="b", name="request_user_input_async"))
        b.event(event(3, "function_call_output", call_id="b"))
        self.assertEqual(aggregate([a, b], 4), ("review", 2, 1))
        b.event(event(5, "message", role="user"))
        self.assertEqual(aggregate([a, b], 5), ("working", 2, 0))
        a.event(event(6, "custom_tool_call_output", call_id="a"))
        self.assertEqual(aggregate([a, b], 8), ("thinking", 2, 0))
        b.event(event(8, "task_complete"))
        self.assertEqual(aggregate([a, b], 9), ("thinking", 1, 0))
        a.event(event(10, "task_complete"))
        self.assertEqual(aggregate([a, b], 11), ("finished", 0, 0))
        self.assertEqual(aggregate([a, b], 15), ("idle", 0, 0))

    def test_failure_stop_and_timeout(self):
        t = Turn()
        t.event(event(1, "task_started"))
        t.event(event(2, "error"))
        self.assertEqual(t.phase(3), "blocked")
        t.event(event(4, "turn_aborted"))
        self.assertEqual(t.phase(5), "stopped")
        t.event(event(6, "task_started"))
        self.assertEqual(t.phase(7), "thinking")
        self.assertEqual(aggregate([t], STALE+8), ("idle", 0, 0))

    def test_incremental_desktop_source(self):
        with TemporaryDirectory() as tmp:
            home = Path(tmp)
            folder = home / "sessions"
            folder.mkdir()
            with closing(sqlite3.connect(home/"state_5.sqlite")) as db, db:
                db.execute("CREATE TABLE threads(rollout_path, originator, thread_source, archived, updated_at_ms)")
                for name, kind in (("chat", "user"), ("guard", "guardian_review")):
                    f = folder/(name+".jsonl")
                    f.write_text(json.dumps(event(1, "task_started"))+"\n")
                    db.execute("INSERT INTO threads VALUES(?, 'Codex Desktop', ?, 0, 1000)", (str(f), kind))
            source = Desktop(home)
            self.addCleanup(source.db.close)
            self.assertEqual(source.sample(2), ("thinking", 1, 0))
            f = folder/"chat.jsonl"
            with f.open("a") as file:
                file.write(json.dumps(event(3, "task_complete")))
            self.assertEqual(source.sample(4), ("thinking", 1, 0))
            with f.open("a") as file:
                file.write("\n")
            self.assertEqual(source.sample(4), ("finished", 0, 0))
            self.assertEqual(source.sample(12), ("idle", 0, 0))
            f.write_text(json.dumps(event(13, "task_started"))+"\n")
            self.assertEqual(source.sample(14), ("thinking", 1, 0))
            self.assertEqual(source.sample(STALE+15), ("idle", 0, 0))


class RosterTests(unittest.TestCase):
    def test_labels_and_progress(self):
        from scripts.live import label
        self.assertNotIn("\n", label("x\nOPEN 1\ttext", 28))
        self.assertNotIn("https", label("See https://example.com/token", 50))
        t=Turn()
        t.event(event(1, "task_started"))
        t.event({"timestamp":"1970-01-01T00:00:02Z", "type":"event_msg", "payload":{
            "type":"item_completed","item":{"type":"McpToolCall","tool":"update_running_summary",
            "arguments":{"labels":["Testing","Tested","device navigation"]}}}})
        self.assertEqual(t.describe("working"), "Testing device navigation")
        t.event(event(3, "task_started"))
        self.assertNotIn("navigation", t.describe("thinking"))

    def test_live_order_and_recent(self):
        with TemporaryDirectory() as tmp:
            home=Path(tmp)
            folder=home/"sessions"
            folder.mkdir()
            with closing(sqlite3.connect(home/"state_5.sqlite")) as db, db:
                db.execute("CREATE TABLE projects(id,name)")
                db.execute("INSERT INTO projects VALUES(1,'Watch')")
                db.execute("CREATE TABLE threads(rollout_path,originator,thread_source,archived,updated_at_ms,name,agent_nickname,cwd,id,project_id)")
                for i,kind in enumerate(["user","user","subagent","guardian_review"]):
                    path=folder/f"{i}.jsonl"
                    records=[event(1,"task_started")]
                    if i==1:records.append(event(3,"task_complete"))
                    if i==2:records.append(event(3,"function_call",name="request_user_input",call_id="q"))
                    path.write_text("".join(json.dumps(r)+"\n" for r in records))
                    db.execute("INSERT INTO threads VALUES(?, 'Codex Desktop', ?,0,?,?,?, '/a/project',?,?)",
                               (str(path),kind,4000-i,"Task "+str(i),"Helper" if i==2 else None,str(i),1 if i==0 else None))
            desktop=Desktop(home)
            self.addCleanup(desktop.db.close)
            self.assertEqual(desktop.sample(5),("review",2,1))
            self.assertEqual([a.ident for a in desktop.agents],["2","0","1"])
            self.assertEqual(desktop.agents[0].title,"Helper")
            self.assertEqual(desktop.agents[1].project,"Watch")
            self.assertEqual(desktop.agents[2].phase,"finished")
            self.assertEqual(desktop.agents[2].project,"project")

    def test_usb_keys_follow_chat_not_row_position(self):
        from scripts.live import Agent, Link
        from unittest.mock import Mock, patch
        usb=Mock()
        link=Link(usb)
        a=Agent("a","project","task","working","Testing")
        b=Agent("b","project","another","working","Reading")
        with patch.object(link,"command", side_effect=["READY","ROW OK 1","ROW OK 2","SYNC 2 2 0 2",
                                                      "READY","ROW OK 2","ROW OK 1","SYNC 2 2 0 2",
                                                      "READY","ROW OK 2","SYNC 2 1 0 1"]):
            link.sync(("working",2,0),(a,b))
            link.sync(("working",2,0),(b,a))
            self.assertEqual(link.allowed["1"],"a")
            link.sync(("working",1,0),(b,))
        with patch("scripts.live.open_known",return_value=True) as open_chat:
            link.handle("OPEN 1")
            link.handle("OPEN 2 extra")
            open_chat.assert_not_called()
            link.handle("OPEN 2")
            open_chat.assert_called_once_with("b",{"b":2})
