#!/usr/bin/env bash
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"
require_setup

build_only=false
if [[ ${1:-} == --build-only ]]; then
    build_only=true
    shift
fi
if (( $# > 1 )) || [[ ${1:-} == -* ]]; then
    echo 'Uso: scripts/ota-latest.sh [--build-only] [HOST]' >&2
    exit 2
fi
target=${1:-horno-esp32.local}
[[ -f "$ROOT/Horno/Secrets.h" ]] || {
    echo 'Falta Horno/Secrets.h con las claves locales del equipo.' >&2
    exit 1
}

tag=$(gh api repos/pablopeu/deshidratador/releases/latest \
    --jq 'select(.draft == false and .prerelease == false) | .tag_name')
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || {
    echo 'GitHub no devolvió un tag de release estable válido.' >&2
    exit 1
}
git -C "$ROOT" fetch --no-tags origin "refs/tags/$tag:refs/tags/$tag"
commit=$(git -C "$ROOT" rev-parse --verify "refs/tags/$tag^{commit}")

# Un unico worktree para la ultima release, conservado entre corridas: si el envio OTA
# falla, repetir el comando reutiliza el binario en vez de recompilar. El sello guarda
# con que se compilio (tag, Secrets.h local y version del CLI); si algo cambia, recompila.
ota_tree="$ROOT/.local/ota-latest"
sello="$ROOT/.local/ota-latest.sello"
mkdir -p "$ROOT/.local"
if [[ -e "$ota_tree" && ! -f "$ota_tree/.git" ]]; then
    echo "$ota_tree existe y no es un worktree; revisarlo a mano antes de continuar." >&2
    exit 1
fi
if [[ ! -d "$ota_tree" ]]; then
    git -C "$ROOT" worktree prune
    git -C "$ROOT" worktree add --detach "$ota_tree" "$commit"
fi
# Las fuentes del tag no deben tener ediciones: el binario tiene que ser el de la release.
if [[ -n "$(git -C "$ota_tree" status --porcelain --untracked-files=no)" ]]; then
    echo "El worktree $ota_tree tiene fuentes modificadas; no se compila ni se envia." >&2
    echo "Para volver al tag: git -C $ota_tree reset --hard" >&2
    exit 1
fi
if [[ "$(git -C "$ota_tree" rev-parse HEAD)" != "$commit" ]]; then
    git -C "$ota_tree" checkout --quiet --detach "$commit"
fi
# -n reemplaza el enlace anterior en vez de escribir dentro de la biblioteca compartida.
ln -sfn "$ROOT/.arduino" "$ota_tree/.arduino"
ln -sfn "$ROOT/Horno/Secrets.h" "$ota_tree/Horno/Secrets.h"

esperado=$(printf '%s\n%s\n%s\n' "$commit" \
    "$(sha256sum "$ROOT/Horno/Secrets.h" | cut -d' ' -f1)" "$("$CLI" version --format json)")
if [[ -f "$ota_tree/build/Horno.ino.bin" && -f "$sello" && "$(cat "$sello")" == "$esperado" ]]
then
    printf 'Compilacion de %s (%s) ya disponible; no se recompila.\n' "$tag" "${commit:0:7}"
else
    printf 'Compilando %s (%s)\n' "$tag" "${commit:0:7}"
    make -C "$ota_tree" build
    printf '%s\n' "$esperado" > "$sello"
fi

if "$build_only"; then
    echo 'Compilación verificada. No se inició una conexión OTA.'
    exit
fi
# La clave sale del entorno, de Secrets.h o de un prompt oculto; nunca por argumentos.
if python3 "$ROOT/scripts/ota.py" "$(core_dir)/tools/espota.py" \
    "$ota_tree/build/Horno.ino.bin" "$target"
then
    echo 'Envio aceptado. El ESP32 reinicia al terminar; confirmar la versión en CFG.'
else
    code=$?
    echo 'No se envió la actualización.' >&2
    echo 'Con el horno parado, el ventilador apagado y sin portal abierto, repetir el mismo' >&2
    echo 'comando: reutiliza esta compilación y no vuelve a pedir la clave.' >&2
    exit "$code"
fi
