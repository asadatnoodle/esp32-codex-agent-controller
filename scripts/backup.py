"""Read a 16 MiB ESP32-S3 in checked blocks. Never write to device flash."""
import argparse
import hashlib
import os
from pathlib import Path
import time

import esptool
import serial

SIZE = 16 * 1024 * 1024
BLOCK = 128 * 1024


def backup(port, folder):
    os.umask(0o077)
    folder.mkdir(parents=True, exist_ok=True)
    target = folder / "factory.bin"
    partial = folder / "factory.partial"
    if target.exists() or partial.exists():
        raise FileExistsError("Use a new directory for each backup")
    device = None
    identity = None
    retries = 0
    with partial.open("xb") as output:
        while output.tell() < SIZE:
            try:
                device = esptool.detect_chip(port)
                if device.CHIP_NAME != "ESP32-S3":
                    raise RuntimeError("Expected an ESP32-S3")
                mac = device.read_mac()
                if identity is not None and identity != mac:
                    raise RuntimeError("Board changed during backup")
                identity = mac
                device = device.run_stub()
                esptool.attach_flash(device)
                if esptool.detect_flash_size(device) != "16MB":
                    raise RuntimeError("Expected 16 MB of flash")
                device.flash_set_parameters(SIZE)
                device.change_baud(921600)
                while output.tell() < SIZE:
                    # esptool compares each block with a digest sent by the chip.
                    data = device.read_flash(output.tell(), BLOCK)
                    if len(data) != BLOCK:
                        raise RuntimeError("Short read")
                    output.write(data)
                    output.flush()
                    retries = 0
                    print(f"Checked {output.tell() // BLOCK}/{SIZE // BLOCK} blocks", flush=True)
            except (esptool.FatalError, serial.SerialException) as exc:
                retries += 1
                if retries > 4:
                    raise
                print(f"Retry at {output.tell():#x}: {exc}", flush=True)
                time.sleep(0.3)
            finally:
                if device is not None:
                    try:
                        device.hard_reset()
                    finally:
                        device._port.close()
                        device = None
    esptool.main(["--chip", "esp32s3", "--port", port, "verify-flash", "0", str(partial)])
    checksum = hashlib.sha256(partial.read_bytes()).hexdigest()
    partial.rename(target)
    (folder / "SHA256SUMS").write_text(f"{checksum}  factory.bin\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    backup(args.port, args.folder)
