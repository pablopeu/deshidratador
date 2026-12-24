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

mkdir -p "$ROOT/.local"
ota_tree=$(mktemp -d "$ROOT/.local/ota-latest.XXXXXX")
cleanup() {
    if [[ -f "$ota_tree/.git" ]]; then
        git -C "$ROOT" worktree remove --force "$ota_tree"
    else
        rmdir -- "$ota_tree"
    fi
}
trap cleanup EXIT
git -C "$ROOT" worktree add --detach "$ota_tree" "$tag"
ln -s "$ROOT/.arduino" "$ota_tree/.arduino"
ln -s "$ROOT/Horno/Secrets.h" "$ota_tree/Horno/Secrets.h"
printf 'Compilando %s (%s)\n' "$tag" "$(git -C "$ota_tree" rev-parse --short HEAD)"
make -C "$ota_tree" build
if "$build_only"; then
    echo 'Compilación verificada. No se inició una conexión OTA.'
else
    "$ota_tree/scripts/upload-ota.sh" "$target"
fi
