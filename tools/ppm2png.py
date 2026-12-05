#!/usr/bin/env python3
"""Convertit les captures PPM du mode démo en PNG (sans dépendance).

Usage : python3 tools/ppm2png.py /tmp/shot   ->  /tmp/shot1.png, shot2.png, shot3.png
"""
import sys, zlib, struct


def ppm_to_png(ppm_path, png_path):
    data = open(ppm_path, 'rb').read()
    assert data[:2] == b'P6', "format PPM invalide"
    i = 2
    tokens = []
    while len(tokens) < 3:
        while data[i:i + 1].isspace():
            i += 1
        if data[i:i + 1] == b'#':
            while data[i:i + 1] not in (b'\n', b''):
                i += 1
            continue
        j = i
        while not data[j:j + 1].isspace():
            j += 1
        tokens.append(data[i:j])
        i = j
    w, h = int(tokens[0]), int(tokens[1])
    i += 1
    px = data[i:]
    raw = b''
    stride = w * 3
    for y in range(h):
        raw += b'\x00' + px[y * stride:(y + 1) * stride]

    def chunk(typ, payload):
        c = struct.pack('>I', len(payload)) + typ + payload
        return c + struct.pack('>I', zlib.crc32(typ + payload) & 0xffffffff)

    png = b'\x89PNG\r\n\x1a\n'
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(raw, 6))
    png += chunk(b'IEND', b'')
    open(png_path, 'wb').write(png)
    print(f"{ppm_path} -> {png_path} ({w}x{h})")


if __name__ == '__main__':
    prefix = sys.argv[1] if len(sys.argv) > 1 else '/tmp/shot'
    for n in (1, 2, 3):
        ppm_to_png(f'{prefix}{n}.ppm', f'{prefix}{n}.png')
