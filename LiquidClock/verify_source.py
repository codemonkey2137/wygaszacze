"""Static source wiring checks. Not a substitute for a Windows build or HLSL compiler."""
from pathlib import Path
import re, json, ast
root=Path(__file__).resolve().parent
cpp=(root/'main.cpp').read_text(encoding='utf-8'); hlsl=(root/'liquid.hlsl').read_text(encoding='utf-8')
cs=set(re.findall(r'\[numthreads\([^\]]+\)\]\s*void\s+(\w+)\s*\(',hlsl))
compile_list=set(re.search(r'void initShaders\(\)\{for\(auto name:\{([^}]+)\}',cpp).group(1).replace('"','').split(','))
used=set(re.findall(r'\bcs\("(\w+)"',cpp))|{'ReduceMax','ReduceSum'}
validation_list=set(re.search(r'static int validateShaders\(\).*?for\(auto name:\{([^}]+)\}',cpp,re.S).group(1).replace('"','').split(','))
ps=set(re.findall(r'float4\s+(\w+)\(VOut\s+\w+\)\s*:\s*SV_Target',hlsl))
for f in ('reference.py','test_physics.py','verify_source.py'): ast.parse((root/f).read_text(encoding='utf-8'),filename=f)
assert cs==compile_list==validation_list, (cs-compile_list,compile_list-cs,cs-validation_list)
assert cs==used,(cs-used,used-cs)
assert ps=={'Scene','Down','Composite'},ps
assert all((root/f).is_file() for f in ('CMakeLists.txt','shader.hpp.in','LiquidClock.rc','LiquidClock.manifest','build.ps1','install.ps1'))
# Skip comments, raw/quoted strings and character literals for a delimiter check.
def delimiters(src):
    src=re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'','',src,flags=re.S)
    stack=[]; pairs={')':'(',']':'[','}':'{'}
    for ch in src:
        if ch in '([{':stack.append(ch)
        elif ch in pairs:
            if not stack or stack.pop()!=pairs[ch]:return False
    return not stack
assert delimiters(cpp) and delimiters(hlsl)
report={'status':'PASS','compute_entry_count':len(cs),'pixel_entries':sorted(ps),'python_syntax':'PASS','delimiter_check':'PASS','entry_wiring':'PASS','windows_build':'NOT RUN','hlsl_compiler':'NOT RUN'}
print(json.dumps(report,indent=2));(root/'source-check.json').write_text(json.dumps(report,indent=2))
