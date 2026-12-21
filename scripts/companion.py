"""USB service for the Mac app. stdout is a private, line-delimited event stream."""
from contextlib import contextmanager
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import signal
import sqlite3
import struct
import sys
import tempfile
import time
import zlib

import esptool
import serial
if __package__:
    from . import live
else:
    import live

OUTPUT = sys.stdout
RESOURCES = (Path(sys.executable).resolve().parents[2] / "Resources" if getattr(sys, "frozen", False)
             else Path(__file__).resolve().parents[1] / ".pio/build/waveshare-round")
BACKUPS = Path.home() / "Library/Application Support/Agent Controller/Backups"
SIZE, SLOT, LENGTH = 0x1000000, 0x310000, 0x300000
ERASED = b"\xff" * 4096
# Fingerprints of the tested Waveshare factory build, never its contents.
TABLE = "ace02503447d0f470692e65fa76002f2d77a92dc81cd3813d8aa66718d716da9"
BOOT = "10b5624d5ad280c2a79acdd1bfbe9ace852dd324473ed6f48d4fa49af0ff145c"
DEMO = "bcae6c30e46d021e5e3a3b0ff59e30aa2f9ec320429dbd1820be05d318e39d67"
DEMO_MD5 = "7cc60f950141de391eb9e2fb89b90043"
BLANK_MD5 = "498e23c82ca78a4bcd7ba88e5243b6fc"


class Refused(Exception):
    pass


def emit(event, **data):
    print(json.dumps(dict(event=event, **data)), file=OUTPUT, flush=True)


