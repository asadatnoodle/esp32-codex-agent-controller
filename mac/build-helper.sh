#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PYINSTALLER_CONFIG_DIR="$PWD/.tools/pyinstaller-cache"
.venv/bin/python -m PyInstaller --noconfirm --clean --onedir --name DialService \
  --distpath .tools/mac/dist --workpath .tools/mac/build --specpath .tools/mac \
  --collect-data esptool --exclude-module platformio --exclude-module tkinter \
  --exclude-module matplotlib --exclude-module numpy scripts/companion.py
