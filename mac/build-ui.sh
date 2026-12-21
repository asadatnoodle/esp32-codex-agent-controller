#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .tools/mac/ModuleCache
clang++ -std=c++17 -O2 -target arm64-apple-macosx26.0 -c mac/Eyes.cpp -o .tools/mac/Eyes.o
swiftc -import-objc-header mac/Eyes.h .tools/mac/Eyes.o -lc++ -parse-as-library -swift-version 5 -target arm64-apple-macosx26.0 -module-cache-path "$PWD/.tools/mac/ModuleCache" mac/Controller.swift mac/Notch.swift mac/Companion.swift mac/Awake.swift -o .tools/mac/AgentController