def require(ok, message):
    if not ok:
        raise Refused(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def payload():
    app = (RESOURCES / "firmware.bin").read_bytes()
    require(256 <= len(app) <= LENGTH and app[0] == 0xe9 and app[12:14] == b"\x09\0"
            and app[23] == 1 and hashlib.sha256(app[:-32]).digest() == app[-32:]
            and is_dial(app[:4096]), "The bundled firmware is damaged. Reinstall the Mac app.")
    return app


def sector(seq):
    crc = zlib.crc32(struct.pack("<I", seq), 0xffffffff)
    return struct.pack("<I20sII", seq, b"\xff"*20, 2, crc).ljust(4096, b"\xff")


def is_dial(header):
    return (header[:1] == b"\xe9" and header[12:14] == b"\x09\0"
            and b"DIAL 1 screen=" in header and b"roster=2" in header)


def inspect(chip):
    require(sha(chip.read_flash(0, 0x8000)) == BOOT
            and sha(chip.read_flash(0x8000, 3072)) == TABLE,
            "Unrecognized bootloader or partition layout. This board is unsupported.")
    ota = chip.read_flash(0xe000, 8192)
    require(ota[:4096] == sector(1) and ota[4096:] in (sector(2), ERASED),
            "Unrecognized boot selection. The installer cannot safely change it.")
    require(chip.flash_md5sum(0x10000, LENGTH) == DEMO_MD5,
            "The original Waveshare application does not match the supported version.")
    if ota[4096:] == ERASED and chip.flash_md5sum(SLOT, LENGTH) == BLANK_MD5:
        return "factory"
    require(is_dial(chip.read_flash(SLOT, 4096)), "The second slot contains unknown data. Installation stopped.")
    return "installed" if ota[4096:] == sector(2) else "inactive"


def snapshot(chip, identity, root):
    root.mkdir(mode=0o700, parents=True, exist_ok=True)
    require(not root.is_symlink() and root.stat().st_uid == os.getuid()
            and not root.stat().st_mode & 0o077, "Backups require a private folder on this Mac.")
    folder = Path(tempfile.mkdtemp(prefix=time.strftime("%Y%m%d-%H%M%S-"), dir=root))
    partial = folder / "factory.partial"
    with partial.open("xb") as out:
        block = 128 * 1024
        for offset in range(0, SIZE, block):
            data = chip.read_flash(offset, block)
            require(len(data) == block, "Backup incomplete. Check the USB cable and retry.")
            out.write(data)
            emit("progress", text="Saving the original firmware", percent=int((offset+block)*75/SIZE))
        out.flush()
        os.fsync(out.fileno())
    image = partial.read_bytes()
    emit("progress", text="Verifying the backup", percent=76)
    require(len(image) == SIZE and sha(image[0x10000:SLOT]) == DEMO
            and image[SLOT:SLOT+LENGTH] == b"\xff"*LENGTH
            and chip.flash_md5sum(0, SIZE) == hashlib.md5(image).hexdigest(),
            "Backup verification failed. Nothing was written to the board.")
    (folder/"SHA256SUMS").write_text(sha(image)+"  factory.bin\n")
    (folder/"board.txt").write_text(identity+"\n")
    partial.rename(folder/"factory.bin")
    emit("backup", path=str(folder))


def apply(chip, action, identity, app, root=BACKUPS):
    state = inspect(chip)
    require(state == {"install":"factory", "update":"installed", "resume":"inactive",
                      "factory":"installed"}[action], "The board has changed. Check it again.")
    if action == "factory":
        # Keep the installed dial and all user partitions. Only deselect slot 1.
        emit("progress", text="Selecting the original demo", percent=80)
        chip.erase_region(0xf000, 4096)
        require(chip.read_flash(0xe000, 8192) == sector(1)+ERASED, "Boot selection failed verification.")
        return
    if action == "install":
        snapshot(chip, identity, root)
        require(inspect(chip) == state, "Board changed during backup.")
    emit("progress", text="Writing the dial firmware", percent=81)
    target = [(SLOT, app)]
    esptool.write_flash(chip, target)
    emit("progress", text="Verifying the firmware", percent=92)
    esptool.verify_flash(chip, target)
    if action in ("install", "resume"):
        require(chip.read_flash(0xe000, 8192) == sector(1)+ERASED, "Boot selection changed.")
        emit("progress", text="Selecting the verified dial", percent=96)
        record = [(0xf000, sector(2))]
        esptool.write_flash(chip, record)
        esptool.verify_flash(chip, record)
    require(chip.read_flash(0xe000, 8192) == sector(1)+sector(2), "Boot selection failed verification.")


def ports():
    return [p for p in live.comports() if (p.vid,p.pid) == (0x1a86,0x55d3)
            and p.serial_number and re.fullmatch(r"[a-zA-Z0-9_-]{4,64}",p.serial_number)]


def port_for(number):
    matches = [p.device for p in ports() if p.serial_number == number]
    require(len(matches) == 1, "Reconnect the selected dial with a USB data cable.")
    return matches[0]


@contextmanager
def bootloader(number):
    port = port_for(number)
    # esptool opens the port exclusively before it toggles reset.
    chip = esptool.detect_chip(port, connect_attempts=3)
    try:
        require(chip.CHIP_NAME == "ESP32-S3" and not chip.secure_download_mode
                and not chip.get_secure_boot_enabled() and not chip.get_flash_encryption_enabled(),
                "Only the unmodified ESP32-S3 Waveshare configuration is supported.")
        identity = bytes(chip.read_mac()).hex()
        chip = chip.run_stub()
        esptool.attach_flash(chip)
        require(esptool.detect_flash_size(chip) == "16MB", "This model requires 16 MB of flash.")
        chip.flash_set_parameters(SIZE)
        yield chip, identity
    finally:
        try:
            chip.hard_reset()
        finally:
            chip._port.close()


def connect(number):
    usb = serial.Serial(port_for(number), 115200, timeout=.12, write_timeout=1, exclusive=True)
    try:
        link = live.Link(usb)
        link.handshake()
        return link
    except BaseException:
        usb.close()
        raise


def run_live(number, cwd, palette_fd=None):
    # One unsigned palette index per byte. Only the app's private pipe can
    # change the base. Reapply the latest choice after a reconnect.
    base = 0
    applied = None
    if palette_fd is not None:
        os.set_blocking(palette_fd, False)
    desktop = live.Desktop(Path(os.environ.get("CODEX_HOME") or Path.home()/".codex"), cwd)
    last = link = None
    retry_at = 0
    previous_active = set()
    smile_until = 0
    try:
        while True:
            if palette_fd is not None:
                try:
                    choices = os.read(palette_fd, 256)
                    if not choices:
                        return
                    for choice in choices:
                        if choice < 6:
                            base = choice
                except BlockingIOError:
                    pass
            now = time.monotonic()
            state = desktop.sample(time.time())
            phase, active, waiting = state
            # The dial also briefly smiles when one job finishes during another.
            if phase in ("review", "blocked"):
                smile_until = 0
            elif any(a.ident in previous_active and a.phase == "finished" for a in desktop.agents):
                smile_until = now + 3.2
            previous_active = {a.ident for a in desktop.agents
                               if a.phase in ("thinking", "working", "review", "blocked")}
            if now < smile_until:
                phase = "finished"
            try:
                if link is None and now >= retry_at:
                    link = connect(number)
                    applied = None
                if link is not None:
                    if link.supports_colors and base != applied:
                        if link.command(f"BASE {base}", "BASE OK ") != f"BASE OK {base}":
                            raise OSError("Dial did not acknowledge face color")
                        applied = base
                    link.sync((phase, active, waiting), desktop.agents)
                    until = time.monotonic()+.35
                    while time.monotonic() < until:
                        link.handle(link.usb.read_until(b"\n", 256).decode("ascii", "replace").strip())
            except (OSError, Refused, RuntimeError):
                if link is not None:
                    link.usb.close()
                link = None
                retry_at = time.monotonic()+1
            # Keep the Mac face live while USB is away. A fresh Link must
            # acknowledge a full roster before reporting a reconnection.
            status = "live" if link is not None else "retry"
            # Progress text and chat identity can change while all counters stay
            # the same. Only send the short, sanitized roster over the local pipe.
            summary = (status, phase, active, waiting, desktop.agents, applied if link else None)
            if summary != last:
                emit(status, phase=phase, active=active, waiting=waiting, count=len(desktop.agents),
                     base=applied if link else None,
                     chats=[dict(id=a.ident, project=a.project, title=a.title,
                                 phase=a.phase, activity=a.activity) for a in desktop.agents])
                last = summary
            if link is None:
                time.sleep(.4)
    finally:
        if link is not None:
            try:
                if link.usb.is_open:
                    link.usb.write(b"OFFLINE\n")
            except OSError:
                pass
            finally:
                link.usb.close()
        desktop.db.close()


def main():
    os.umask(0o077)
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["discover","connect","check","install","update","factory","resume","live","selftest"])
    parser.add_argument("number", nargs="?")
    parser.add_argument("identity", nargs="?")
    args = parser.parse_args()
    app = payload()
    if args.action == "selftest":
        emit("ok", firmware=sha(app), ports=len(ports()))
        return
    if args.action == "discover":
        while True:
            devices = ports()
            if len(devices) == 1:
                emit("found", number=devices[0].serial_number)
                return
            emit("waiting", multiple=len(devices)>1)
            time.sleep(1)
    if args.action == "live":
        def stop(*_):
            raise SystemExit
        signal.signal(signal.SIGTERM,stop)
        run_live(args.number, args.identity, sys.stdin.fileno() if os.environ.get("DIAL_PALETTE_PIPE")=="1" else None)
        return
    if args.action == "connect":
        try:
            link = connect(args.number)
        except serial.SerialException:
            raise Refused("The port is busy or disconnected. Close any other bridge and retry.")
        except (OSError,RuntimeError):
            raise Refused("No dial answered. For a new Waveshare board, choose Check firmware.")
        link.usb.close()
        emit("ready")
        return
    emit("progress", text="Checking this Waveshare board", percent=2)
    with bootloader(args.number) as (chip, identity):
        if args.action == "check":
            state = inspect(chip)
        else:
            require(args.identity == identity, "The device changed. Check the board again.")
            apply(chip, args.action, identity, app)
    if args.action == "check":
        emit("checked", state=state, identity=identity)
    elif args.action == "factory":
        emit("restored")
    else:
        emit("progress", text="Waiting for the dial to restart", percent=98)
        time.sleep(1.5)
        link = connect(args.number)
        link.usb.close()
        emit("ready")


if __name__ == "__main__":
    sys.stdout = sys.stderr
    try:
        main()
    except Refused as exc:
        emit("error", text=str(exc))
        sys.exit(1)
    except sqlite3.Error:
        emit("error", text="Open Codex Desktop and start a chat, then try again.")
        sys.exit(1)
    except Exception as exc:
        emit("error", text=f"Could not complete the USB operation ({type(exc).__name__}). Reconnect and check the board before retrying.")
        sys.exit(1)
