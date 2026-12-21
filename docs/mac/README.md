# Agent Controller for Mac

[Download the Apple silicon preview](https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/tag/v0.1.0-beta.1) for macOS 14 or later. This is a community project for Codex Desktop. The DMG includes the app, a local USB service and firmware for one supported board. It does not require a separate Python or PlatformIO installation.

**Distribution status.** This preview has an ad-hoc signature. Apple has not notarized it. Gatekeeper may prevent it from opening. Check the SHA-256 digest against the release assets. For a local build, see [Build from source](#build-from-source).

## Connect an existing dial

Open the disk image, drag Agent Controller to Applications and launch the copied app. Start Codex Desktop, close any serial monitor or terminal bridge, and connect a dial with a USB data cable.

If the display already shows the eyes, select **Connect existing dial**, choose a project folder or **All projects**, and click **Connect to Codex**. The app remembers the paired USB serial number. **Disconnect** forgets that pairing. **Quit** stops monitoring and keeps the pairing for next launch.

![Project selection and live counts, with sample data](connect.png)

The menu bar shows the connection status. On a MacBook with a camera cutout, click the small face beneath it to bring back the window. To hide that face, turn off **Notch eyes**. **Open at login** is optional.

## First install

![A detected USB device and a compatible factory board, shown with sample data](setup.png)

Use only the **Waveshare ESP32-S3-Touch-LCD-1.28** with 16 MB flash and the matching factory software. A compatible USB chip alone cannot identify the display. The app checks the bootloader, partition layout, factory demo, boot records and unused second slot. Another factory revision can be refused even if the model name matches.

1. Select **Check firmware**. The check restarts the board without writing flash.
2. If the board matches, review **Install firmware**. Keep the USB cable connected and the Mac awake. A full backup at the conservative USB speed can take about 25 minutes.
3. The app saves a private snapshot in `~/Library/Application Support/Agent Controller/Backups/`, verifies it against the board, then writes and verifies the new image in the second slot. It selects that slot only after verification. Keep backups private. They can contain credentials.
4. After the board restarts and replies, choose **Connect to Codex**. For a later update, disconnect in the app and use **Check firmware** again.

**Switch to factory demo** selects the preserved demo on an already installed dial. It retains the second application and does not restore a full flash snapshot. If an operation fails, keep the backup and check the board again. Do not erase the flash or upload a different partition table.

## Reconnection and privacy

![The waiting screen during USB loss and an amber request after reconnection, with sample data](reconnect.png)

Unplug the dial without choosing **Disconnect**. The Mac face continues following local activity while the app waits for the same USB serial number. After the dial comes back, the app checks its protocol and sends a fresh list. **Connected to Codex** appears only after the board acknowledges the list.

The app reads local Codex Desktop session data. It sends short project, chat and activity labels over USB. Use a trusted dial. A physical tap can open a known chat on the Mac. The app leaves approvals in Codex. It does not install a permission hook.

The preview was tested on a configured dial. The first-install and factory-switch paths were exercised against a copy of a factory image. The five-second disconnect test used two separate pseudo-terminals. A physical unplug and replug on this build remains unverified.

## Build from source

On an Apple silicon Mac with Xcode, uv and Python 3.13 available, run the following from the repository root.

```sh
make setup
make mac-app
```

The build runs tests, compiles the ESP32 program and SwiftUI app, bundles the USB helper, and creates the DMG and checksum under `dist/`. This process does not flash a board. The USB helper sources and third-party notices are included in the app under `Contents/Resources/USB-service-sources.zip`. Use `DIAL_TEST_GAP=5 make test` to repeat the simulated cable-loss test.
