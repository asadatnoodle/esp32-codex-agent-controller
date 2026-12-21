# asad-esp32

Personal project for the Waveshare ESP32-S3-Touch-LCD-1.28. The browser simulator explores controlling Codex from the round touchscreen. The firmware currently runs a separate hardware check. Neither connects to live Codex chats.

## Try the simulator

Open [simulator/index.html](simulator/index.html) locally in a browser. On macOS, run `open simulator/index.html` after cloning. No server, account, or board is required. All projects, requests, and outcomes are examples.

1. Start with Duo / Checkout tests. Press **New request** to see the count change while the current question stays put.
2. **Allow once** runs one simulated test job. **More** offers **Later**, **Open on Mac**, and **Deny**. The Mac handoff is simulated and leaves the request pending.
3. **Next request** opens the next non-deferred item. Try **Retry** on Product sync or choose what happens when the watch locks in SAEE Rounds.
4. Tap the count to return home. Open **Inbox** for pending requests or **Agents** for the current project. Scroll vertically, tap the middle task to open it, or tap the project name to switch projects.

**Play demo** starts a guided run with fresh sample data. The [original dial concept](simulator/dial.html) is also included. Both simulations use Geist under the SIL Open Font License included in each file.

## Build the hardware check

Run `make build` from this directory to compile the starter for the round screen. It writes files under `.pio/build/waveshare-round/` and leaves the board alone. The build works with the board unplugged once the toolchain is installed.

## On this Mac

- `make setup` installs PlatformIO and Espressif esptool into a project-local Python 3.13 environment using uv. The first build downloads the compiler, Arduino core and TFT_eSPI.
- `make ports` lists serial ports. The board uses a CH343 USB serial bridge (USB ID `1A86:55D3`). Close any serial monitor before accessing it with esptool.
- `make check-backup` checks the saved image against its SHA-256 checksum, without accessing USB.

## Board and factory demo

The attached ESP32-S3 reported revision 0.2, two 240 MHz cores, a 40 MHz crystal, 2 MB embedded PSRAM and 16 MB quad flash. The project uses the factory partition boundaries, including two 3 MiB application slots. Each application must fit in one slot.

The factory **Onboard parameter** page shows diagnostics. Flash size should show 16 MB. Battery voltage is meaningful with a compatible single-cell 3.7 V nominal battery connected. On USB alone, ignore this field. Gently tilt the board to see the X, Y and Z readings change. The wireless test counts nearby 2.4 GHz Wi-Fi networks and Bluetooth LE advertisements. Counts vary and scanning needs no credentials.

The starter in `src/main.cpp` is a separate hardware check. When uploaded, it draws a status screen and reports memory and I²C acknowledgements over UART at 115200 baud. An acknowledgement indicates that a controller responded. Touch tracking and sensor accuracy need separate tests.

| Function | Connection |
| --- | --- |
| GC9A01A display, 240 × 240 | SPI clock 10, MOSI 11, MISO 12, CS 9, DC 8, reset 14, backlight 2 |
| CST816S touch | I²C SDA 6, SCL 7, reset 13, interrupt 5 |
| QMI8658 motion sensor | Same I²C bus as touch |
| Battery sense | GPIO 1 with a 3:1 divider |

## Backup and recovery

Keep `backups/` private. A full flash image can include device settings and credentials. Copy both `factory.bin` and `SHA256SUMS` to private storage if you need a second copy. They are excluded from Git.

To take another snapshot, run `.venv/bin/python scripts/backup.py PORT backups/NEW-FOLDER` with the current serial port and a fresh folder. The reader resets the board, reads in 128 KiB blocks and verifies the whole image against flash before naming it `factory.bin`. A file ending in `.partial` is incomplete or unverified.

For recovery on this same board, first check the checksum and back up anything newer. Restoring replaces the entire current flash. Use Espressif esptool with the full 16 MiB image at offset `0x0`, then compare it with `verify-flash`. A normal build never restores or uploads firmware.

See the [Waveshare pinout and specifications](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.28) and [Espressif flash commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html).
