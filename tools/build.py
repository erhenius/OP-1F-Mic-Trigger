"""Rebuild mictrig.pack using an open-field checkout and its installed Blackfin compiler."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

def build(field, output):
    kit=Path(__file__).resolve().parents[1]
    field=field.resolve()
    directory=field/'examples/mictrig'
    if directory.exists():
        raise SystemExit('Build in a clean SDK checkout. The examples/mictrig directory already exists.')
    shutil.copytree(kit/'native',directory)
    try:
        # These are BF707 target routines. The prebuilt Darwin compiler omits
        # libgcc.a, so carry the same target object on every build host.
        arithmetic=directory/'arithmetic.o'
        expected_runtime='24f987ae0916a371b8c2b534ebce226b4977d73a83d9b359ce855f2bacfef05b'
        if hashlib.sha256(arithmetic.read_bytes()).hexdigest()!=expected_runtime:
            raise ValueError('The arithmetic object differs from the packaged BF707 runtime.')
        recipe='examples/mictrig/recipe.json'
        pack_tool=[sys.executable,'-I','tools/pack_build.py']
        output=output.resolve()
        output.parent.mkdir(exist_ok=True,parents=True)
        with tempfile.TemporaryDirectory() as work:
            dest=Path(work)/'mictrig.pack'
            for steps in [['card','--recipe',recipe,'--out','examples/mictrig/card.s'],
                          ['build3','--recipe',recipe,'--profile','profiles/op1f-1.7.3.json','--build-dir',work,'--out',str(dest)]]:
                subprocess.run(pack_tool+steps,check=True,cwd=field)
            report=subprocess.check_output(pack_tool+['check','--pack',str(dest)],text=True,cwd=field)
            print(report)
            wants=next(s[7:].split(', ') for s in report.splitlines() if s.startswith('wants: '))
            expected={'op1f_level_6','op1f_mask','op1f_unmask','op1f_memory','op1f_stage','op1f_page_show','op1f_page_close',
                      'op1f_read','op1f_write','op1f_paint_text','op1f_paint_box','op1f_paint_block'}
            if set(wants)!=expected:
                raise ValueError('Unresolved or unexpected imports: '+str(sorted(set(wants)^expected)))
            shutil.copyfile(dest,output)
    finally:
        shutil.rmtree(directory)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--field',required=True,type=Path)
    p.add_argument('--out',required=True,type=Path)
    opts=p.parse_args()
    build(opts.field,opts.out)
