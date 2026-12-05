#!/usr/bin/env python3
"""Exporta solo el HTML/CSS/JS publico a build/pages para GitHub Pages."""
from pathlib import Path
import re
import shutil
import subprocess

root = Path(__file__).resolve().parent.parent
source = root / 'mockup'
output = root / 'build' / 'pages'
version = re.search(r'VERSION\[\] = "([^"]+)"', (root / 'Horno/Version.h').read_text())[1]
if f'FIRMWARE {version}' not in (source / 'flujo.html').read_text():
    raise SystemExit('Revisar el mapa: su version debe corresponder al firmware antes de publicar.')
files = (
    'index.html', 'style.css', 'ui.js', 'ssr-control.js', 'app.js', 'large-temperature.js',
    'help-editor.js', 'help-editor-app.js', 'lectura.html', 'lectura.css', 'lectura.js',
)
if output.exists():
    shutil.rmtree(output)
(output / 'simulador').mkdir(parents=True)
for name in files:
    content = (source / name).read_text()
    if name.endswith('.html'):
        content = content.replace('href="flujo.html', 'href="../')
        content = content.replace('href="site-nav.css"', 'href="../site-nav.css"')
    (output / 'simulador' / name).write_text(content)
for name in ('flujo.css', 'flujo.js', 'site-nav.css'):
    shutil.copyfile(source / name, output / name)
content = (source / 'flujo.html').read_text()
content = content.replace('data-simulator="./" data-reading="lectura.html"',
                          'data-simulator="simulador/" data-reading="simulador/lectura.html"')
content = content.replace('href="flujo.html"', 'href="./"')
content = content.replace('data-site-simulator href="./"', 'data-site-simulator href="simulador/"')
content = content.replace('href="./">Simulador y ayudas LCD', 'href="simulador/">Simulador y ayudas LCD')
content = content.replace('href="lectura.html"', 'href="simulador/lectura.html"')
(output / 'index.html').write_text(content)
(output / '.nojekyll').touch()
commit = subprocess.check_output(['git', '-C', str(root), 'rev-parse', 'HEAD'], text=True).strip()
(output / 'README.md').write_text(
    '# Documentación interactiva del horno\n\n'
    '[Diagrama de funcionamiento](https://pablopeu.github.io/deshidratador/) · '
    '[Simulador LCD](https://pablopeu.github.io/deshidratador/simulador/) · '
    '[Temperatura grande](https://pablopeu.github.io/deshidratador/simulador/lectura.html)\n\n'
    f'Firmware de referencia: {version}. Fuentes del sitio: '
    f'[commit {commit[:7]}](https://github.com/pablopeu/deshidratador/commit/{commit}).\n\n'
    'Publicación estática de la rama gh-pages. Se genera con '
    '`python3 scripts/export-pages.py` desde la rama fuente del commit indicado; no editar las copias '
    'publicadas como fuente principal. Solo contiene HTML, CSS y JavaScript públicos; '
    'no se conecta con el ESP32 ni envía Telegram. No incluye firmware ni credenciales.\n'
)
print(f'Sitio preparado en {output}: diagrama, simulador y temperatura grande, firmware {version}.')
