#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-build}"

cd "$ROOT_DIR"
exec "$BUILD_DIR/server/hostfsd" --config config.json "$@"
