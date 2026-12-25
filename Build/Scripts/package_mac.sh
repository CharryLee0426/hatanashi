#!/bin/sh
# Packages Hatanashi for macOS (arm64), then starts the packaged game with -HataSmoke and requires its PASS line.
#   Build/Scripts/package_mac.sh [--config Development|Shipping] [--engine DIR] [--smoke-timeout SECONDS] [--jobs N]
#                               [--autoplay slice boss:real death save] [--test-only]
# To build with a second Xcode:
#   DEVELOPER_DIR=/Applications/Xcode_26.6.app/Contents/Developer Build/Scripts/package_mac.sh
set -eu
[ "$(uname -s)" = Darwin ] || { echo "package_mac.sh runs on macOS only" >&2; exit 2; }
if [ -n "${DEVELOPER_DIR:-}" ]; then
	[ -x "$DEVELOPER_DIR/usr/bin/xcodebuild" ] || { echo "DEVELOPER_DIR has no usr/bin/xcodebuild: $DEVELOPER_DIR" >&2; exit 2; }
	export DEVELOPER_DIR
fi
exec python3 "$(cd "$(dirname "$0")" && pwd)/package.py" "$@"
