#!/usr/bin/env python3
import getpass
import importlib.util
import logging
import os
import pathlib
import re
import socket
import sys


def unescape(literal):
    # Interpretar las escapadas de un literal C sin pasar el valor por argumentos.
    out, i = [], 0
    while i < len(literal):
        if literal[i] == '\\' and i + 1 < len(literal):
            out.append({'n': '\n', 't': '\t', 'r': '\r'}.get(literal[i + 1], literal[i + 1]))
            i += 2
        else:
            out.append(literal[i])
            i += 1
    return ''.join(out)


def local_password(root):
    """Clave OTA del Secrets.h local: el mismo archivo con que se compila el firmware."""
    try:
        text = (root / 'Horno' / 'Secrets.h').read_text()
    except OSError:
        return ''
    found = re.search(r'constexpr char OTA_PASSWORD\[\] = "((?:[^"\\]|\\.)*)"', text)
    return unescape(found.group(1)) if found else ''


def resolve_password(root):
    # Entorno (automatizacion), Secrets.h local y, solo si faltan, prompt oculto.
    return (os.environ.pop('OTA_PASSWORD', '') or local_password(root) or
            getpass.getpass('Clave OTA: '))


def main():
    path, binary, host = sys.argv[1:]
    try:
        address = socket.getaddrinfo(host, 3232, socket.AF_INET, socket.SOCK_DGRAM)[0][4][0]
    except socket.gaierror:
        raise SystemExit('No se resuelve el ESP32. Usar HOST=IP en la misma LAN.')
    # La clave nunca se imprime ni se expone por argv del proceso.
    password = resolve_password(pathlib.Path(__file__).resolve().parent.parent)
    if not password:
        raise SystemExit('Clave OTA vacia')
    spec = importlib.util.spec_from_file_location('espota', path)
    espota = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(espota)
    # main() de upstream muestra opciones completas con DEBUG. Usar INFO y ocultar la clave
    # tambien en su diccionario de argumentos, sin habilitar DEBUG ni -s.
    logging.basicConfig(level=logging.INFO)
    sys.argv = [path, '-i', address, '-p', '3232', '-a', password, '-f', binary]
    if os.environ.get('OTA_LOCAL_IP'):
        sys.argv += ['-I', os.environ['OTA_LOCAL_IP']]
    if os.environ.get('OTA_LOCAL_PORT'):
        sys.argv += ['-P', os.environ['OTA_LOCAL_PORT']]
    raise SystemExit(espota.main(sys.argv[1:]))


if __name__ == '__main__':
    main()
