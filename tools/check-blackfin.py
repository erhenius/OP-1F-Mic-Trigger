"""Run the actual .pack callbacks on op1emu's standalone Blackfin CPU."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--field',type=Path,required=True)
    ap.add_argument('--emulator',type=Path,required=True)
    ap.add_argument('--pack',type=Path,required=True)
    args=ap.parse_args()
    em=args.emulator.resolve()
    sys.path.insert(0,str(args.field.resolve()/'tools'))
    import pack_build
    p,b,_=pack_build.parse3(args.pack.read_bytes())
    symbols=['level_6','mask','unmask','memory','stage','page_show','page_close','read','write','paint_text','paint_box','paint_block']
    assert {'op1f_'+s for s in symbols}=={n for n,_ in p['lists']['imports']}
    image=pack_build.image(p,b,0x8d300000,lambda name:0x8d390000+16*symbols.index(name[5:]))
    with tempfile.TemporaryDirectory() as dest:
        out=Path(dest)
        (out/'body.bin').write_bytes(image)
        # Keep op1emu's sources intact and use its interpreter, without its UI or firmware boot entry.
        flags=['cc','-O2','-fwrapv','-fno-strict-aliasing','-ffp-contract=off','-DTH_NO_MUSTTAIL','-I',str(em/'core'),'-I',str(em/'src'),'-w']
        subprocess.run(flags+['-Dmain=field_emulator_main','-c',str(em/'src/emu.c'),'-o',str(out/'emu.o')],check=True)
        src=next(l for l in (em/'Makefile').read_text().splitlines() if l.startswith('SRC =')).split('=',1)[1].split()
        sources=[str(em/s) for s in src if s!='src/emu.c']
        subprocess.run(flags+[str(Path(__file__).resolve().parents[1]/'tests/blackfin.c'),*sources,str(out/'emu.o'),'-lm','-o',str(out/'runner')],check=True)
        subprocess.run([str(out/'runner'),str(out/'body.bin'),str(p['card_place'])],check=True)
if __name__=='__main__':main()
