# Documentación y mockup públicos

Procedimiento completo y obligatorio: [Runbook de entregas](RUNBOOK_ENTREGAS.md).

El sitio se publica con GitHub Pages desde la rama **gh-pages**, carpeta raíz:

- [Diagrama del horno](https://pablopeu.github.io/deshidratador/).
- [Simulador LCD y editor de ayudas](https://pablopeu.github.io/deshidratador/simulador/).
- [Temperatura grande](https://pablopeu.github.io/deshidratador/simulador/lectura.html).

La portada documenta el firmware 2.0.13. Tiene enlaces desde los nodos al simulador
y a la vista grande. El mockup enlaza a las secciones de ciclo, biblioteca y
protecciones; la galería vuelve a la explicación de la pantalla de lectura.
No se envían acciones al controlador ni a Telegram. Las recetas y borradores
simulados pertenecen al navegador de cada visitante, sin cuentas ni backend.

El README solo enlaza al sitio. El campo Website de About en GitHub también
permite descubrirlo desde la portada del repositorio, sin depender de esta
computadora ni de la rama de firmware que se esté viendo.

## Fuentes y exportación

Las fuentes editables están en **mockup/**. Para preparar una publicación local:

```sh
python3 scripts/export-pages.py
```

El resultado está en **build/pages/**, ignorado por Git. Incluye una lista
explícita de HTML, CSS y JavaScript; no copia firmware, binarios, registros,
configuraciones locales ni credenciales. La exportación comprueba la versión
indicada por el mapa, conserva las rutas relativas bajo `/deshidratador/` y
crea `.nojekyll`. El README de la rama pública identifica el commit fuente.

La rama **gh-pages** es una copia generada exclusivamente para el sitio. No se
fusiona con main. Firmware, documentacion y fuentes web se mantienen en main.
Las modificaciones del sitio
se realizan primero en mockup/; después se exportan y se actualiza la copia
pública con un commit y push normales, sin forzar historial. Antes de publicar,
revisar los enlaces con el prefijo del repositorio y ejecutar `make secrets`
sobre las fuentes y el historial, incluido el nuevo commit de gh-pages.

En **Settings → Pages**, la fuente es **Deploy from a branch → gh-pages → /(root)**.
GitHub publica al recibir un push en esa rama. No hay workflows propios, builds
remotos del firmware ni servicios nuevos en Debian. GitHub usa internamente su
proceso de Pages; esta excepción de alojamiento fue solicitada por el usuario.

El firmware y su toolchain permanecen separados. Esta publicación no requiere
cargar ni reiniciar el ESP32 ni generar una nueva versión de firmware.

## Conservación del acceso local

El servidor ya existente sigue sirviendo mockup/ en la LAN. Las fuentes usan
los enlaces locales; el exportador adapta la portada pública y la subcarpeta
simulador/. No hay redirecciones desde la versión local hacia Internet para
recorrer el diagrama o practicar con el LCD.
