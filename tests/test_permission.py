import tempfile
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from unittest.mock import Mock, patch

from scripts.live import Agent, Link
from scripts.permission import eligible, Inbox, request


class PermissionTests(unittest.TestCase):
    ident = "01234567-1234-1234-1234-123456789abc"
    command = "make test"
    folder = "/example"

    def event(self):
        return dict(hook_event_name="PermissionRequest", tool_name="Bash", cwd=self.folder,
                    tool_input={"command": self.command}, session_id=self.ident)

    def test_exact_scope(self):
        self.assertTrue(eligible(self.event(), self.folder, self.command))
        for change in (dict(cwd="/elsewhere"), dict(tool_name="apply_patch"), dict(hook_event_name="Stop"),
                       dict(tool_input={"command": "make test && echo X"}),
                       dict(tool_input={"command": "make test", "extra": True})):
            self.assertFalse(eligible(self.event() | change, self.folder, self.command))

    def test_default_bridge_cannot_decide(self):
        usb = Mock()
        link = Link(usb)
        link.handle("DECIDE 1 allow")
        usb.write.assert_called_once_with(b"MISSED 1\n")

    def test_hook_round_trip(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as folder:
            path = folder+"/test.sock"
            try:
                inbox = Inbox(self.folder, self.command, path)
            except PermissionError:
                self.skipTest("Local socket unavailable in this sandbox")
            try:
                with ThreadPoolExecutor(max_workers=1) as pool:
                    usb = Mock()
                    link = Link(usb, inbox)
                    agent = Agent(self.ident, "Desk", "Testing", "working", "Checking")
                    old_key = None
                    for answer in ("allow", "deny", "pass"):
                        future = pool.submit(request, self.event(), self.folder, self.command, path)
                        deadline = time.monotonic()+2
                        while not inbox.pending and time.monotonic()<deadline:
                            inbox.poll({self.ident})
                            time.sleep(.01)
                        self.assertIn(self.ident, inbox.pending)
                        with patch.object(link, "command", side_effect=lambda cmd, prefix:
                                          "ROW OK "+cmd.split()[1] if cmd.startswith("ROW ") else
                                          "SYNC 3 1 1 1" if cmd=="COMMIT" else "READY"):
                            link.sync(("working", 1, 0), (agent,))
                        key = str(link.ids[self.ident])
                        self.assertNotEqual(key, old_key)
                        if old_key:
                            link.handle("DECIDE "+old_key+" allow")
                            usb.write.assert_called_with(("MISSED "+old_key+"\n").encode())
                        if answer == "pass":
                            inbox.poll(set())
                            self.assertIsNone(future.result(timeout=2))
                        else:
                            link.handle("DECIDE "+key+" "+answer)
                            usb.write.assert_called_with(("SENT "+key+"\n").encode())
                            result = future.result(timeout=2)
                            self.assertEqual(result["hookSpecificOutput"]["decision"]["behavior"], answer)
                            link.handle("DECIDE "+key+" allow")
                            usb.write.assert_called_with(("MISSED "+key+"\n").encode())
                        old_key = key
            finally:
                inbox.close()
