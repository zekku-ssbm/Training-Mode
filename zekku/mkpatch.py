"""The patch from your own Melee to the disc mkiso.py made.

  mkpatch.py <disc.iso> <out.xdelta>     (Melee's path in ZEKKU_MELEE_ISO)

Plain VCDIFF (xdelta3, no secondary compression, no file names in it), made
with the tree's own xdelta and checked by applying it. The last line is what
to compare: the patch's SHA-256 and the commit it was built from.
"""
import hashlib
import os
import subprocess
import sys

TREE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
XDELTA = os.path.join(TREE, 'Build TM Start.dol', 'xdelta.exe')
MELEE = '0e63d4223b01d9aba596259dc155a174'       # MD5 of the NTSC 1.02 disc, as the README has it
HIDDEN = dict(stdin=subprocess.DEVNULL, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))


def digest(f, kind='sha256'):
  h = hashlib.new(kind)
  while data := f.read(1 << 22):
    h.update(data)
  return h.hexdigest()


def commit():
  """The tree's commit, '+' after it when a file in it is not as committed; '' without git."""
  try:
    def git(*args):
      return subprocess.run(['git', '-C', TREE, *args], check=True, capture_output=True, text=True, **HIDDEN).stdout.strip()
    return git('rev-parse', 'HEAD') + ('+' if git('status', '--porcelain') else '')
  except (OSError, subprocess.CalledProcessError):
    return ''


def main(iso, out):
  melee = os.environ['ZEKKU_MELEE_ISO']
  with open(melee, 'rb') as f:
    if digest(f, 'md5') != MELEE:
      raise SystemExit('not a clean Melee NTSC 1.02 (MD5 %s)' % MELEE)
  subprocess.run([XDELTA, '-e', '-9', '-S', 'none', '-A', '-f', '-s', melee, iso, out], check=True, **HIDDEN)
  # applied as it goes, no second disc on the drive
  p = subprocess.Popen([XDELTA, '-d', '-c', '-s', melee, out], stdout=subprocess.PIPE, **HIDDEN)
  made = digest(p.stdout)
  with open(iso, 'rb') as f:
    if p.wait() or made != digest(f):
      raise SystemExit('the patch does not make this disc')
  with open(out, 'rb') as f:
    print('patch', os.path.getsize(out), 'bytes, SHA-256', digest(f), 'commit', commit() or 'unknown')


if __name__ == '__main__':
  if len(sys.argv) != 3:
    raise SystemExit(__doc__)
  main(*sys.argv[1:])
