"""Update an existing dial in app1 only. Never change the selected boot slot."""
import argparse
from pathlib import Path
import struct
import zlib

import esptool

BUILD = Path('.pio/build/waveshare-round')


def validate(table, ota, firmware):
    if table != (BUILD / 'partitions.bin').read_bytes():
        raise ValueError('Unexpected partition table')
    entries = {}
    for off in range(0, len(table), 32):
        magic, kind, sub, base, size = struct.unpack_from('<HBBII', table, off)
        if magic != 0x50AA:
            break
        entries[kind, sub] = (base, size)
    if entries.get((0, 17)) != (0x310000, 0x300000) or entries.get((1, 0)) != (0xe000, 8192):
        raise ValueError('Unexpected slot layout')
    for i in (1, 2):
        record = ota[(i - 1) * 4096:][:32]
        seq, state, crc = struct.unpack('<I20xII', record)
        if seq != i or state != 2 or crc != zlib.crc32(record[:4], 0xffffffff):
            raise ValueError('Expected the installed dial in app1')
    if not (256 <= len(firmware) <= 0x300000 and firmware[0] == 0xe9 and firmware[12:14] == b'\x09\x00'):
        raise ValueError('Invalid ESP32-S3 firmware size or header')


def update(port):
    firmware = (BUILD / 'firmware.bin').read_bytes()
    chip = esptool.detect_chip(port)
    try:
        if chip.CHIP_NAME != 'ESP32-S3':
            raise ValueError('Expected an ESP32-S3')
        chip = chip.run_stub()
        esptool.attach_flash(chip)
        if esptool.detect_flash_size(chip) != '16MB':
            raise ValueError('Expected 16 MB flash')
        chip.flash_set_parameters(16 * 1024 * 1024)
        chip.change_baud(460800)
        validate(chip.read_flash(0x8000, 3072), chip.read_flash(0xe000, 8192), firmware)
        target = [(0x310000, firmware)]
        esptool.write_flash(chip, target)
        esptool.verify_flash(chip, target)
    finally:
        chip.hard_reset()
        chip._port.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port')
    update(parser.parse_args().port)
