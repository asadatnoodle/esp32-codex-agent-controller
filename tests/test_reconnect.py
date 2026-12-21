"""Disconnect a real pseudo-terminal, then re-enumerate at another port."""
from contextlib import suppress
from types import SimpleNamespace
from unittest import TestCase, skipUnless
from unittest.mock import patch, Mock
import os
import sys
import threading
import time

from scripts import companion as service
from scripts.live import Agent


class Done(Exception):
    pass


@skipUnless(sys.platform in ('darwin','linux'), 'Needs a Unix pseudo-terminal')
class ReconnectTests(TestCase):
    def test_reopen_after_cable_loss(self):
        import pty
        import tty
        # Keep two different port names allocated throughout the test.
        devices, incoming, opened = [], [[],[]], []
        for i in range(2):
            master, slave = pty.openpty()
            tty.setraw(slave)
            devices.append(SimpleNamespace(device=os.ttyname(slave),serial_number='test-only',
                                            master=master,slave=slave))
        def serve(index):
            port=devices[index].master
            with suppress(OSError):
                with os.fdopen(os.dup(port), 'rb', buffering=0) as lines:
                    for raw in lines:
                        cmd=raw.decode().strip()
                        incoming[index].append(cmd)
                        if cmd == 'STATUS':
                            reply='DIAL 1 roster=2 slot=app1'
                        elif cmd.startswith('BEGIN'):
                            reply='READY'
                        elif cmd.startswith('ROW'):
                            reply='ROW OK 1'
                        elif cmd == 'COMMIT':
                            reply='SYNC 2 1 0 1' if not index else 'SYNC 3 1 1 1'
                        elif cmd == 'BEAT':
                            reply='ALIVE'
                        else:
                            return
                        os.write(port,(reply+'\n').encode())
                        if not index and cmd=='COMMIT':
                            return
        available=devices[:1]
        for index in range(2):
            threading.Thread(target=serve,args=(index,),daemon=True).start()
        history=[]
        start=time.monotonic()
        lost=None
        gap=float(os.environ.get("DIAL_TEST_GAP","1.5"))
        desktop=Mock()
        def sample(now):
            if time.monotonic()-start>gap+12:
                raise AssertionError(f"Timed out {history!r} {incoming!r}")
            elapsed=time.monotonic()-lost if lost else 0
            if lost and elapsed>=gap:
                available[:]=[devices[1]]
            review=elapsed>=.8
            phase='review' if review else 'working'
            desktop.agents=(Agent('sim','Sample','Example',phase,'New request' if review else 'Original'),)
            return phase,1,int(review)
        def event(status,**data):
            nonlocal lost
            self.assertEqual(data["chats"], [dict(id="sim", project="Sample", title="Example",
                phase=data["phase"], activity="New request" if data["waiting"] else "Original")])
            history.append((status,data["phase"]))
            if status=='live':
                if lost:
                    opened.append(time.monotonic()-lost)
                    raise Done
                available.clear()
                lost=time.monotonic()
                os.close(devices[0].master)
                devices[0].master=None
        desktop.sample.side_effect=sample
        try:
            with patch.object(service.live,'Desktop',return_value=desktop),patch.object(service,'ports',return_value=available),patch.object(service,'emit',side_effect=event),self.assertRaises(Done):
                service.run_live("test-only",None)
            self.assertIn(('retry','review'),history)
            self.assertEqual(history[-1],('live','review'))
            self.assertGreaterEqual(opened[0],gap)
            self.assertEqual(incoming[1][0],'STATUS')
            self.assertIn('BEGIN 3 1',incoming[1])
            self.assertIn('COMMIT',incoming[1])
            self.assertTrue(any('New request' in x for x in incoming[1]))
            self.assertFalse(any('Original' in x for x in incoming[1]))
            print('USB simulation',history,'offline',gap,'s, acknowledged after return',round(opened[0]-gap,2),'s')
        finally:
            for d in devices:
                if d.master is not None:
                    os.close(d.master)
                os.close(d.slave)


class MacRosterTests(TestCase):
    def test_same_counts_new_activity_reaches_mac(self):
        desktop = Mock()
        events = []
        updates = iter(["Building","Building","Testing"])
        def sample(now):
            desktop.agents = (Agent("example","Dial","USB","working",next(updates)),)
            return "working",1,0
        desktop.sample.side_effect = sample
        def receive(status,**data):
            events.append((status,data["chats"][0]["activity"]))
        with patch.object(service.live,"Desktop",return_value=desktop), \
             patch.object(service,"connect",side_effect=service.Refused("offline")), \
             patch.object(service,"emit",side_effect=receive), \
             patch.object(service.time,"sleep"), self.assertRaises(StopIteration):
            service.run_live("test-only",None)
        self.assertEqual(events,[("retry","Building"),("retry","Testing")])

    def test_palette_change_is_acknowledged_without_reopening_usb(self):
        desktop, link = Mock(), Mock()
        desktop.agents = ()
        desktop.sample.return_value = ("idle",0,0)
        link.supports_colors = True
        link.command.side_effect = ["BASE OK 0","BASE OK 3"]
        events = []
        read_fd,write_fd = os.pipe()
        self.addCleanup(os.close,read_fd)
        self.addCleanup(os.close,write_fd)
        os.write(write_fd,b"\x00")
        def receive(status,**data):
            events.append((status,data["base"]))
            if len(events)==1:
                os.write(write_fd,b"\x03\xff")
            else:
                raise Done
        with patch.object(service.live,"Desktop",return_value=desktop), \
             patch.object(service,"connect",return_value=link) as connect, \
             patch.object(service,"emit",side_effect=receive), \
             patch.object(service.time,"monotonic",side_effect=[1,1,2,3,3,4]), self.assertRaises(Done):
            service.run_live("test-only",None,read_fd)
        connect.assert_called_once()
        self.assertEqual(events,[("live",0),("live",3)])
