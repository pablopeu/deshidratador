#!/usr/bin/env python3
import json
import pathlib
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parent.parent
lock = json.loads((root/'toolchain.lock').read_text())
command = [sys.argv[1], '--config-file', str(root/'.arduino/config.json')]

def cli(*args):
    return json.loads(subprocess.check_output([*command, *args, '--format', 'json']))

platforms = cli('core', 'list')['platforms']
if not any(p['id'] == lock['core'] and p['installed_version'] == lock['core_version'] for p in platforms):
    raise SystemExit('Core diferente del lock. Ejecutar make setup.')
libraries = cli('lib', 'list')['installed_libraries']
actual = {entry['library']['name']: entry['library']['version'] for entry in libraries}
# Puede seguir instalado para compilar tags anteriores.
actual.pop('LiquidCrystal_I2C', None)
expected = lock['libraries']
if actual != expected:
    raise SystemExit('Bibliotecas locales diferentes del lock. Ejecutar make setup y revisar duplicados.')
