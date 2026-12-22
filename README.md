<h1 align="center">ESP32 Codex Agent Controller</h1>

<p align="center">See when Codex needs you, from a round touchscreen on your desk or the notch on your MacBook.</p>

<p align="center">
  <a href="https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/asadatnoodle/esp32-codex-agent-controller?color=8064bf"></a>
  <a href="https://github.com/asadatnoodle/esp32-codex-agent-controller/actions/workflows/checks.yml"><img alt="Dial and bridge checks" src="https://github.com/asadatnoodle/esp32-codex-agent-controller/actions/workflows/checks.yml/badge.svg?branch=main"></a>
  <a href="docs/mac/README.md"><img alt="macOS 26 or later on Apple silicon" src="https://img.shields.io/badge/macOS_26%2B-Apple_silicon-303136?logo=apple"></a>
  <a href="#board-and-factory-demo"><img alt="Waveshare ESP32-S3" src="https://img.shields.io/badge/Waveshare-ESP32--S3-3276ab"></a>
  <a href="LICENSE"><img alt="MIT license" src="https://img.shields.io/badge/license-MIT-35845a"></a>
</p>

<p align="center">
  <strong><a href="https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/download/v0.3.0/Agent-Controller-arm64.dmg">Download for Mac</a></strong> ·
  <a href="#how-the-dial-reacts">New reactions</a> ·
  <a href="docs/mac/README.md">Setup guide</a> ·
  <a href="#try-it-without-hardware">Simulator</a> ·
  <a href="WATCH-DESIGN.md">Design guide</a> ·
  <a href="CONTRIBUTING.md">Contribute</a>
</p>

<p align="center"><img src="docs/mac/notch.png" width="738" alt="Expanded MacBook notch showing four Codex chats and a checkout task waiting for permission"></p>

One chat is running tests. Another needs a decision. The eyes turn toward you and the ring pulses amber. **Click the notch** to see which chat is waiting, or **tap the dial** to read the request. Choose **Open on Mac** to pick up that chat in Codex.

## How the dial reacts

Leave the dial on your desk and the eyes drift shut. Pick it up and they blink awake. The ring keeps showing what Codex is doing, even when the eyes are asleep.

| Sleep and wake | Tilt and set down |
| :---: | :---: |
| <img src="docs/reactions/sleep-wake.gif" width="350" alt="The eyes fade, the blue work ring stays lit and lifting the dial wakes the eyes"> | <img src="docs/reactions/tilt-land.gif" width="350" alt="The eyes lean against a sideways tilt and compress briefly on landing"> |
| After 15 seconds of stillness, the eyes start to close. Lift the dial or tap once to wake it. | Tilt the dial slowly. The eyes lean to balance, then bounce as the dial settles. |
| **Shake** | **Pet** |
| <img src="docs/reactions/shake.gif" width="350" alt="The eyes wobble after a short shake and turn red after repeated shaking while the blue ring stays lit"> | <img src="docs/reactions/pet.gif" width="350" alt="A touch moves back and forth across the face and two pink hearts beat inside a lilac ring"> |
| Move it gently from side to side. The eyes get dizzy, then turn grumpy if you keep going. | Stroke left, right, then left in one continuous touch. The eyes soften and turn into two beating hearts. |

*Simulations use the firmware’s eye and ring renderer. The sleep loop skips most of the initial wait. Blue means working and lilac means thinking.*

