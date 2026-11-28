#!/usr/bin/env bash
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"
for dependency in git curl python3 g++ make; do
    command -v "$dependency" >/dev/null || { echo "Falta $dependency; instalar con apt." >&2; exit 1; }
done
if ! command -v "$CLI" >/dev/null; then
    case $(uname -m) in
        x86_64) arch=Linux_64bit;; aarch64) arch=Linux_ARM64;;
        *) echo 'Arquitectura no contemplada; instalar Arduino CLI oficial.' >&2; exit 1;;
    esac
    version=$(lock cli)
    archive="arduino-cli_${version}_${arch}.tar.gz"
    tmp=$(mktemp -d)
    trap 'rm -rf -- "$tmp"' EXIT
    url="https://github.com/arduino/arduino-cli/releases/download/v$version"
    curl -fsSL "$url/$archive" -o "$tmp/$archive"
    curl -fsSL "$url/arduino-cli_${version}_checksums.txt" -o "$tmp/checksums.txt"
    (cd "$tmp"; python3 - "$archive" <<'PY'
import hashlib, pathlib, sys
name = sys.argv[1]
expected = [l.split()[0] for l in pathlib.Path('checksums.txt').read_text().splitlines()
            if l.split()[-1] == name]
if len(expected) != 1 or hashlib.sha256(pathlib.Path(name).read_bytes()).hexdigest() != expected[0]:
    raise SystemExit('Checksum Arduino CLI invalido')
PY
    tar -xzf "$archive" arduino-cli)
    mkdir -p "$HOME/.local/bin"
    install -m 755 "$tmp/arduino-cli" "$HOME/.local/bin/arduino-cli"
fi
mkdir -p "$ROOT/.arduino/sketchbook"
# Configuracion propia: reutiliza los paquetes del CLI sin sobrescribir su configuracion.
if [[ ! -f "$CONFIG" ]]; then
    data=$("$CLI" config get directories.data)
    python3 - "$ROOT" "$data" <<'PY'
import json, pathlib, sys
root = pathlib.Path(sys.argv[1])
lock = json.loads((root/'toolchain.lock').read_text())
(root/'.arduino/config.json').write_text(json.dumps({
    'board_manager': {'additional_urls': [lock['index']]},
    'directories': {'data': sys.argv[2].strip(), 'user': str(root/'.arduino/sketchbook')}
}, indent=2)+'\n')
PY
fi
require_setup
if ! arduino core list --format json | python3 -c 'import json,sys; d=json.load(sys.stdin); sys.exit(not any(p["id"]==sys.argv[1] and p["installed_version"]==sys.argv[2] for p in d.get("platforms",[])))' "$(lock core)" "$(lock core_version)"; then
    arduino core update-index
    arduino core install "$(lock core)@$(lock core_version)"
fi
arduino lib update-index
mapfile -t libraries < <(python3 - "$ROOT/toolchain.lock" <<'PY'
import json,sys
for name, version in json.load(open(sys.argv[1]))['libraries'].items():
    print(name+'@'+version)
PY
)
# Todas las dependencias transitivas estan enumeradas y fijadas en el lock.
arduino lib install --no-deps "${libraries[@]}"
lcd="$ROOT/.arduino/sketchbook/libraries/LiquidCrystal_I2C"
lcd_commit=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["lcd"]["commit"])' "$ROOT/toolchain.lock")
if [[ ! -d "$lcd" ]]; then
    git clone --quiet https://github.com/markub3327/LiquidCrystal_I2C.git "$lcd"
    git -C "$lcd" checkout --quiet "$lcd_commit"
fi
[[ $(git -C "$lcd" rev-parse HEAD) == "$lcd_commit" && -z $(git -C "$lcd" status --porcelain) ]] || {
    echo 'La biblioteca LCD local difiere del lock; revisar sin sobrescribir cambios.' >&2; exit 1;
}
"$CLI" version
arduino core list
arduino lib list
python3 "$ROOT/scripts/verify-toolchain.py" "$CLI"
echo 'Toolchain lista. Secrets.h es local; completar desde Secrets.example.h si falta.'
