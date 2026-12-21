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
