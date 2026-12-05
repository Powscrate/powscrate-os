#!/usr/bin/env python3
"""Contrôle structurel de l'initramfs newc, sans extraction ni privilèges."""
import gzip
import struct
from pathlib import Path

root = Path(__file__).resolve().parents[1]
data = gzip.decompress((root / "os/initramfs.cpio.gz").read_bytes())
files = {}
position = 0
while True:
    header = data[position:position + 110]
    assert header[:6] == b"070701", "Archive newc invalide"
    fields = [int(header[i:i+8], 16) for i in range(6, 110, 8)]
    mode, size, namesize = fields[1], fields[6], fields[11]
    start = position + 110
    name = data[start:start + namesize - 1].decode()
    position = (start + namesize + 3) & ~3
    payload = data[position:position + size]
    assert len(payload) == size, "Archive tronquée"
    position = (position + size + 3) & ~3
    if name == "TRAILER!!!":
        break
    files[name.removeprefix("./")] = (mode, payload)

for path in ["init", "bin/busybox", "usr/bin/powscrate-desktop"]:
    mode, payload = files[path]
    assert mode & 0o111, f"{path} non exécutable"
    if path == "init":
        assert payload.startswith(b"#!/bin/sh\n")
        assert b"while :; do" in payload, "Init doit rester vivant"
        continue
    assert payload[:5] == b"\x7fELF\x02", f"{path} : ELF64 attendu"
    assert payload[5] == 1, "ELF little-endian attendu"
    offset = struct.unpack_from("<Q", payload, 32)[0]
    entry_size, count = struct.unpack_from("<HH", payload, 54)
    for i in range(count):
        kind = struct.unpack_from("<I", payload, offset + i * entry_size)[0]
        assert kind != 3, f"{path} dépend d'un chargeur dynamique absent"
for applet in ["sh", "mount", "setsid", "sleep", "hostname"]:
    mode, target = files[f"bin/{applet}"]
    assert mode & 0o170000 == 0o120000 and target == b"busybox"
print(f"OK : {len(files)} entrées, init exécutable, binaires ELF64 sans chargeur dynamique et applets présents.")
print("Ce contrôle structurel ne remplace pas un test de démarrage QEMU.")
