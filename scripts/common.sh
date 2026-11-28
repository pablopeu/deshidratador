#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
export PATH="$HOME/.local/bin:$PATH"
lock() { python3 -c 'import json,sys; v=json.load(open(sys.argv[1])); print(v[sys.argv[2]])' "$ROOT/toolchain.lock" "$1"; }
CLI=${ARDUINO_CLI:-arduino-cli}
CONFIG="$ROOT/.arduino/config.json"
arduino() { "$CLI" --config-file "$CONFIG" "$@"; }
require_setup() {
    [[ -f "$CONFIG" ]] || { echo 'Ejecutar make setup primero.' >&2; exit 1; }
    [[ $("$CLI" version --format json | python3 -c 'import json,sys; print(json.load(sys.stdin)["VersionString"])') == "$(lock cli)" ]] || {
        echo 'Arduino CLI no coincide con toolchain.lock. Ejecutar make setup.' >&2; exit 1;
    }
}
core_dir() {
    local data
    data=$(arduino config get directories.data)
    printf '%s/packages/esp32/hardware/esp32/%s\n' "$data" "$(lock core_version)"
}