These reactions happen on the dial. The notch and Mac app keep showing the underlying chat state. A new request wakes the eyes and turns the ring amber. [See the gesture details](WATCH-DESIGN.md#physical-reactions-on-the-dial).

## The Mac app and the dial

<p align="center">
  <img src="docs/mac/connect.png" width="350" alt="Agent Controller dashboard with a connected dial and chats across three projects">
  &nbsp;&nbsp;
  <img src="docs/mac/settings.png" width="278" alt="Agent Controller settings with six face colors, notch layout and idle sleep controls">
</p>

*Native Mac views with sample chats. The notch preview uses a simulated menu bar.*

- **Follow one project or all of them.** The Liquid Glass window lists active and recent chats. Click a row to open it in Codex. Keep the app in the menu bar when you’re done.
- **See several agents at once.** The matte black notch shows up to four small faces beside the camera. Expand it to browse the rest. The Mac keeps watching your chats if you unplug the dial.
- **Choose a face color.** Black, Graphite, Midnight, Plum, Pine and Merlot work across the app, notch and updated dial. Each keeps the white eyes and status rings distinct.
- **Keep the Mac awake during work.** With the dial connected, thinking or working chats prevent idle system sleep by default. The display can still sleep. Turn this off in Settings.

## Get started

You’ll need an Apple silicon Mac running **macOS 26 or later**, Codex Desktop, a **Waveshare ESP32-S3-Touch-LCD-1.28** with 16 MB flash and a USB data cable.

> [!IMPORTANT]
> [Agent Controller 0.3.0](https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/tag/v0.3.0) is ad-hoc signed and hasn’t been notarized by Apple. Gatekeeper may block it. [Verify the download or build from source](docs/mac/README.md#verify-the-download).

1. Open the DMG, drag **Agent Controller** to Applications and launch it. Start Codex Desktop and plug in one board.
2. For a new board, choose **Check firmware** and follow the [first install and backup guide](docs/mac/README.md#first-install). For an older dial, [update the firmware](docs/mac/README.md#update-an-existing-dial) to enable motion and petting. If the latest firmware is already installed, choose **Connect existing dial**.
3. Select **All projects** or choose a folder, then click **Connect to Codex**. Click the eyes beside the camera or tap the round screen to explore your chats.

## The agent’s design language

The entire circle is the face. The Mac and ESP32 share seven Codex expressions. An awake, idle face has a dark rim. On the sleeping dial, a faint neutral glow indicates idle. Lilac means thinking and blue means working. Amber asks for your attention. A coral double pulse signals an error, a green smile marks a finished turn and silver marks an interruption.

![Simulation of the seven expressions and rings on the dial](docs/reactions/tour.gif)

[See each reaction, its timing and how the dial handles several chats](WATCH-DESIGN.md#seven-reactions).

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
| Tap the sleeping dial | Wake the eyes and stay on the face. |
| Tap the eyes | Open the first waiting request. With an empty queue, see all active agents. |
| Swipe up from home | Browse all agents, even when someone is waiting. Tap the header to filter by project, Needs you or Recent. |
| Tap the request counter or swipe vertically | Move between waiting chats. A new arrival leaves the current chat in place. |
| Tap **Later** | Move the request to the back of the local queue. Codex still needs a response. |
| Tap **Open on Mac** | Ask macOS to open the selected chat in Codex. Finish the decision there. |
| Swipe right or tap the chevron | Go back. Swipe left from the eyes to see up to 12 recent chats. |

Swipe down from the eyes when no requests are waiting to preview an expression. The [design guide](WATCH-DESIGN.md) covers the face, circular touch targets and usability checks.

## Developer guide

<details>
<summary>Terminal bridge, optional approvals and privacy</summary>

### Terminal bridge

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

</details>

<details>
<summary>Simulator, firmware builds and device checks</summary>

### Rebuilding the preview

Run `python3 simulator/watch/build.py` with Clang targeting wasm32 and wasm-ld. To regenerate [Smart Attention](docs/smart-attention.gif) from sample data, run `make demo-gif` with Node.js, NumPy, Pillow, fonttools and brotli installed. The recorder checks the screen transitions as it runs. The [reaction GIFs](docs/reactions/) and [amber comparison](docs/amber-pulse.gif) are separate design assets. Earlier [request](simulator/index.html) and [dial](simulator/dial.html) concepts are preserved separately.

### Build and verify

Run `make setup` once and `make test` to compile the dial, test the navigation logic and check the bridge and update guards. `make build` compiles only. Build products go under `.pio/build/waveshare-round/`. These commands leave the board alone.

Stop the bridge before using the serial port. For this board with the dial already in app1, use `make update PORT=/dev/cu.YOUR_PORT` to replace and verify only app1. The updater checks the expected partition table and both boot records. A standard PlatformIO upload can overwrite the factory app and bootloader. Avoid it on this board.

Run `make device-check PORT=/dev/cu.YOUR_PORT` to check the live agent list, detail and filters over USB, then return to the eyes. It does not test the physical glass. The optional `--frames` flag on `scripts/device_check.py` saves raw big-endian RGB565 frames containing private labels in the ignored `.tools/` folder.

The generated text bitmaps in `src/glyphs.h` use Geist from the simulator under [SIL OFL 1.1](licenses/Geist-OFL.txt). Regenerate them with `python3 scripts/fonts.py` using Pillow, fonttools and brotli.

### Development setup

- `make setup` installs PlatformIO and Espressif esptool into a project-local Python 3.13 environment using uv. The first build downloads the compiler, Arduino core and TFT_eSPI.
- `make ports` lists serial ports. The board uses a CH343 USB serial bridge (USB ID `1A86:55D3`). Close any serial monitor before accessing it with esptool.
- `make check-backup` checks the saved image against its SHA-256 checksum, without accessing USB.

</details>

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

<details>
<summary>Backup and recovery</summary>


On this unit, app0 at `0x10000` contains the factory demo. The dial occupies app1 at `0x310000`. The factory boot record remains at `0xe000` and the second boot record at `0xf000` selects the dial. Preserve both application slots and the verified full backup before any recovery work.

Keep `backups/` private. A full flash image can include device settings and credentials. Copy both `factory.bin` and `SHA256SUMS` to private storage if you need a second copy. They are excluded from Git.

To take another snapshot, run `.venv/bin/python scripts/backup.py PORT backups/NEW-FOLDER` with the current serial port and a fresh folder. The reader resets the board, reads in 128 KiB blocks and verifies the whole image against flash before naming it `factory.bin`. A file ending in `.partial` is incomplete or unverified.

For recovery on this same board, first check the checksum and back up anything newer. Restoring replaces the entire current flash. Use Espressif esptool with the full 16 MiB image at offset `0x0`, then compare it with `verify-flash`. A normal build never restores or uploads firmware.

See the [Waveshare pinout and specifications](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.28) and [Espressif flash commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html).

</details>

## Contributing

[Report a bug](https://github.com/asadatnoodle/esp32-codex-agent-controller/issues/new/choose) or see the [contribution guide](CONTRIBUTING.md) for the simulator, source layout and test commands. Please use sample chats in public screenshots and keep device backups private.

## License and credits

Agent Controller is an independent community project released under the [MIT License](LICENSE). The eyes draw on [Bloub](licenses/bloub-MIT.txt) by Jérémy Perret. Geist and the generated glyphs use the [SIL Open Font License](licenses/Geist-OFL.txt). The Mac app includes third-party notices for its bundled USB service.
