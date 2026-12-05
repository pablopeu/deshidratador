# Runbook de entrega: firmware, ayudas, README y sitio público

Una entrega termina cuando sus fuentes, release, ayuda, README y página pública
coinciden en versión y comportamiento. Un push del firmware **no actualiza por sí
solo GitHub Pages ni el ESP32**.

Preparar las fuentes de ayuda y documentación **antes del tag**. Después de publicar
la release, publicar la copia web y verificarla. Si algo no corresponde al cambio,
registrar “revisado, sin cambios” con el motivo; no retocar archivos solo por rutina.

## 1. Elegir la fuente y preservar el trabajo

- Leer AGENTS.md y comprobar rama, estado y cambios existentes. No incluir cambios
  ajenos, alterar identidad global, forzar pushes ni mover un tag publicado.
- main es la fuente actual de firmware, ayudas, documentacion y mockup, tras la
  integracion autorizada de las ramas de desarrollo. gh-pages es solo la copia
  del sitio: nunca se fusiona con main ni se elimina como una rama antigua.
- Cotejar la version indicada en la portada con Version.h de main. Las fuentes
  del firmware deben corresponder al tag de la release documentada. Si en el futuro
  se trabaja en otra rama, respetar la politica de integracion acordada y no
  presentar como estable en main una funcion que todavia no se haya integrado.
- No cargar, reiniciar ni mandar órdenes al equipo o al bot real sin autorización.
  Las pruebas físicas siguen separadas de las de PC y pueden quedar pendientes
  por orden del usuario; no marcarlas ejecutadas.

```sh
set -euo pipefail
git status --short
git branch --show-current
git fetch origin --tags
```

Reproducir las pruebas originales aplicables antes de cambiar comportamiento.
No se necesita reconstruir firmware para corregir únicamente texto o estilos web.

## 2. Revisar todos los lugares afectados

| Cambio | Fuentes que revisar y actualizar cuando corresponda |
| --- | --- |
| Comandos, recuperaciones o fallas | Horno/OvenNetwork.cpp: telegramHelp, reportes, respuestas y avisos; Horno/TelegramPolicy.h y TelegramPrograms.h; README y docs/TELEGRAM_PROGRAMAS.md. |
| Menús y ayuda del LCD | Horno/Display.cpp y HelpText.h; textos y navegación de mockup/ui.js; editor de ayudas y README. |
| Control, estados, persistencia y límites | Fuentes C++ correspondientes; nodos, flechas, condiciones y tabla de estados de mockup/flujo.js; README, reglas AGENTS.md y pruebas. |
| Pantallas, temperatura grande o navegación | mockup/index.html, lectura.html, ui.js, scripts de vista y estilos, incluido site-nav.css; rutas locales y exportadas. |
| Versión de firmware | Horno/Version.h, primera línea de Horno.ino, versiones visibles actuales en mockup/flujo.html, flujo.js, ui.js, index.html y lectura.html; README y enlaces de release. |
| Publicación y archivos de la web | scripts/export-pages.py, lista de recursos permitidos y reescritura de rutas; gh-pages, README principal y About → Website. |

**Ayuda Telegram:** revisar Ayuda, /ayuda y /help; asistentes, rechazos y avisos
además del texto general. No anunciar un comando que no exista ni ocultar una
condición de autorización, recuperación o inicio nuevo. No prometer entrega.

**Ayuda LCD:** son cuatro filas desplazables y hasta veinte columnas por línea,
ASCII y nombres en mayúsculas. El resaltado invertido pertenece al mockup. Cambiar
el editor o su localStorage no cambia las fuentes: llevar lo confirmado a
Horno/HelpText.h y a los valores iniciales de mockup/ui.js. Revisar programas y CFG.

**Ilustraciones del README:** ejecutar `python3 scripts/render-readme.py` para
regenerar todas las pantallas LCD con Display.cpp actual, incluidos CGRAM y cursor.
Revisar los datos de ejemplo, las imágenes nuevas y la captura HTML del editor de
ayudas. Son ilustraciones, no fotografías ni evidencia de hardware.

