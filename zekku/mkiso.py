"""Makes a Training Mode disc image from your own copy of Melee NTSC 1.02.

  mkiso.py <build folder> <tree> <out.iso>     (Melee's path in ZEKKU_MELEE_ISO)

Plain GameCube disc work: Melee's files stay where they are, the added files
go in the empty 14 MB Melee's disc has before its first file, and the file
table and Start.dol are written anew. The
videos (Tv*) are left out unless ZEKKU_TM_VIDEOS=1; the menus only offer
them.
"""
import os
import shutil
import struct
import subprocess
import sys


def u32(b, at):
  return struct.unpack_from('>I', b, at)[0]


class Dir(dict):
  pass


def read_fst(fst):
  n = u32(fst, 8)
  names = fst[n * 12:]

  def name(off):
    return names[off:names.index(b'\0', off)].decode('latin-1')

  def walk(i, end):
    d = Dir()
    while i < end:
      head, a, b = struct.unpack_from('>III', fst, i * 12)
      if head >> 24:
        d[name(head & 0xFFFFFF)] = walk(i + 1, b)
        i = b
      else:
        d[name(head & 0xFFFFFF)] = (a, b)
        i += 1
    return d
  return walk(1, n)


def write_fst(root):
  entries, names = [], bytearray()

  def add(d, me):
    # the game's own order: names without regard to case
    for k in sorted(d, key=lambda s: s.upper()):
      at = len(names)
      names.extend(k.encode('latin-1') + b'\0')
      if isinstance(d[k], Dir):
        i = len(entries)
        entries.append(None)
        add(d[k], i + 1)
        entries[i] = (1 << 24 | at, me, len(entries) + 1)
      else:
        entries.append((at, *d[k]))
  add(root, 0)
  out = struct.pack('>III', 1 << 24, 0, len(entries) + 1)
  return out + b''.join(struct.pack('>III', *e) for e in entries) + bytes(names)


def dol_size(d):
  return max(u32(d, i * 4) + u32(d, 0x90 + i * 4) for i in range(18))


def main(build, tree, out):
  src = os.environ['ZEKKU_MELEE_ISO']
  shutil.copyfile(src, out)
  with open(out, 'r+b') as f:
    head = f.read(0x440)
    if head[:6] != b'GALE01' or head[7] != 2:
      raise SystemExit('not Melee NTSC 1.02')
    dol_at, fst_at, fst_n, fst_max = struct.unpack_from('>4I', head, 0x420)
    f.seek(dol_at)
    dol = f.read(0x100)
    f.seek(dol_at)
    dol = f.read(dol_size(dol))
    f.seek(fst_at)
    root = read_fst(f.read(fst_n))
    # Start.dol: the tree's own patch for it
    work = os.path.join(os.path.dirname(os.path.abspath(out)), 'dol')
    os.makedirs(work, exist_ok=True)
    a, b = os.path.join(work, 'Start.dol'), os.path.join(work, 'Start-tm.dol')
    with open(a, 'wb') as g:
      g.write(dol)
    here = os.path.join(tree, 'Build TM Start.dol')
    subprocess.run([os.path.join(here, 'xdelta.exe'), '-d', '-f', '-s', a,
                    os.path.join(here, 'patch.xdelta'), b], check=True,
                   stdin=subprocess.DEVNULL, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    with open(b, 'rb') as g:
      dol2 = g.read()
    if os.environ.get('ZEKKU_TM_PLAIN_DOL') == '1':        # a check of the disc work alone
      dol2 = dol

    add = {'codes.gct': os.path.join(build, 'codes.gct')}
    for n in os.listdir(os.path.join(build, 'TM')):
      add['TM/' + n] = os.path.join(build, 'TM', n)
    extra = os.path.join(tree, 'Additional ISO Files')
    for base, _, files in os.walk(extra):
      for n in files:
        rel = os.path.relpath(os.path.join(base, n), extra).replace('\\', '/')
        if n in ('codes.gct', 'Start.dol'):              # left by a build by hand: ours are used
          continue
        if n.startswith('Tv') and os.environ.get('ZEKKU_TM_VIDEOS') != '1':
          continue
        add.setdefault(rel, os.path.join(base, n))
    def starts(d):
      for v in d.values():
        if isinstance(v, Dir):
          yield from starts(v)
        else:
          yield v
    end, room = 0x460000, min(a for a, n in starts(root) if a >= 0x460000 and n)

    def place(data):
      nonlocal end
      at = end + 0x1F & ~0x1F
      if at + len(data) > room:
        raise SystemExit('no room on the disc')
      f.seek(at)
      f.write(data)
      end = at + len(data)
      return at
    for rel, path in sorted(add.items()):
      with open(path, 'rb') as g:
        data = g.read()
      *dirs, leaf = rel.split('/')
      d = root
      for p in dirs:
        d = d.setdefault(next((k for k in d if k.upper() == p.upper()), p), Dir())
      leaf = next((k for k in d if k.upper() == leaf.upper()), leaf)
      d[leaf] = (place(data), len(data))
    if len(dol2) > len(dol):
      dol_at = place(dol2)
    else:
      f.seek(dol_at)
      f.write(dol2)
    fst = write_fst(root)
    if len(fst) > 0x460000 - fst_at:
      raise SystemExit('the file table is too long')
    fst_max = len(fst)
    f.seek(fst_at)
    f.write(fst)
    f.seek(0)
    f.write(b'GTME01')          # the disc id the original's builds carry: its saves are looked up by it
    f.seek(0x420)
    f.write(struct.pack('>4I', dol_at, fst_at, len(fst), fst_max))
    print('added', len(add), 'files, end of data', hex(end), 'fst', len(fst), 'of', fst_max)


if __name__ == '__main__':
  if len(sys.argv) != 4:
    raise SystemExit(__doc__)
  main(*sys.argv[1:])
