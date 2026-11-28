#!/usr/bin/env bash
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"
require_setup
# La clave se lee en Python para que no aparezca en argumentos del proceso ni logs.
exec python3 "$ROOT/scripts/ota.py" "$(core_dir)/tools/espota.py" "$ROOT/build/Horno.ino.bin" "${1:-horno-esp32.local}"
