# Cargar el firmware por OTA desde Debiandev

## 1. Confirmar que el horno esté disponible

Esperá a que el horno esté inactivo, con el ventilador apagado, sin autotune y
con el portal Horno-Setup cerrado. Si acaba de terminar un ciclo, esperá a que
termine el enfriamiento. El firmware habilita OTA al liberar ambas salidas.

En Debiandev, desde la misma LAN:

```bash
cd /home/pablo/horno
getent ahostsv4 horno-esp32.local
avahi-browse -rtp _arduino._tcp
```

La entrada esperada es `horno-esp32.local` en UDP 3232. Si el nombre no resuelve,
consultá la IP actual en **CFG > WiFi**. En la carga verificada, el ESP32 usó
`192.168.68.125` y Debiandev usó `192.168.68.117` por Ethernet. Confirmá la
dirección de origen con `ip -4 route get IP_DEL_ESP32` antes de usar esos valores.

## 2. Cargar la última release estable

Con la CLI `gh` disponible y el toolchain local preparado, desde el repositorio:

```bash
cd /home/pablo/horno
./scripts/ota-latest.sh
```

El script consulta la última release estable en GitHub, compila su tag en el
worktree `.local/ota-latest` y carga la aplicación por OTA. Usa `horno-esp32.local`
por defecto. La clave OTA sale de `OTA_PASSWORD` si está en el entorno; si no, de
`Horno/Secrets.h`, el mismo archivo con el que se compila el firmware, y solo si
falta la pide en forma oculta. También admite una IP como argumento. Por ejemplo:

```bash
OTA_LOCAL_IP=192.168.68.117 ./scripts/ota-latest.sh 192.168.68.125
```

Para comprobar la descarga y la compilación sin contactar al ESP32, usá
`./scripts/ota-latest.sh --build-only`.

El worktree y el binario de la última release se conservan entre corridas con un
sello (tag, `Secrets.h` y versión del CLI). Si el envío falla, por ejemplo porque
el horno está en un ciclo, enfriando o con el portal abierto, esperá a que esté
disponible y repetí el mismo comando: reutiliza la compilación y no vuelve a pedir
la clave. Si cambia el tag o `Secrets.h`, recompila. Para retirar la caché:
`git worktree remove --force .local/ota-latest` y borrar `.local/ota-latest.sello`.

### Cargar un tag específico

Usá un worktree temporal para que la compilación corresponda al tag aunque haya
ediciones locales. Requiere que `make setup` ya haya preparado el toolchain en
Debiandev y que exista `Horno/Secrets.h` con las claves del equipo.

```bash
cd /home/pablo/horno
ota_repo=$(pwd)
ota_tag=v2.0.15
ota_host=horno-esp32.local
ota_debian_ip=192.168.68.117

git fetch origin --tags
mkdir -p "$ota_repo/.local"
ota_tree=$(mktemp -d "$ota_repo/.local/ota.XXXXXX")
git worktree add --detach "$ota_tree" "$ota_tag"
ln -s "$ota_repo/.arduino" "$ota_tree/.arduino"
ln -s "$ota_repo/Horno/Secrets.h" "$ota_tree/Horno/Secrets.h"

OTA_LOCAL_IP="$ota_debian_ip" make -C "$ota_tree" ota HOST="$ota_host"
```

`make ota` compila la aplicación con el esquema de dos slots y envía
`build/Horno.ino.bin`. El script pide la clave OTA sin mostrarla. En una
automatización que ya tenga acceso a la clave se puede pasar por la variable
de entorno `OTA_PASSWORD`. Evitá escribir su valor en comandos, logs o archivos
versionados.

## 3. Verificar el resultado

Buscá `Result attempt 1: 'OK'` o un `OK` en un intento posterior, seguido por
`Success`. El ESP32 reinicia al completar la actualización. Una vez que se
reconecte, confirmá que responde en su IP y que vuelve a anunciar OTA. Para
verificar la versión que muestra el firmware, entrá a **CFG** en el LCD.

- **No aparece el puerto**. Revisá si el ventilador sigue en enfriamiento o hay un
  portal abierto. Usá la IP de **CFG > WiFi** si falla solo el nombre local.
- **Waiting for device...**. Después de autenticar, el ESP32 abre una conexión
  TCP de retorno al Debian. Verificá la IP de origen y que la LAN permita el
  retorno. Si hay un puerto TCP de retorno acordado en la red, fijalo con
  `OTA_LOCAL_PORT` junto con `OTA_LOCAL_IP`.
- **Falla de autenticación**. Verificá que la clave corresponda al firmware
  actualmente instalado.

Cuando termines, podés retirar solo el worktree temporal creado en el paso 2:

```bash
unlink "$ota_tree/.arduino"
test -z "$(git -C "$ota_tree" status --porcelain)" &&
    git worktree remove --force "$ota_tree"
```

La carga de `v1.9.11` desde Debiandev recibió `OK` del ESP32 y el equipo
volvió a responder por la LAN. El anuncio OTA se verificó después del reinicio.
