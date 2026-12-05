#!/usr/bin/env python3
"""Embed the bundled OFL font so the static desktop needs no font service."""
import sys
from pathlib import Path
source, target = map(Path, sys.argv[1:])
data = source.read_bytes()
text = '/* Generated from the bundled OFL font. Do not edit. */\n'
text += 'static const unsigned char powscrate_font_data[] = {\n'
text += '\n'.join(','.join(str(x) for x in data[i:i+24]) + ',' for i in range(0, len(data), 24))
text += '\n};\n'
target.write_text(text)
