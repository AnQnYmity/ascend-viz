#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
pkill -f '[a]scendc-hardware-studio-server' || true
exec backend/build/ascendc-hardware-studio-server --port "${ASCENDC_STUDIO_PORT:-17860}" --web-root "$PWD/frontend/dist"