**Mapa y simulador:** revisar el comportamiento, no solo cambiar la versión impresa.
El mockup no emula necesariamente cada función del firmware: mantener explícitas
sus limitaciones en mockup/README.md y no presentar una simulación como prueba física.

**Versiones:** no hacer reemplazos globales. Fechas históricas, tags anteriores,
versiones de migración y límites de compatibilidad deben conservar su significado.
Si solo cambia documentación o la web, no inventar una versión de firmware nueva.

## 3. Validar antes de cerrar el commit de entrega

Para cambios de firmware, ejecutar las pruebas pertinentes y la compilación real:

```sh
set -euo pipefail
make test
node --test tests/*.test.cjs
make build
```

Para cambios exclusivamente web/documentales, comprobar las rutas, sintaxis y
pantallas afectadas; ejecutar las pruebas JavaScript existentes cuando corresponda.
No agregar tests que solo repitan un texto o un estilo sin verificar comportamiento.

```sh
set -euo pipefail
node --check mockup/flujo.js
python3 scripts/export-pages.py
git diff --check
```

El exportador genera **build/pages/**: portada con el mapa, simulador en
**simulador/**, galería en **simulador/lectura.html** y **.nojekyll**. Solo admite
recursos públicos declarados; no copiar build completo, credenciales o logs.
Su control de versión no sustituye la revisión del contenido.

En navegador o Chromium/Playwright, revisar lo afectado y la navegación común:

- HORNO / MAPA DE FUNCIONAMIENTO / SIMULADOR / GITHUB, página activa y enlaces de ida/vuelta.
- Mapa: temas, selección de nodos, condiciones de recuperación, tabla de bloqueos,
  zoom, enlaces al mockup y exportación SVG si se modificaron.
- LCD: ochenta celdas, encoder, inicio simulado, temperatura objetivo y editor.
  La lectura grande requiere ciclo activo, principal y 30 s sin actividad; el primer
  evento solo despierta. Cargar PARADO no inicia un ciclo para mostrarla.
- Galería y sus enlaces; tamaño de escritorio y móvil sin desborde de la página.
- Paquete publicado bajo **/deshidratador/**: no basta abrir las fuentes en la LAN.
  Comprobar scripts/estilos y enlaces relativos, sin errores HTTP o JavaScript.

Registrar en docs/PRUEBAS.md qué se ejecutó realmente, tamaño de aplicación y RAM
si hubo build de firmware, y qué pruebas físicas quedaron pendientes.

## 4. Commit, push, tag y release

Incluir la ayuda y documentación aplicables en los commits fuente **antes del tag**.
Revisar el diff y el índice; agregar archivos concretos, no cambios ajenos.

```sh
set -euo pipefail
git diff --check
git diff --cached
# git add <archivos de esta entrega>
# git commit -m '<problema y comportamiento resultante>'
make secrets
```

Si la auditoría falla, no publicar. Debe cubrir archivos, índice e historial completo
con gitleaks, incluidas ramas generadas. No imprimir valores privados al investigar.

En una entrega de firmware, con tests/build y auditoría aprobados:

```sh
set -euo pipefail
release_version=$(python3 -c 'import re; from pathlib import Path; print(re.search(r"VERSION\[\] = \"([^\"]+)\"", Path("Horno/Version.h").read_text())[1])')
source_branch=$(git branch --show-current)
# Comprobar que source_branch es la rama de entrega acordada.
# Preparar notas concretas en .local/release-notes.md, sin binarios ni secretos.
git tag -a "v$release_version" -m "v$release_version"
git push origin "$source_branch" "v$release_version"
gh release create "v$release_version" --verify-tag --target "$source_branch" \
    --title "v$release_version" --notes-file .local/release-notes.md --latest
```

No recrear tags/releases existentes. Una corrección posterior de firmware requiere
otra versión. GitHub genera los archivos de fuentes; no adjuntar binarios ni ZIP
propios. Para documentación/web solamente: commit, auditoría y push normales, sin
nuevo tag de firmware ni release ficticia.

**Publicar una release no actualiza la web. Continuar con el paso siguiente.**

## 5. Publicar GitHub Pages desde las fuentes confirmadas

Esta secuencia es local y manual; no agrega CI ni workflows propios. Requiere la
rama fuente limpia y ya publicada. No ejecutarla en gh-pages ni en un checkout
antiguo que no tenga las fuentes web correctas.

Si hay una release nueva, comprobar que su versión y sus fuentes de firmware son
las que se documentan. Si solo hubo un ajuste web posterior, el firmware debe seguir
coincidiendo con su tag; el README generado identificará el nuevo commit web.

```sh
set -euo pipefail
repo_dir=$(git rev-parse --show-toplevel)
cd "$repo_dir"
source_branch=$(git branch --show-current)
source_sha=$(git rev-parse HEAD)
[[ -n "$source_branch" && "$source_branch" != gh-pages ]]
[[ -z "$(git status --porcelain --untracked-files=all)" ]]
remote_source_sha=$(git ls-remote --exit-code origin "refs/heads/$source_branch" | cut -f1)
[[ "$source_sha" == "$remote_source_sha" ]]
release_version=$(python3 -c 'import re; from pathlib import Path; print(re.search(r"VERSION\[\] = \"([^\"]+)\"", Path("Horno/Version.h").read_text())[1])')
[[ "$(gh release view "v$release_version" --repo pablopeu/deshidratador --json isDraft --jq .isDraft)" == false ]]
git diff --exit-code "v$release_version" HEAD -- Horno

python3 scripts/export-pages.py
# Revisar build/pages y sus enlaces antes de continuar.

git fetch origin gh-pages
pages_worktree="$repo_dir/.local/pages-publish"
[[ ! -e "$pages_worktree" ]]
if ! git show-ref --verify --quiet refs/heads/gh-pages; then
    git branch --track gh-pages origin/gh-pages
fi
git worktree add "$pages_worktree" gh-pages
git -C "$pages_worktree" merge --ff-only origin/gh-pages
[[ "$(git -C "$pages_worktree" branch --show-current)" == gh-pages ]]
[[ -z "$(git -C "$pages_worktree" status --porcelain --untracked-files=all)" ]]

# Reemplazar exclusivamente la copia generada; quita recursos públicos obsoletos.
# La rama fuente, el historial y la página actualmente servida no se borran.
git -C "$pages_worktree" rm -r -- .
python3 - "$repo_dir/build/pages" "$pages_worktree" <<'PY'
from pathlib import Path
import shutil
import sys
source, target = map(Path, sys.argv[1:])
assert (source / '.nojekyll').is_file()
assert (target / '.git').is_file()
for path in source.iterdir():
    if path.is_dir():
        shutil.copytree(path, target / path.name)
    else:
        shutil.copyfile(path, target / path.name)
PY

git -C "$pages_worktree" add .
git -C "$pages_worktree" diff --cached --check
git -C "$pages_worktree" diff --cached --stat
if ! git -C "$pages_worktree" diff --cached --quiet; then
    git -C "$pages_worktree" commit -m "docs: publicar sitio desde $source_sha"
fi
pages_sha=$(git -C "$pages_worktree" rev-parse HEAD)
make secrets
git -C "$pages_worktree" push origin gh-pages
printf 'Commit que debe quedar publicado en Pages: %s\n' "$pages_sha"
```

Si un paso falla, detener la publicación y revisar. No forzar un merge/push ni
borrar un worktree con trabajo pendiente. Un commit local generado se puede
inspeccionar y corregir antes de volver a publicar. Nunca tocar Secrets.h para
hacer pasar esta operación.

La configuración existente debe seguir en **Settings → Pages → Deploy from a
branch → gh-pages → /(root)**, con HTTPS. No agregar un build remoto de firmware.

## 6. Verificar despliegue y README de GitHub

```sh
set -euo pipefail
gh api repos/pablopeu/deshidratador/pages \
    --jq '{status,html_url,source,https_enforced}'
gh api repos/pablopeu/deshidratador/pages/builds/latest \
    --jq '{status,commit,error}'
gh api repos/pablopeu/deshidratador --jq '{default_branch,homepage,has_pages}'
```

Esperar **built y commit igual a pages_sha**. Un built de un commit anterior no
confirma la actualización. Ante error, mirar su mensaje y conservar la versión
publicada anterior mientras se corrige; no declarar terminada una web pendiente.

Abrir y comprobar, en la web pública real:

- https://pablopeu.github.io/deshidratador/
- https://pablopeu.github.io/deshidratador/simulador/
- https://pablopeu.github.io/deshidratador/simulador/lectura.html

Verificar versión y contenido nuevos, encabezado común, navegación, recursos,
control del LCD simulado y lo específico del cambio. Si el navegador conservó
contenido anterior, recargar y comprobar el contenido servido, no solo el estado
administrativo de Pages. La LAN continúa sirviendo mockup/ sin depender de Internet.

**README visible al abrir GitHub:** comprobar la rama predeterminada, actualmente
main, además del README de la rama de entrega. Debe conservar arriba el enlace
**Mapa de funcionamiento y simulador LCD** a la portada pública. Si ya es correcto,
no hace falta un commit artificial en main. Si falta o cambió la URL, modificar
solo ese enlace/documentación común en un worktree separado, auditar y hacer push
normal. Si se trabaja en otra rama futura, no cambiar la guia estable de main por
funciones todavia no integradas. Verificar tambien About → Website.

Tras publicar correctamente y con el worktree limpio:

```sh
set -euo pipefail
git -C "$pages_worktree" status --short
git worktree remove "$pages_worktree"
```

### Si la página publicada está mal

Corregir primero las fuentes de mockup/, hacer commit/push y volver a exportar.
Si hace falta volver temporalmente al último sitio validado, revisar el commit
erróneo de gh-pages y revertirlo con un commit normal, auditar, hacer push y
verificar el nuevo despliegue. No usar reset/push forzados ni mover tags de firmware.
Informar qué versión quedó visible y que la sincronización nueva sigue pendiente.
Revertir el sitio no implica degradar firmware ni modificar registros del ESP32.

## 7. Ayuda en el equipo y cierre de la entrega

La ayuda de Telegram, sus respuestas y la ayuda LCD están compiladas en el firmware.
**Commit/push/release/Pages no cambian la ayuda instalada en el ESP32.**

- Sin orden de carga: dejar las fuentes, release, README y sitio coherentes;
  informar que la ayuda nueva llegará al equipo al instalar ese firmware.
- Con orden explícita: aplicar el flujo USB/OTA autorizado de AGENTS.md, sin
  destruir un ciclo para actualizar. No confundir build de PC con carga física.
- La comprobación real de Ayuda en el bot y LCD requiere equipo y autorización;
  no enviar mensajes ni iniciar ciclos como parte automática de una publicación.

Lista de cierre:

- [ ] Versión y comportamiento correctos en fuentes, ayudas y documentación.
- [ ] Tests/checks aplicables aprobados; evidencia y pendientes en PRUEBAS.md.
- [ ] Commits/push y, si corresponde, tag/release de firmware, sin secretos.
- [ ] Pages exportada desde el commit correcto; nuevo commit built y web real revisada.
- [ ] README de rama fuente y enlace superior del README predeterminado revisados.
- [ ] Ayuda Telegram/LCD revisada; estado de carga física informado sin suposiciones.
- [ ] Worktrees de publicación limpios; sin merges o pushes forzados.

Si una parte queda bloqueada, informar exactamente qué sigue pendiente y por qué.
No dar por sincronizado todo porque una sola publicación tuvo éxito.
