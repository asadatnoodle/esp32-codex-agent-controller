# ESP32 Codex Agent Controller

A round touchscreen for tracking OpenAI Codex agents across projects. The eyes on a Waveshare ESP32-S3 follow activity on your Mac. When an agent needs you, tap the eyes to open its request.

**[Download Agent Controller for Apple silicon](https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/download/v0.1.0-beta.1/Agent-Controller-arm64.dmg)** · [Release notes and checksum](https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/tag/v0.1.0-beta.1) · [Setup guide](docs/mac/README.md)

This preview targets macOS 14 or later. It is ad-hoc signed and hasn’t been notarized by Apple. macOS may block a downloaded copy. The [build instructions](docs/mac/README.md#build-from-source) are available if you prefer to compile it locally.

## One agent, two displays

![MacBook notch preview with focused eyes during work and a curved amber edge when a reply is needed](docs/mac/notch.png)

On a MacBook with a camera cutout, a second pair of eyes sits just below the notch. The Mac and the dial follow the same chats. Click the eyes on the Mac to open the companion, or tap the dial for the waiting request. Unplugging the dial leaves the Mac eyes active. The companion looks for the same USB serial number when it returns.

**Getting started**

1. Drag Agent Controller to Applications and open it. Start Codex Desktop and connect one Waveshare ESP32-S3-Touch-LCD-1.28 with a USB data cable.
2. Choose **Connect existing dial** if it already shows the agent eyes. For a factory board, choose **Check firmware** and review the [compatibility and backup notes](docs/mac/README.md#first-install) before installing.
3. Choose all projects or a single working folder, then **Connect to Codex**. Choose **Keep in menu bar** to close the window. **Notch eyes** and **Open at login** are separate settings.

![Native Mac app with sample data showing project selection and a connected dial](docs/mac/connect.png)

## The agent’s design language

The whole dial is the face. The eyes show what the agent is doing. A thin ring at the edge tells you whether to look closer. When a job finishes, the eyes smile and the ring glows light green once. When a chat needs a reply, the eyes stay wide and amber keeps pulsing.

![Simulation of all seven expressions, from a quiet blink through thinking, working, waiting for input, an error, an interruption and a completion smile](docs/reactions/tour.gif)

[See each reaction, its timing and how the dial handles several chats](WATCH-DESIGN.md#seven-reactions).

**Preview status.** The bundled firmware uses seven eye expressions and a pulsing amber ring. The Mac echoes the expressions and amber cue. Other ring colors in the tour are design simulations.

### Amber ring preview

![Three simulated dials with the same white eyes and progressively brighter amber rings for one, two, and three or more waiting requests](docs/amber-pulse.gif)

The pulse stays at 3.8 seconds. One waiting chat gives a soft glow, two make it brighter, and three or more reach full brightness. Tap the eyes to see the oldest waiting request and your place in the queue.

## Try it without hardware

![Smart Attention simulator showing a completion smile, two requests arriving, a one-time approval and a deferral](docs/smart-attention.gif)

Clone the repo and open [simulator/watch.html](simulator/watch.html) locally. On macOS, run `open simulator/watch.html`. Press **Play demo** for the request sequence above, or tap the eyes and press **+ New request** while reading. The current request stays put as the counter changes.

This offline simulator uses sample chats and the firmware's C++ renderer and touch logic. It never connects to Codex. On hardware, the standard USB bridge supports **Open on Mac** and **Later**. **Allow once** and **Deny** require the optional permission hook.

## Using the dial

| Gesture | What happens |
| --- | --- |
| Tap the eyes | Open the first waiting request. With an empty queue, see all active agents. |
| Swipe up from home | Browse all agents, even when someone is waiting. Tap the header to filter by project, Needs you or Recent. |
| Tap the request counter or swipe vertically | Move between waiting chats. A new arrival leaves the current chat in place. |
| Tap **Later** | Move the request to the back of the local queue. Codex still needs a response. |
| Tap **Open on Mac** | Ask macOS to open the selected chat in Codex. Finish the decision there. |
| Swipe right or tap the chevron | Go back. Swipe left from the eyes to see up to 12 recent chats. |

Swipe down from the eyes when no requests are waiting to preview an expression. The [design guide](WATCH-DESIGN.md) covers the face, circular touch targets and usability checks.

## Terminal alternative for developers

Quit the menu bar app before running the terminal bridge. Use macOS, Codex Desktop, uv and the Waveshare ESP32-S3-Touch-LCD-1.28. For a dial **already running this firmware**, connect the USB cable and run the following from the repo root.

```sh
make setup
make ports
make live
```

The bridge follows local Desktop chats, subagents and automations. Use `.venv/bin/python scripts/live.py --serial SERIAL_NUMBER` to select one dial. Add `--cwd .` to follow only this folder or `--once` to print counts without opening USB. The bridge retries after USB interruptions. Stop it with Ctrl-C before updating or testing the board.

**New board?** Use the [Mac app’s first-install flow](docs/mac/README.md#first-install). The command-line updater requires an existing app1 installation. A standard PlatformIO upload can overwrite the factory demo.

### Optional physical approvals

The default bridge observes Desktop activity and opens chats on a physical tap. It leaves permissions to Codex. The experimental [PermissionRequest adapter](docs/permissions.md) can show **Allow once** and **More → Deny** for one explicitly configured shell command in one trusted folder. The simulated GIF uses friendly example questions. An eligible live request shows the literal command. No hook is installed by setup.

### Privacy and coverage

The Mac reads the local `state_5.sqlite` index in read-only mode and tails Codex session files. It checks roughly every 400 ms and considers up to 96 recently updated, non-archived Desktop sessions. It reads up to 2 MiB per file on first use. A quiet session expires after 20 minutes. Desktop storage formats can change. Remote-only work and unlogged requests may be missing.

USB carries short project and chat labels, a session key, a state and a progress label or action type. Chat IDs, chat bodies, reasoning and tool outputs stay off the board. The optional approval path also displays the configured command. Treat labels as private. The dial clears the roster on disconnect or after eight seconds without updates.

## Rebuilding the preview

Run `python3 simulator/watch/build.py` with Clang targeting wasm32 and wasm-ld. To regenerate [Smart Attention](docs/smart-attention.gif) from sample data, run `make demo-gif` with Node.js, NumPy, Pillow, fonttools and brotli installed. The recorder checks the screen transitions as it runs. The [reaction GIFs](docs/reactions/) and [amber comparison](docs/amber-pulse.gif) are separate design assets. Earlier [request](simulator/index.html) and [dial](simulator/dial.html) concepts are preserved separately.

## Build and verify

Run `make setup` once and `make test` to compile the dial, test the navigation logic and check the bridge and update guards. `make build` compiles only. Build products go under `.pio/build/waveshare-round/`. These commands leave the board alone.

Stop the bridge before using the serial port. For this board with the dial already in app1, use `make update PORT=/dev/cu.YOUR_PORT` to replace and verify only app1. The updater checks the expected partition table and both boot records. A standard PlatformIO upload can overwrite the factory app and bootloader. Avoid it on this board.

Run `make device-check PORT=/dev/cu.YOUR_PORT` to check the live agent list, detail and filters over USB, then return to the eyes. It does not test the physical glass. The optional `--frames` flag on `scripts/device_check.py` saves raw big-endian RGB565 frames containing private labels in the ignored `.tools/` folder.

The generated text bitmaps in `src/glyphs.h` use Geist from the simulator under [SIL OFL 1.1](OFL.txt). Regenerate them with `python3 scripts/fonts.py` using Pillow, fonttools and brotli.

## Development setup

- `make setup` installs PlatformIO and Espressif esptool into a project-local Python 3.13 environment using uv. The first build downloads the compiler, Arduino core and TFT_eSPI.
- `make ports` lists serial ports. The board uses a CH343 USB serial bridge (USB ID `1A86:55D3`). Close any serial monitor before accessing it with esptool.
- `make check-backup` checks the saved image against its SHA-256 checksum, without accessing USB.

## Board and factory demo

The tested ESP32-S3 reported revision 0.2, two 240 MHz cores, a 40 MHz crystal, 2 MB embedded PSRAM and 16 MB quad flash. The project uses the factory partition boundaries, including two 3 MiB application slots. Each application must fit in one slot.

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
