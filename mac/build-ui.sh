#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .tools/mac/ModuleCache
swiftc -parse-as-library -swift-version 5 -target arm64-apple-macosx14.0 -module-cache-path "$PWD/.tools/mac/ModuleCache" mac/Controller.swift mac/Notch.swift -o .tools/mac/AgentController
