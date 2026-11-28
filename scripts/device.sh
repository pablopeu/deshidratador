#!/usr/bin/env bash
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"
require_setup
action=${1:?Accion requerida}
if [[ "$action" == ports ]]; then
    arduino board list
    if [[ -d /dev/serial/by-id ]]; then ls -l /dev/serial/by-id; fi
    if command -v avahi-resolve >/dev/null; then
        timeout 5 avahi-resolve -4 -n horno-esp32.local || true
    fi
    exit 0
fi
port=${2:-}
if [[ -z "$port" ]]; then
    mapfile -t candidates < <(python3 - <<'PY'
import glob,os
ports=glob.glob('/dev/serial/by-id/*') or (glob.glob('/dev/ttyUSB*')+glob.glob('/dev/ttyACM*'))
for port in sorted({os.path.realpath(p):p for p in ports}.values()): print(port)
PY
    )
    # Un unico puerto sigue requiriendo identidad de placa inequívoca.
    if [[ ${#candidates[@]} != 1 ]]; then
        printf 'Indicar PORT=/dev/serial/by-id/...; candidatos: %s\n' "${candidates[*]:-ninguno}" >&2
        exit 1
    fi
    port=${candidates[0]}
    if [[ "$port" != /dev/serial/by-id/* || ! $(basename "$port") =~ (ESP32|esp32|Espressif) ]]; then
        echo "Puerto sin identidad ESP32 inequivoca: $port. Indicar PORT explicitamente." >&2; exit 1
    fi
fi
[[ -c "$port" && -r "$port" && -w "$port" ]] || {
    echo "Sin acceso a $port. Revisar stat, id y grupo del puerto (normalmente dialout)." >&2; exit 1;
}
case "$action" in
    usb)
        if command -v fuser >/dev/null && fuser "$port" >/dev/null 2>&1; then
            echo 'Puerto ocupado; cerrar el monitor antes de cargar.' >&2; exit 1
        fi
        arduino upload --fqbn "$(lock fqbn)" --port "$port" --input-dir "$ROOT/build" "$ROOT/Horno";;
    monitor) arduino monitor --port "$port" --config baudrate=115200;;
    *) echo 'Accion desconocida' >&2; exit 1;;
esac
