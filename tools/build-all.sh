#!/usr/bin/env bash
set -euo pipefail

# Run this from a Windows-native Geode build environment (for the first target),
# with Android NDK and both Geode Android binary sets installed.
geode build
geode build -p android64
geode build -p android32
printf '\nAll requested platform builds completed.\n'
