"""Build the offline browser preview of the dial's C++ UI using clang and wasm-ld."""
import base64
import os
from pathlib import Path
import shutil
import subprocess

here = Path(__file__).resolve().parent
work = here.parents[1]/'.tools'
work.mkdir(exist_ok=True)
obj, module = work/'dial-preview.o', work/'dial-preview.wasm'
linker = os.getenv('WASM_LD') or shutil.which('wasm-ld') or next(
    (Path.home()/'.rustup/toolchains').glob('stable-*/lib/rustlib/*/bin/gcc-ld/wasm-ld'), None)
if not linker:
    raise SystemExit('Install wasm-ld or set WASM_LD to the executable path.')
subprocess.run(['clang++','--target=wasm32','-ffreestanding','-fno-exceptions','-fno-rtti',
                '-std=c++17','-Oz','-I',here,'-c',here/'browser.cpp','-o',obj],check=True)
exports = '__wasm_call_ctors init draw tick page waiting remaining target press input'.split()
subprocess.run([linker,'--no-entry','--allow-undefined','--strip-all',obj,'-o',module,
                *('--export='+name for name in exports)],check=True)
base = (here.parent/'index.html').read_text()
def fragment(start, stop):
    return base[base.index(start):base.index(stop,base.index(start))]
shell = (fragment('<!doctype', '#agent-wheel .lcd{font:') +
         fragment('@container (max-width:575px)', '<div class="face">'))
shell = shell.replace('Codex · Agent requests','Codex · Round display preview')
shell = shell.replace('Codex agent request simulator','Round display preview')
html = shell + (here/'controls.html').read_text()
html = html.replace('/*DESK*/',fragment('let seed=7451;', 'const svg='))
html = html.replace('WASM_DATA',base64.b64encode(module.read_bytes()).decode('ascii'))
(here.parent/'watch.html').write_text(html+'\n'+base[base.index('<!--\nGeist font license:'):])

with (here.parent/'watch.html').open('a') as out:
    out.write('\n<!-- Bloub eyes\n'+(here.parents[1]/'licenses/bloub-MIT.txt').read_text()+'-->\n')
