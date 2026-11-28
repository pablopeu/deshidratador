#!/usr/bin/env python3
"""Audita archivos versionados y todos los blobs alcanzables, sin mostrar valores."""
import pathlib
import re
import shutil
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parent.parent

def git(*args):
    return subprocess.check_output(['git', '-C', str(root), *args])

known = []
local = root/'Horno/Secrets.h'
if local.exists():
    known = [v.encode() for v in re.findall(r'constexpr char \w+\[\] = "([^"]+)"', local.read_text()) if v]
patterns = [
    rb'-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----',
    rb'(?:gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,})',
    rb'\b[0-9]{8,12}:[A-Za-z0-9_-]{30,}\b',
    rb'\bAKIA[0-9A-Z]{16}\b',
]
failed = False

def check(data, label):
    global failed
    if any(value in data for value in known) or any(re.search(p, data) for p in patterns):
        print('Posible secreto en '+label+' (valor omitido)', file=sys.stderr)
        failed = True

files = git('ls-files', '-z').split(b'\0')
for path in filter(None, files):
    name = path.decode()
    parts = pathlib.PurePosixPath(name).parts
    if (pathlib.Path(name).name == 'Secrets.h' or '.arduino' in parts or
            'build' in parts or name.endswith(('.zip', '.bin', '.elf', '.dump')) or
            name == 'PROMPT_MIGRACION_HORNO_CODEX.md'):
        print('Archivo privado/artefacto versionado: '+name, file=sys.stderr)
        failed = True
    localfile = root/name
    if localfile.is_file():
        check(localfile.read_bytes(), name)
    # Revisar tambien lo que esta en el indice (podria diferir del archivo local).
    check(git('show', ':'+name), 'indice:'+name)
objects = git('rev-list', '--objects', '--all').splitlines()
for row in objects:
    oid = row.split(b' ', 1)[0].decode()
    if git('cat-file', '-t', oid).strip() == b'blob':
        check(git('cat-file', 'blob', oid), 'blob:'+oid)
if failed:
    raise SystemExit(1)
gitleaks = shutil.which('gitleaks')
if not gitleaks:
    raise SystemExit('Falta gitleaks. Instalar release oficial con checksum; auditoria incompleta.')
subprocess.run([gitleaks, 'git', '--redact', '--no-banner', '--log-opts=--all', str(root)], check=True)
print('PASS secretos: archivos, indice, historial completo y claves locales conocidas; gitleaks sin hallazgos.')
