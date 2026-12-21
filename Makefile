export PLATFORMIO_CORE_DIR := $(CURDIR)/.tools/platformio
export UV_CACHE_DIR := $(CURDIR)/.tools/uv-cache
export PIP_CACHE_DIR := $(CURDIR)/.tools/pip-cache

.PHONY: build setup ports check-backup

build:
	.venv/bin/pio run

setup:
	@test -x .venv/bin/python || uv venv --python python3.13 .venv
	uv pip install --python .venv/bin/python -r requirements.txt

ports:
	.venv/bin/pio device list

check-backup:
	cd backups/2026-12-21 && shasum -a 256 -c SHA256SUMS

.PHONY: live bridge test device-check update
live:
	.venv/bin/python scripts/live.py
bridge:
	.venv/bin/python scripts/bridge.py

test: build
	$(CXX) -std=c++11 -Wall -Wextra tests/dial.cpp -o .tools/test-dial
	.tools/test-dial
	.venv/bin/python -m unittest discover -s tests

device-check:
	@test -n "$(PORT)" || (echo 'Set PORT to the dial serial port'; exit 1)
	.venv/bin/python scripts/device_check.py "$(PORT)"

update: test
	@test -n "$(PORT)" || (echo 'Set PORT to the dial serial port'; exit 1)
	.venv/bin/python scripts/update.py "$(PORT)"

.PHONY: demo-gif
demo-gif:
	python3 simulator/watch/build.py
	node simulator/watch/record.cjs > .tools/record.jsonl
	python3 simulator/watch/animate.py

.PHONY: mac-app mac-power-test
mac-power-test:
	mkdir -p .tools/mac/ModuleCache
	swiftc -parse-as-library -module-cache-path "$(CURDIR)/.tools/mac/ModuleCache" mac/Awake.swift tests/AwakeTests.swift -o .tools/mac/check-awake
	.tools/mac/check-awake

mac-app: test mac-power-test
	uv pip install --python .venv/bin/python pyinstaller==6.16.0
	bash mac/build-helper.sh
	bash mac/build-ui.sh
	bash mac/package.sh
