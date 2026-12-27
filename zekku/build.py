"""Builds Training Mode's own files from source, on Windows, with nothing shown.

  build.py <tree> <out folder>

The events, the event menu (TmDt.dat) and codes.gct. The C is compiled
here with today's devkitPPC, told to accept the older C the source is
written in; the tree's own MexTK links it into the .dat files and the tree's
own gecko assembles the code list.
"""
import os
import shutil
import subprocess
import sys

GCC = 'C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe'
# MexTK's own flags, then what makes GCC 14 and later take C from 2021
FLAGS = ('-MMD -MP -DGEKKO -mogc -mcpu=750 -meabi -mno-longcall -mhard-float -O1 '
         '-w -std=gnu99 -fpermissive -fcommon -fno-strict-aliasing -fwrapv -fno-math-errno -fno-toplevel-reorder '
         '-Wno-int-conversion -Wno-incompatible-pointer-types '
         '-Wno-implicit-function-declaration -Wno-implicit-int -Wno-return-mismatch').split()
LAB = 'patch/events/lab/'
PARTS = [  # folder, sources, symbol, base .dat (None: it has no models of its own), the file on the disc
  (LAB, ['lab.c'], 'evFunction', 'labData.dat', 'EvLab.dat'),
  (LAB, ['lab_css.c'], 'cssFunction', 'importData.dat', 'EvLabCSS.dat'),
  ('patch/events/lcancel/', ['lcancel.c'], 'evFunction', 'lclData.dat', 'EvLcl.dat'),
  ('patch/events/ledgedash/', ['ledgedash.c'], 'evFunction', 'ldshData.dat', 'EvLdsh.dat'),
  ('patch/events/wavedash/', ['wavedash.c'], 'evFunction', 'wdshData.dat', 'EvWdsh.dat'),
  ('patch/events/drills/', ['techchase.c'], 'evFunction', None, 'EvTchs.dat'),
  ('patch/events/drills/', ['edgeguard.c'], 'evFunction', None, 'EvEdge.dat'),
  ('patch/events/drills/', ['laserlanding.c'], 'evFunction', None, 'EvLasr.dat'),
  ('patch/events/drills/', ['escapethrow.c'], 'evFunction', None, 'EvThrw.dat'),
  ('patch/events/drills/', ['floatcancel.c'], 'evFunction', None, 'EvFlot.dat'),
  ('patch/tmdata/', ['events.c'], 'tmFunction', 'evMenu.dat', 'TmDt.dat'),
]


def run(args, cwd):
  p = subprocess.run(args, cwd=cwd, stdin=subprocess.DEVNULL, capture_output=True,
                     creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
  out = (p.stdout + p.stderr).decode('utf-8', 'replace')
  if p.returncode or 'Unhandled Exception' in out:
    raise SystemExit('%s failed (%s)\n%s' % (os.path.basename(args[0]), p.returncode, out[-4000:]))
  return out


def main(tree, out):
  tree, out = os.path.abspath(tree), os.path.abspath(out)
  tm, obj = os.path.join(out, 'TM'), os.path.join(out, 'obj')
  os.makedirs(tm, exist_ok=True)
  os.makedirs(obj, exist_ok=True)
  mextk = os.path.join(tree, 'MexTK', 'MexTK.exe')
  for folder, sources, symbol, base, name in PARTS:
    here = os.path.join(tree, folder)
    objects = []
    for s in sources:
      o = os.path.join(obj, os.path.splitext(s)[0] + '.o')
      run([GCC, *FLAGS, '-c', os.path.join(here, 'source', s), '-o', o], here)
      objects.append(o)
    dat = os.path.join(tm, name)
    if base:
      shutil.copyfile(os.path.join(here, 'assets', base), dat)
    log = run([mextk, '-ff', '-i', *objects, '-s', symbol, '-dat' if base else '-o', dat,
               '-t', os.path.join(tree, 'MexTK', symbol + '.txt'), '-ow',
               '-l', os.path.join(tree, 'MexTK', 'melee.link')], here)
    run([mextk, '-trim', dat], here)
    print(name, os.path.getsize(dat))
    with open(os.path.join(obj, name + '.log'), 'w', encoding='utf-8') as f:
      f.write(log)
  codeset = os.path.join(tree, 'Build TM Codeset')
  run([os.path.join(codeset, 'gecko.exe'), 'build'], codeset)
  made = os.path.join(tree, 'Additional ISO Files', 'codes.gct')
  shutil.move(made, os.path.join(out, 'codes.gct'))
  print('codes.gct', os.path.getsize(os.path.join(out, 'codes.gct')))


if __name__ == '__main__':
  main(*sys.argv[1:3])
