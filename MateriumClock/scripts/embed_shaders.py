#!/usr/bin/env python3
from __future__ import annotations
import argparse, json, pathlib

p=argparse.ArgumentParser()
p.add_argument('--sim', required=True)
p.add_argument('--render', required=True)
p.add_argument('--out', required=True)
a=p.parse_args()

def load(path: str) -> str:
    return pathlib.Path(path).read_text(encoding='utf-8').replace('\r\n','\n')

sim=load(a.sim)
ren=load(a.render)
out=pathlib.Path(a.out)
out.parent.mkdir(parents=True,exist_ok=True)
out.write_text(
    '#pragma once\n#include <cstddef>\nnamespace materium_shaders {\n'
    f'inline constexpr char sim[] = {json.dumps(sim)};\n'
    f'inline constexpr std::size_t sim_size = sizeof(sim)-1;\n'
    f'inline constexpr char render[] = {json.dumps(ren)};\n'
    f'inline constexpr std::size_t render_size = sizeof(render)-1;\n'
    '}\n', encoding='utf-8')
