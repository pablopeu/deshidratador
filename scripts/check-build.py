#!/usr/bin/env python3
"""Comprueba la tabla binaria real y el binario de aplicacion, sin leer credenciales."""
import json
import pathlib
import struct
import sys

root = pathlib.Path(sys.argv[1])
lock = json.loads((root / 'toolchain.lock').read_text())
partitions = (root / 'build/Horno.ino.partitions.bin').read_bytes()
apps = []
for offset in range(0, len(partitions), 32):
    magic, kind, subtype, address, size, label, flags = struct.unpack('<HBBII16sI', partitions[offset:offset+32])
    if magic == 0x50AA and kind == 0:
        apps.append((subtype, address, size))
if apps != [(0x10, 0x10000, lock['ota_slot_bytes']), (0x11, 0x1F0000, lock['ota_slot_bytes'])]:
    raise SystemExit('Tabla OTA inesperada; no cargar')
binary = root / 'build/Horno.ino.bin'
size = binary.stat().st_size
if not 0 < size <= lock['ota_slot_bytes']:
    raise SystemExit('Aplicacion fuera del slot OTA')
print(f'Aplicacion OTA: {size} / {lock["ota_slot_bytes"]} bytes ({100*size/lock["ota_slot_bytes"]:.2f}%).')
print('OTA usa build/Horno.ino.bin. merged.bin es un artefacto diferente.')
