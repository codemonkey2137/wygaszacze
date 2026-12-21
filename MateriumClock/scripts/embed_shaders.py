#!/usr/bin/env python3
from __future__ import annotations

import argparse
from pathlib import Path

p = argparse.ArgumentParser(description='Embed precompiled D3D11 shader bytecode into a C++ header.')
p.add_argument('--init', required=True)
p.add_argument('--sims', required=True, nargs=12)
p.add_argument('--vs', required=True)
p.add_argument('--ps', required=True)
p.add_argument('--out', required=True)
a = p.parse_args()


def emit(name: str, path: str) -> str:
    data = Path(path).read_bytes()
    if len(data) < 16:
        raise SystemExit(f'Shader bytecode too small: {path}')
    rows = []
    for i in range(0, len(data), 24):
        rows.append('    ' + ','.join(f'0x{b:02x}' for b in data[i:i+24]) + ',')
    return (
        f'inline constexpr unsigned char {name}[] = {{\n' + '\n'.join(rows) + '\n};\n'
        f'inline constexpr std::size_t {name}_size = sizeof({name});\n'
    )


parts = [
    '#pragma once\n#include <cstddef>\nnamespace materium_shaders {\n',
    emit('init_cs', a.init),
]
for i, path in enumerate(a.sims):
    parts.append(emit(f'sim_cs_{i}', path))
parts.extend([emit('vs_main', a.vs), emit('ps_main', a.ps), '}\n'])
out = Path(a.out)
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(''.join(parts), encoding='utf-8', newline='\n')
