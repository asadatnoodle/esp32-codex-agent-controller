import struct
import unittest
from unittest.mock import patch
import zlib

from scripts import bridge, update


class ToolTests(unittest.TestCase):
    @patch('scripts.bridge.subprocess.run')
    def test_open_by_known_id_only(self, run):
        run.return_value.returncode = 0
        ident = '01234567-1234-1234-1234-123456789abc'
        chats = {ident: ('Home', 'My project')}
        for unknown in ('', '--help', ident+'?mode=x', 'https://example.com'):
            self.assertFalse(bridge.open_known(unknown, chats))
        run.assert_not_called()
        self.assertTrue(bridge.open_known(ident, chats))
        run.assert_called_once_with(['/usr/bin/open', 'codex://threads/'+ident], timeout=5)

    def test_labels(self):
        self.assertEqual(bridge.ascii_label('  alpha\n\tbeta ', 10), 'alpha beta')

    def test_update_preflight(self):
        table = (update.BUILD / 'partitions.bin').read_bytes()
        app = (update.BUILD / 'firmware.bin').read_bytes()
        def sector(seq):
            crc = zlib.crc32(struct.pack('<I', seq), 0xffffffff)
            return struct.pack('<I20xII', seq, 2, crc).ljust(4096, b'\xff')
        ota = sector(1)+sector(2)
        update.validate(table, ota, app)
        for wrong in (sector(1)+b'\xff'*4096, sector(1)+sector(3), sector(2)+sector(1)):
            with self.assertRaises(ValueError):
                update.validate(table, wrong, app)
        with self.assertRaises(ValueError):
            update.validate(table, ota, b'')
        with self.assertRaises(ValueError):
            update.validate(bytes(len(table)), ota, app)
