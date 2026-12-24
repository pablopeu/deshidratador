#!/usr/bin/env python3
"""Regenera las ilustraciones LCD del README desde Display.cpp, sin equipo conectado."""
from html import escape
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build' / 'readme'
BUILD.mkdir(parents=True, exist_ok=True)
subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                '-I' + str(ROOT / 'Horno/tests/stubs'), '-I' + str(ROOT / 'Horno'),
                str(ROOT / 'scripts/readme-screens.cpp'), str(ROOT / 'Horno/Display.cpp'),
                '-o', str(BUILD / 'screens')], check=True)
screens = [json.loads(line) for line in subprocess.check_output([str(BUILD / 'screens')], text=True).splitlines()]
for s in screens:
    assert len(s['cells']) == 80 and len(s['glyphs']) == 64
    title = {'control-ssr': 'PID-Autotune', 'cfg': 'Configuracion',
             'control-modos': 'Modos de control', 'control-borrador': 'PI sin calibrar', 'control-sin-guardar': 'PI pendiente de guardar'}.get(
                 s['name'], s['name'].replace('-', ' ').capitalize())
    rows = [''.join(chr(c) if c >= 32 else '[CGRAM%d]' % c for c in s['cells'][r*20:r*20+20]) for r in range(4)]
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="640" height="238" viewBox="0 0 640 238" role="img" aria-labelledby="title desc">',
           '<title id="title">%s</title>' % escape(title),
           '<desc id="desc">Display.cpp %s, ejemplo ilustrativo: %s</desc>' % (s['version'], escape(' / '.join(rows))),
           '<rect width="640" height="238" rx="16" fill="#142c32"/>',
           '<text x="24" y="29" fill="#e1eee9" font-family="sans-serif" font-size="16">%s · v%s</text>' % (escape(title), s['version']),
           '<rect x="22" y="47" width="596" height="161" rx="8" fill="#b8d6a2"/>']
    for i, c in enumerate(s['cells']):
        x, y = 40 + i % 20 * 28, 53 + i // 20 * 38
        if c < 8:
            for gy, bits in enumerate(s['glyphs'][c*8:c*8+8]):
                for gx in range(5):
                    if bits & (1 << (4-gx)):
                        svg.append('<rect x="%s" y="%s" width="3.9" height="3.4" fill="#203a24"/>' % (x+gx*4.2, y+gy*3.7))
        elif c != 32:
            svg.append('<text x="%d" y="%d" font-family="monospace" font-size="27" fill="#203a24">%s</text>' % (x, y+27, escape(chr(c))))
    row, col, visible, blink = s['cursor']
    if (visible or blink) and 0 <= row < 4 and 0 <= col < 20:
        x, y = 40+col*28, 53+row*38
        if blink:
            svg.append('<rect x="%d" y="%d" width="23" height="30" fill="#203a24" opacity="0.22"/>' % (x, y))
        else:
            svg.append('<path d="M%d %dh23" stroke="#203a24" stroke-width="2"/>' % (x, y+31))
    svg.extend(['<text x="24" y="225" fill="#e1eee9" font-family="sans-serif" font-size="12">Render nativo · datos de ejemplo · no es una fotografía del equipo</text>', '</svg>'])
    (ROOT / 'docs/imagenes' / (s['name'] + '.svg')).write_text('\n'.join(svg)+'\n')
(BUILD / 'screens.json').write_text(json.dumps(screens, indent=2)+'\n')
print('Regeneradas %d pantallas desde Display.cpp actual.' % len(screens))
