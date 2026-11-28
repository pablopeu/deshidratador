#!/usr/bin/env bash
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"
require_setup
python3 "$ROOT/scripts/verify-toolchain.py" "$CLI"
[[ -f "$ROOT/Horno/Secrets.h" ]] || { echo 'Copiar Horno/Secrets.example.h a Horno/Secrets.h y completar claves locales.' >&2; exit 1; }
python3 - "$ROOT" <<'PY'
import pathlib,re,sys
root=pathlib.Path(sys.argv[1])
version=re.search(r'VERSION\[\] = "([^"]+)"', (root/'Horno/Version.h').read_text())[1]
if (root/'Horno/Horno.ino').read_text().splitlines()[0] != '// Horno de deshidratacion ESP32 - v'+version:
    raise SystemExit('Version del encabezado desincronizada')
PY
mkdir -p "$ROOT/build"
arduino compile --fqbn "$(lock fqbn)" --jobs "${JOBS:-2}" --build-path "$ROOT/build/cache" --output-dir "$ROOT/build" "$ROOT/Horno" 2>&1 | tee "$ROOT/build/compile.log"
python3 "$ROOT/scripts/check-build.py" "$ROOT" "$(core_dir)"
