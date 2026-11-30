#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
mockup_host=${MOCKUP_HOST:-$(ip -4 route get 1.1.1.1 | awk '{for(i=1;i<=NF;i++) if($i=="src") {print $(i+1); exit}}')}
mockup_port=${MOCKUP_PORT:-8135}
if [[ -z "$mockup_host" ]]; then
    echo 'No se encontro IP local. Indicar MOCKUP_HOST con la IP LAN.' >&2
    exit 1
fi
echo "Mockup local: http://$mockup_host:$mockup_port/"
echo 'Solo sirve la carpeta mockup. Ctrl+C termina el servidor.'
exec python3 -m http.server "$mockup_port" --bind "$mockup_host" --directory "$ROOT/mockup"
