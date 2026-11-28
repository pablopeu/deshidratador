#!/usr/bin/env python3
import getpass
import importlib.util
import logging
import os
import socket
import sys

path, binary, host = sys.argv[1:]
try:
    address = socket.getaddrinfo(host, 3232, socket.AF_INET, socket.SOCK_DGRAM)[0][4][0]
except socket.gaierror:
    raise SystemExit('No se resuelve el ESP32. Usar HOST=IP en la misma LAN.')
password = os.environ.pop('OTA_PASSWORD', '') or getpass.getpass('Clave OTA: ')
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
