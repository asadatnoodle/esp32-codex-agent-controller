# Agent Controller for Mac

[Download 0.3.1 for Apple silicon](https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/download/v0.3.1/Agent-Controller-arm64.dmg) · [Release notes and checksum](https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/tag/v0.3.1) · [Build from source](#build-from-source)

**Upgrading from 0.3.0?** Version 0.3.1 removes the extra outline around the Mac window. Quit Agent Controller from Settings, replace it in Applications, then reopen it. No firmware update is needed for this fix.

Requires **macOS 26 or later**, Codex Desktop and a compatible Waveshare board. The disk image includes the app, USB service and firmware. You don’t need to install Python or PlatformIO to use it. The [earlier beta for macOS 14](https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/tag/v0.1.0-beta.1) uses the previous interface.

## Verify the download

> [!IMPORTANT]
> The app is ad-hoc signed. Apple has not notarized it and Gatekeeper may prevent it from opening. The checksum verifies that your copy matches the release file. It does not establish the publisher’s identity.

Download the DMG and its [SHA-256 file](https://github.com/asadatnoodle/esp32-codex-agent-controller/releases/download/v0.3.1/Agent-Controller-arm64.dmg.sha256) into Downloads, then run the following in Terminal.

```sh
cd ~/Downloads
shasum -a 256 -c Agent-Controller-arm64.dmg.sha256
```

Continue only if the result says `OK`. Drag **Agent Controller** to Applications and open the copy there. Launch Codex Desktop, close any serial monitor or terminal bridge and connect one board with a USB data cable.

## Connect an existing dial

If the screen already shows the agent eyes, choose **Connect existing dial**. Choose **All projects** or a folder, then click **Connect to Codex**. The app remembers the USB serial number. **Disconnect dial** forgets the pairing. **Quit** stops monitoring and retains the pairing for next launch.

<p align="center"><img src="connect.png" width="472" alt="Connected Mac app showing sample Storefront, Mobile and Docs chats with an amber waiting request"></p>

Choose a chat to open it in Codex. Click **Keep in menu bar** to hide the window. Use the sliders in the top-right corner for Settings.

*These screenshots show the native views with sample data. The menu bar around the notch is simulated.*

## MacBook notch

<img src="compact.png" width="738" alt="Compact notch with a main face and four individual chat faces to the right of the camera">

On a MacBook with a camera cutout, the face sits beside the camera. Click it to see active chats. Select a chat on the right to see its activity on the left. Click the large detail to open that chat in Codex.

<img src="notch.png" width="738" alt="Expanded notch with Storefront selected and three other chats visible">

Use the arrows to page through more than four active chats. When all is quiet, the picker shows recent chats. Press Escape or click outside to close it.

## Settings

<p align="center"><img src="settings.png" width="290" alt="Face color, notch placement, login and sleep settings"></p>

- **Face color** changes the background of the eyes on all three surfaces. Choose Black (default), Graphite, Midnight, Plum, Pine or Merlot. The Mac resends your choice when the dial reconnects. The [status rings](../../WATCH-DESIGN.md#seven-reactions) keep their meanings.
- **Notch eyes** controls the matte black notch independently of the Liquid Glass window. **Split across camera** puts the main face on the left and small faces on the right. Leave it off when app menus reach the camera.
- **Open at login** starts the companion when you sign in.
- **Keep Mac awake** is on by default. It prevents idle system sleep while the paired dial is connected and at least one monitored chat is thinking or working. The app releases its request when work stops, only waiting or blocked chats remain, the dial disconnects or the app quits. Display sleep, manual sleep and lid behavior stay unchanged.

## First install

Use only the **Waveshare ESP32-S3-Touch-LCD-1.28** with 16 MB flash and matching factory software. A compatible USB chip alone cannot identify the display. The app checks the bootloader, partition layout, factory demo, boot records and unused second slot. It may refuse a different factory revision of the same model.

<p align="center">
  <img src="setup.png" width="345" alt="USB detection screen with Connect existing dial and Check firmware">
  <img src="install.png" width="345" alt="Compatible board screen explaining the private backup before installation">
</p>

1. Choose **Check firmware**. This restarts the board without writing flash.
2. Once compatibility is confirmed, review **Install firmware**. Keep the cable connected, the lid open and the Mac awake. A full backup can take about 25 minutes. The automatic sleep setting applies to active chats after setup.
3. The app saves a snapshot in `~/Library/Application Support/Agent Controller/Backups/`, verifies it against the board, then writes and verifies the dial in the second slot. It selects that slot only after verification. Keep backups private. They can contain credentials.
4. After the board restarts and replies, select a project scope and choose **Connect to Codex**.

## Update an existing dial

Versions 0.3.0 and 0.3.1 bundle the same [motion and touch reactions](../../README.md#how-the-dial-reacts). Replacing the Mac app alone leaves the firmware on the board unchanged. Skip the update if your dial already has these reactions.

Quit the old app before replacing it in Applications. Launch the new version. If already paired, open **Settings → Disconnect dial**. Choose **Check firmware → Update firmware** and keep the board connected until verification finishes. Reconnect to Codex to sync the selected color. To try the update, leave the dial still for about 17 seconds, then lift it or tap once. Stroke the face back and forth without lifting your finger to see the hearts.

**Switch to factory demo** selects the preserved demo and keeps the second application. A complete flash restore is a separate operation. If setup pauses, preserve your backup and check the board again. Avoid erasing flash or uploading another partition table.

## Reconnection and privacy

Unplugging the dial keeps the Mac face active. The app waits for the same USB serial number, checks the protocol and sends a fresh list when the dial returns. The app reports a live connection after the board acknowledges the list.

The app reads local Codex Desktop session data and sends short project, chat and activity labels over USB. Use a trusted dial. Tapping a known chat can open it on your Mac. Approvals stay in Codex. The installer leaves permission hooks untouched.

The app was tested with a configured dial. First install and factory switching were exercised against a copy of a factory image. A five-second disconnect test used two pseudo-terminals. Physical unplug and replug remains unverified on this build.

## Build from source

Use an Apple silicon Mac with macOS 26 or later, Xcode with the macOS 26 SDK, uv and Python 3.13. Run these commands from the repository root.

```sh
make setup
make mac-app
```

This runs tests, builds firmware and the SwiftUI app, bundles the USB helper and writes the DMG and checksum under `dist/`. It leaves the board untouched. The app bundles the USB helper sources and third-party notices under `Contents/Resources/`. Run `DIAL_TEST_GAP=5 make test` to repeat the simulated disconnect and `make mac-power-test` to verify the idle sleep assertion.
