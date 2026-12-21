import hashlib
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest import TestCase
from unittest.mock import patch

from scripts import companion as c


class MemoryChip:
    """Model only the flash bytes and the operations the installer is allowed to use."""
    def __init__(self, image):
        self.data = bytearray(image)
        self.ops = []

    def read_flash(self, address, size):
        return bytes(self.data[address:address+size])

    def flash_md5sum(self, address, size):
        return hashlib.md5(self.read_flash(address, size)).hexdigest()

    def erase_region(self, address, size):
        self.ops.append(('erase', address))
        self.data[address:address+size] = b'\xff'*size

    def write(self, pairs):
        for addr, data in pairs:
            self.ops.append(('write', addr))
            self.data[addr:addr+len(data)] = data

    def verify(self, pairs):
        for addr, data in pairs:
            self.ops.append(('verify', addr))
            if data != self.read_flash(addr, len(data)):
                raise ValueError("Mismatch")


class InstallerTests(TestCase):
    def setUp(self):
        self.temp = TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.app = c.payload()
        self.chip = MemoryChip(b'\xff'*c.SIZE)
        self.chip.data[0xe000:0xf000] = c.sector(1)
        for p in [patch.object(c,'emit'),patch.object(c, 'BOOT',c.sha(b'\xff' * 0x8000)),
                  patch.object(c,'TABLE',c.sha(b'\xff' * 3072)),
                  patch.object(c,'DEMO',c.sha(b'\xff' * c.LENGTH)),
                  patch.object(c,'DEMO_MD5',c.BLANK_MD5),
                  patch.object(c.esptool,'write_flash',MemoryChip.write),
                  patch.object(c.esptool,'verify_flash',MemoryChip.verify)]:
            p.start()
            self.addCleanup(p.stop)

    def run_action(self, name):
        c.apply(self.chip,name,'mock',self.app,self.root)

    def test_install_update_factory_and_resume(self):
        original = bytes(self.chip.data)
        self.run_action("install")
        self.assertEqual(self.chip.ops,[('write',c.SLOT),('verify',c.SLOT),('write',0xf000),('verify',0xf000)])
        self.assertEqual(next(self.root.glob('*/factory.bin')).read_bytes(),original)
        self.assertEqual(c.inspect(self.chip),"installed")
        self.run_action("update")
        self.assertEqual(self.chip.ops[4:],[('write',c.SLOT),('verify',c.SLOT)])
        self.run_action("factory")
        self.assertEqual(c.inspect(self.chip),"inactive")
        self.assertEqual(self.chip.data[:c.SLOT],original[:c.SLOT])
        self.run_action("resume")
        self.assertEqual(c.inspect(self.chip),"installed")
        self.assertEqual(self.chip.data[0x10000:c.SLOT], original[0x10000:c.SLOT])
        self.assertEqual(self.chip.data[c.SLOT+c.LENGTH:],original[c.SLOT+c.LENGTH:])

    def test_reject_unknown_content_or_wrong_action(self):
        for addr in [0x100,0x8000,0xe000,0xf101,0x10000,c.SLOT+1500000]:
            self.chip.data[addr]^=1
            with self.assertRaises(c.Refused):
                self.run_action("install")
            self.chip.data[addr]^=1
        for name in ["update","factory","resume"]:
            with self.assertRaises(c.Refused):
                self.run_action(name)
        self.assertFalse(self.chip.ops)

    def test_failed_backup_never_writes(self):
        with patch.object(c,'DEMO','wrong'), self.assertRaises(c.Refused):
            self.run_action('install')
        self.assertFalse(self.chip.ops)
        self.assertFalse(list(self.root.glob('*/factory.bin')))

    def test_failed_verification_never_selects_dial(self):
        with patch.object(c.esptool,'verify_flash',side_effect=ValueError),self.assertRaises(ValueError):
            self.run_action('install')
        self.assertEqual(self.chip.ops,[('write',c.SLOT)])
        self.assertEqual(self.chip.read_flash(0xf000,4096),c.ERASED)

    def test_corrupt_payload_refused(self):
        (self.root/'firmware.bin').write_bytes(self.app[:-1]+bytes([self.app[-1]^1]))
        with patch.object(c,'RESOURCES',self.root),self.assertRaises(c.Refused):
            c.payload()


class ConnectionTests(TestCase):
    def test_mac_keeps_tracking_until_same_dial_reconnects(self):
        from unittest.mock import Mock
        desktop = Mock(agents=())
        desktop.sample.side_effect = [
            ("working",1,0), ("thinking",1,0), ("review",1,1), ("working",1,0), KeyboardInterrupt()
        ]
        old, new = Mock(supports_colors=False), Mock(supports_colors=True)
        new.command.return_value = "BASE OK 0"
        old.sync.side_effect = [None, OSError("unplugged")]
        old.usb.read_until.return_value = new.usb.read_until.return_value = b""
        events = []
        def record(event, **data):
            events.append((event,data['phase']))
        with patch.object(c.live, "Desktop", return_value=desktop), \
             patch.object(c,"connect",side_effect=[old,new]) as opener, \
             patch.object(c,"emit",side_effect=record), \
             patch.object(c.time,"sleep"), \
             patch.object(c.time,"monotonic",side_effect=[0,0,.5,1,2,2.4,3.5,3.5,4,5]), \
             self.assertRaises(KeyboardInterrupt):
            c.run_live("sample-serial",None)
        self.assertEqual(events,[("live","working"),("retry","thinking"),("retry","review"),("live","working")])
        self.assertEqual([call.args for call in opener.call_args_list],[("sample-serial",)]*2)
        old.usb.close.assert_called_once()
        old.command.assert_not_called()
        new.command.assert_called_once_with("BASE 0","BASE OK ")
        new.sync.assert_called_once()
        new.usb.close.assert_called_once()

    def test_never_select_another_dial_by_position(self):
        from types import SimpleNamespace
        port=SimpleNamespace(device="/dev/cu.sample",serial_number="another")
        with patch.object(c,"ports",return_value=[port]),self.assertRaises(c.Refused):
            c.port_for("paired")
