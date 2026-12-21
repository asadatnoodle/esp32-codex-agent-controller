# Contributing to Agent Controller

You can work on the face, navigation and chat queue without a board. Open [the offline simulator](simulator/watch.html) locally and select **Play demo**. The [design guide](WATCH-DESIGN.md) shows the gestures, reactions and timing.

## Where to start

| Change | Start here | How to check it |
| --- | --- | --- |
| Expressions and status rings | `src/eyes.h`, `src/ring.h`, `mac/Eyes.cpp` | Check all six face colors and reduced motion. |
| Touch targets and navigation | `src/dial.h`, `tests/dial.cpp` | Rebuild the simulator and try a second request while the first is open. |
| Local activity or USB | `scripts/live.py`, `scripts/companion.py` | Add a synthetic event or simulated serial test under `tests/`. |
| Mac app and notch | `mac/Companion.swift`, `mac/Notch.swift`, `mac/Awake.swift` | Follow the [Mac build guide](docs/mac/README.md#build-from-source). |

## Before opening a pull request

1. With uv installed, run `make setup` and `make test` from the repository root. This builds the firmware and runs the C++ and Python tests without flashing a board.
2. For changes to the shared dial UI, run `python3 simulator/watch/build.py` with a wasm32-capable Clang and wasm-ld. Include the updated simulator.
3. Describe what changed and which checks you ran. Distinguish simulator results from tests on a real board. For visual changes, include a screenshot or short recording with fictional chats.

GitHub Actions checks the dial controls, shared face code, activity parser and permission adapter on Linux. The full firmware build, native app and USB hardware checks run locally.

## Keep reports safe

Use invented project names and chat titles. Omit flash backups, USB serial numbers, session files, local paths, credentials and private commands. For a firmware problem, include the board model, version and last successful step. Preserve the backup before trying recovery.
