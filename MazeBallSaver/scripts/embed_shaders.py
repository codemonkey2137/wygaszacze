from pathlib import Path
import argparse

def cpp_string(text: str) -> str:
    delim="MBHLSL"
    while f")\"{delim}" in text:
        delim += "X"
    return f'R"{delim}({text}){delim}"'

p=argparse.ArgumentParser()
p.add_argument('--out',required=True)
p.add_argument('files',nargs='+')
a=p.parse_args()
out=Path(a.out);out.parent.mkdir(parents=True,exist_ok=True)
lines=['#pragma once','namespace mb::shader_source {']
for f in a.files:
    path=Path(f);name=path.stem.replace('-','_')
    lines.append(f'inline constexpr const char* {name} = {cpp_string(path.read_text(encoding="utf-8"))};')
lines.append('}')
out.write_text('\n'.join(lines)+'\n',encoding='utf-8')
