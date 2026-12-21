# asad-esp32

Personal project for the Waveshare ESP32-S3-Touch-LCD-1.28. The round touchscreen shows live Codex Desktop activity over USB. Tap the eyes to browse real agents across projects. The board has no sample tasks.

## Watch-style preview

Open [simulator/watch.html](simulator/watch.html) locally. This standalone preview shares the new firmware's rendering and touch logic. Sample chat titles and simulated handoffs keep it independent of USB. [Design notes and usability checks](WATCH-DESIGN.md) explain the watchOS adaptations. Rebuild the preview with `python3 simulator/watch/build.py` using Clang with a wasm32 target and wasm-ld. The earlier browser concept remains in `simulator/index.html`.

## Live agents over USB

Connect the board and run `make live` from this folder. The bridge follows local Codex Desktop chats, subagents and automations. For a specific dial use `.venv/bin/python scripts/live.py --serial SERIAL_NUMBER`. Add `--cwd .` to limit it to this workspace. The `--once` flag prints counts without opening USB. `make bridge` uses the same implementation.

- **Tap the eyes** or swipe up for active agents. The count includes agents waiting on you. Requests come first, followed by errors, then other work. Each row shows a chat name or agent nickname, its project and state. A single agent also shows a progress summary beneath its row.
- **Tap the count** to choose All agents, Needs you or Recent. Swipe up in the filter menu to see active projects. Swipe left from the eyes for up to 12 recent inactive chats. The list will be empty if no work matches.
- **Tap a row** for the latest recorded activity and swipe vertically between details. Each detail follows the same chat across reorderings. The device cancels a pending tap when the list changes. Swipe right or tap the chevron to go back.
- **Open on Mac** asks macOS to open that chat in Codex. It requires a physical tap and uses a local allowlist. The device cannot approve, deny, send a prompt or execute commands. Complete decisions in Codex.
- **Disconnecting** clears the roster from memory when the bridge exits or after eight seconds without updates. The bridge retries after USB interruptions while it is running. Stop it with Ctrl-C before updating firmware or running device checks. No login item is installed.

## How activity is read

The bridge opens the local `state_5.sqlite` index in read-only mode, then follows session files under Codex’s sessions directory. It checks approximately every 400 ms and considers up to 96 recently updated, non-archived Desktop sessions, excluding internal approval reviewers. The initial read uses the last 2 MiB of each file. The state format is version dependent. A quiet session expires after 20 minutes. Remote-only work and requests that Codex does not log are invisible.

The eyes blink at idle. They tilt between tool calls and focus during tool work. A recorded question or approval request widens them. They show concern on an error, smile after completion and rest after an interruption. Work elsewhere takes priority over the brief completion reaction.

The USB payload contains short project and chat labels, a session-local numeric key, a state and a shortened Codex progress label. If that label is unavailable, the bridge uses the last recorded action type or a general status. Chat IDs stay on the Mac. Raw messages, reasoning, commands and tool outputs are excluded. Project names fall back to the working folder. Long labels are shortened for the circular display. Treat the dial as a private display.

## Try the simulator

Open [simulator/index.html](simulator/index.html) locally in a browser. On macOS, run `open simulator/index.html` after cloning. No server, account, or board is required. All projects, requests, and outcomes are examples.

1. Start with Duo / Checkout tests. Press **New request** to see the count change while the current question stays put.
2. **Allow once** runs one simulated test job. **More** offers **Later**, **Open on Mac**, and **Deny**. The Mac handoff is simulated and leaves the request pending.
3. **Next request** opens the next non-deferred item. Try **Retry** on Product sync or choose what happens when the watch locks in SAEE Rounds.
4. Tap the count to return home. Open **Inbox** for pending requests or **Agents** for the current project. Scroll vertically, tap the middle task to open it, or tap the project name to switch projects.

**Play demo** starts a guided run with fresh sample data. The [original dial concept](simulator/dial.html) is also included. Both simulations use Geist under the SIL Open Font License included in each file.

## Build and verify

Run `make setup` once and `make test` to compile the dial, test the navigation logic and check the bridge and update guards. `make build` compiles only. Build products go under `.pio/build/waveshare-round/`. These commands leave the board alone.

Stop the bridge before using the serial port. For this board with the dial already in app1, use `make update PORT=/dev/cu.YOUR_PORT` to replace and verify only app1. The updater checks the expected partition table and both boot records. A standard PlatformIO upload can overwrite the factory app and bootloader. Avoid it on this board.

Run `make device-check PORT=/dev/cu.YOUR_PORT` to check the live agent list, detail and filters over USB, then return to the eyes. It does not test the physical glass. The optional `--frames` flag on `scripts/device_check.py` saves raw big-endian RGB565 frames containing private labels in the ignored `.tools/` folder.

The generated text bitmaps in `src/glyphs.h` use Geist from the simulator under [SIL OFL 1.1](OFL.txt). Regenerate them with `python3 scripts/fonts.py` using Pillow, fonttools and brotli.

## On this Mac

- `make setup` installs PlatformIO and Espressif esptool into a project-local Python 3.13 environment using uv. The first build downloads the compiler, Arduino core and TFT_eSPI.
- `make ports` lists serial ports. The board uses a CH343 USB serial bridge (USB ID `1A86:55D3`). Close any serial monitor before accessing it with esptool.
- `make check-backup` checks the saved image against its SHA-256 checksum, without accessing USB.

## Board and factory demo

The attached ESP32-S3 reported revision 0.2, two 240 MHz cores, a 40 MHz crystal, 2 MB embedded PSRAM and 16 MB quad flash. The project uses the factory partition boundaries, including two 3 MiB application slots. Each application must fit in one slot.

The factory **Onboard parameter** page shows diagnostics. Flash size should show 16 MB. Battery voltage is meaningful with a compatible single-cell 3.7 V nominal battery connected. On USB alone, ignore this field. Gently tilt the board to see the X, Y and Z readings change. The wireless test counts nearby 2.4 GHz Wi-Fi networks and Bluetooth LE advertisements. Counts vary and scanning needs no credentials.

The dial uses the GC9A01 display over HSPI and a separate I²C touch driver. TFT_eSPI's optional SPI touch interface is unused. The serial protocol runs at 115200 baud.

| Function | Connection |
| --- | --- |
| GC9A01A display, 240 × 240 | SPI clock 10, MOSI 11, MISO 12, CS 9, DC 8, reset 14, backlight 2 |
| CST816S touch | I²C SDA 6, SCL 7, reset 13, interrupt 5 |
| QMI8658 motion sensor | Same I²C bus as touch |
| Battery sense | GPIO 1 with a 3:1 divider |

## Backup and recovery

On this unit, app0 at `0x10000` contains the factory demo. The dial occupies app1 at `0x310000`. The factory boot record remains at `0xe000` and the second boot record at `0xf000` selects the dial. Preserve both application slots and the verified full backup before any recovery work.

Keep `backups/` private. A full flash image can include device settings and credentials. Copy both `factory.bin` and `SHA256SUMS` to private storage if you need a second copy. They are excluded from Git.

To take another snapshot, run `.venv/bin/python scripts/backup.py PORT backups/NEW-FOLDER` with the current serial port and a fresh folder. The reader resets the board, reads in 128 KiB blocks and verifies the whole image against flash before naming it `factory.bin`. A file ending in `.partial` is incomplete or unverified.

For recovery on this same board, first check the checksum and back up anything newer. Restoring replaces the entire current flash. Use Espressif esptool with the full 16 MiB image at offset `0x0`, then compare it with `verify-flash`. A normal build never restores or uploads firmware.

See the [Waveshare pinout and specifications](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.28) and [Espressif flash commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html).
