"""Finds the first frame a fighter's techs, and its getups, can be told apart, for patch/events/techs/techs_frames.h.

  readable.py <folder with Melee's Pl*.dat files, off your own disc>

It poses each fighter's own model with the game's own animations and compares the options frame by frame:

- A pose is what a camera at the side shows of the skin, facing either way, on a picture of 2 pixels a unit. The body is
  taken where it is in the action, without the way the action has carried it: the pose is to be read, not the place.
- Two pictures differ by the share of what one shows that the other has nothing like nearby: no part of the body within
  a fifth of its height of it, a tenth of the height off on the screen at most.
- An option is told from another once the other, begun up to two frames sooner or later, fits less than four fifths of
  what was seen (LIMIT). It must differ on the frame itself, too, and a slight difference (under half of the picture)
  does not count if they look the same again within three frames.
- A tech is held against the other two and against a missed one, a getup against the other three.
- The frame a group is told apart by is the latest of its options'.

One limit for every fighter. It was checked by eye on pictures of all 26. The list of the same thing in vladfi1's
slippi-ai has 12 of them, and is within a frame of this one for 9; Fox, Falco and Peach are later there.
"""
import math
import multiprocessing
import os
import struct
import sys

import numpy as np

# in the game's own order of fighters
FIGHTERS = [('Mr', 'Mario'), ('Fx', 'Fox'), ('Ca', 'Captain Falcon'), ('Dk', 'Donkey Kong'), ('Kb', 'Kirby'), ('Kp', 'Bowser'),
            ('Lk', 'Link'), ('Sk', 'Sheik'), ('Ns', 'Ness'), ('Pe', 'Peach'), ('Pp', 'Ice Climbers'), ('Pp', 'Ice Climbers (Nana)'),
            ('Pk', 'Pikachu'), ('Ss', 'Samus'), ('Ys', 'Yoshi'), ('Pr', 'Jigglypuff'), ('Mt', 'Mewtwo'), ('Lg', 'Luigi'), ('Ms', 'Marth'),
            ('Zd', 'Zelda'), ('Cl', 'Young Link'), ('Dr', 'Dr. Mario'), ('Fc', 'Falco'), ('Pc', 'Pichu'), ('Gw', 'Mr. Game & Watch'),
            ('Gn', 'Ganondorf'), ('Fe', 'Roy')]
TECHS = ['Passive', 'PassiveStandF', 'PassiveStandB', 'DownBoundU', 'DownBoundD']   # the last two: missed ones
UPS = [['DownStand' + s, 'DownFoward' + s, 'DownBack' + s, 'DownAttack' + s] for s in 'UD']
PX, W, H, POINTS, FRAMES = 2, 220, 140, 12000, 30
NEAR = 2
LIMIT = .2


class Dat:
  def __init__(self, b):
    self.b = b
    size, data, relocs, roots, ext = struct.unpack_from('>5I', b, 0)
    self.d = b[32:32 + data]
    self.relocs = set(struct.unpack_from('>%dI' % relocs, b, 32 + data))
    r = 32 + data + relocs * 4
    names = r + (roots + ext) * 8
    self.roots = {}
    for i in range(roots):
      o, n = struct.unpack_from('>II', b, r + i * 8)
      self.roots[b[names + n:b.index(b'\0', names + n)].decode()] = o

  def u32(self, o): return struct.unpack_from('>I', self.d, o)[0]
  def u16(self, o): return struct.unpack_from('>H', self.d, o)[0]
  def u8(self, o): return self.d[o]
  def f(self, o, n=1): return struct.unpack_from('>%df' % n, self.d, o)
  def ptr(self, o): return self.u32(o) if o in self.relocs else None   # (0 can be a place)
  def s(self, o): return self.d[o:self.d.index(b'\0', o)].decode()


def srt(s, r, t, p):
  """scale, turn x then y then z, move; p: the parent's scale taken back out (HSD_MtxSRT)"""
  sx, cx, sy, cy, sz, cz = (g(a) for a in r for g in (math.sin, math.cos))
  R = np.array([[cz * cy, cz * sx * sy - cx * sz, cz * cx * sy + sx * sz],
                [sz * cy, sz * sx * sy + cx * cz, sz * cx * sy - sx * cz], [-sy, cy * sx, cy * cx]])
  m = np.eye(4)
  m[:3, :3] = R * np.array(s)[None, :] * (np.array(p)[None, :] / np.array(p)[:, None] if p is not None else 1)
  m[:3, 3] = t
  return m


class Track:
  def __init__(self, dat, o):
    n, start, self.kind, fv, fs, _, = struct.unpack_from('>HHBBBB', dat.d, o)
    ad = dat.ptr(o + 8)
    b, i = dat.d[ad:ad + n], 0

    def val(frac):
      nonlocal i
      k, d = frac & 0xE0, 1 << (frac & 0x1F)
      if frac == 0:
        v = struct.unpack_from('<f', b, i)[0]
        i += 4
        return v
      fmt, w = {0x20: ('<h', 2), 0x40: ('<H', 2), 0x60: ('<b', 1), 0x80: ('<B', 1)}[k]
      v = struct.unpack_from(fmt, b, i)[0] / d
      i += w
      return v
    keys, t = [], -start
    while i < n:
      c = b[i]
      i += 1
      op, num, sh = c & 15, ((c >> 4) & 7) + 1, 3
      while c & 0x80:
        c = b[i]
        i += 1
        num += (c & 0x7F) << sh
        sh += 7
      for _ in range(num):
        if i >= n:
          break
        v = val(fv) if op in (1, 2, 3, 4, 6) else 0
        d = val(fs) if op in (4, 5) else 0
        w = 0
        if op != 5 and i < n:
          sh = 0
          while True:
            c = b[i]
            i += 1
            w |= (c & 0x7F) << sh
            sh += 7
            if not c & 0x80:
              break
        keys.append((t, op, v, d))
        t += w
    self.keys = keys

  def at(self, frame):
    p0 = p1 = d0 = d1 = t0 = t1 = 0
    intr, op = 1, 1
    for t, kind, v, d in self.keys:
      intr, op = op, kind
      if kind in (1, 2, 3):
        p0, p1 = p1, v
        if intr != 5 or kind == 3:
          d0, d1 = d1, 0
      elif kind == 4:
        p0, p1, d0, d1 = p1, v, d1, d
      elif kind == 5:
        d0, d1 = d1, d
        continue
      elif kind == 6:
        p0 = p1 = v
      t0, t1 = t1, t
      if t > frame:
        break
    else:
      return p1
    w = t1 - t0
    if w <= 0 or intr in (1, 6):
      return p0
    x = (frame - t0) / w
    if intr == 2:
      return p0 + (p1 - p0) * x
    x2, x3, u = x * x, x * x * x, frame - t0
    return p0 * (2 * x3 - 3 * x2 + 1) + p1 * (3 * x2 - 2 * x3) + d0 * (x3 - 2 * x2 + x) * w + d1 * (x3 - x2) * w


class Fighter:
  # model choices a fighter starts a match without (ftXx_Init_OnDeath): no pan, no bow, no hat
  NONE = dict(Gw={1, 4, 5, 6, 7, 8, 9, 10}, Gn={1}, Pe={3, 1, 6}, Pc={1, 2, 3}, Sk={1}, Fe={2})

  def __init__(self, folder, code, costume='Nr'):
    self.code = code
    self.pl = Dat(open('%s/Pl%s.dat' % (folder, code), 'rb').read())
    self.aj = open('%s/Pl%sAJ.dat' % (folder, code), 'rb').read()
    self.m = Dat(open('%s/Pl%s%s.dat' % (folder, code, costume), 'rb').read())
    root = next(o for n, o in self.pl.roots.items() if n.startswith('ftData'))
    self.root = root
    attr = self.pl.ptr(root)
    self.scale = self.pl.f(attr + 0x8C)[0]
    # animations by their names
    self.anims = {}
    tab, i = self.pl.ptr(root + 0xC), 0
    while tab + i * 0x18 + 0x18 <= len(self.pl.d) and i < 400:
      o = tab + i * 0x18
      n = self.pl.ptr(o)
      off, size = self.pl.u32(o + 4), self.pl.u32(o + 8)
      if n is not None:
        try:
          name = self.pl.s(n)
        except (UnicodeDecodeError, ValueError):
          break
        if '_ACTION_' in name:
          self.anims.setdefault(name.split('_ACTION_')[1].replace('_figatree', ''), (off, size, self.pl.ptr(o + 12)))
      i += 1
    self.joints()
    self.skin()

  def joints(self):
    m = self.m
    root = next(o for n, o in m.roots.items() if n.endswith('_joint') and 'matanim' not in n and 'shapeanim' not in n)
    self.j, self.at = [], {}

    def walk(o, parent):
      while o is not None:
        k = len(self.j)
        self.at[o] = k
        inv = m.ptr(o + 0x38)
        self.j.append(dict(o=o, parent=parent, flags=m.u32(o + 4), r=m.f(o + 0x14, 3), s=m.f(o + 0x20, 3), t=m.f(o + 0x2C, 3),
                           inv=None if inv is None else np.vstack([np.array(m.f(inv, 12)).reshape(3, 4), [0, 0, 0, 1]]), dobj=m.ptr(o + 0x10)))
        c = m.ptr(o + 8)
        if c is not None:
          walk(c, k)
        o = m.ptr(o + 0xC) if parent >= 0 else None
    walk(root, -1)

  def anim(self, name):
    off, size, _ = self.anims[name]
    a = Dat(self.aj[off:off + size])
    r = next(iter(a.roots.values()))
    frames = a.f(r + 8)[0]
    nodes, tr = a.ptr(r + 12), a.ptr(r + 16)
    out, k = [], 0
    for i in range(len(self.j)):
      n = a.u8(nodes + i)
      if n == 0xFF:
        break
      out.append([Track(a, tr + (k + q) * 12) for q in range(n)])
      k += n
    return frames, out

  def pose(self, tracks=None, frame=0):
    W, S = [], []
    for i, j in enumerate(self.j):
      r, s, t = list(j['r']), list(j['s']), list(j['t'])
      for k in (tracks[i] if tracks and i < len(tracks) else ()):
        v = k.at(frame)
        if 1 <= k.kind <= 3:
          r[k.kind - 1] = v
        elif 5 <= k.kind <= 7:
          t[k.kind - 5] = v
        elif 8 <= k.kind <= 10:
          s[k.kind - 8] = v if abs(v) > 1e-3 else 1e-3
      p = j['parent']
      ps = S[p] if p >= 0 else None
      if j['flags'] & 8:                    # classical scaling: a child is scaled with its parent
        ps = None
      l = srt(s, r, t, ps)
      if j['flags'] & 8 or p < 0:
        S.append(np.array(s) if p < 0 or not j['flags'] & 8 else np.array(s))
      else:
        S.append(np.array(s) * 1.0)
      W.append(l if p < 0 else W[p] @ l)
    return np.array(W)

  def shown(self):
    """which of the model's parts are drawn: the fine model, each choice's first"""
    x8 = self.pl.ptr(self.root + 8)
    n, tab = self.pl.u32(x8), self.pl.ptr(x8 + 4)
    hide, show = set(), set()
    if tab is None:
      return hide
    for lod in range(4):
      t = self.pl.ptr(tab + lod * 4)
      if t is None:
        continue
      for c in range(n):
        num, e = self.pl.u32(t + c * 8), self.pl.ptr(t + c * 8 + 4)
        if e is None:
          continue
        for q in range(num):
          cnt, p = self.pl.u32(e + q * 8), self.pl.ptr(e + q * 8 + 4)
          if p is None:
            continue
          ids = [self.pl.u8(p + z) for z in range(cnt)]
          (show if lod == 0 and q == 0 and c not in self.NONE.get(self.code, ()) else hide).update(ids)
    return (set(range(200)) if self.code == 'Gw' else hide) - show

  def skin(self):
    m, V, IDX, WGT, T = self.m, [], [], [], []
    hide, d_no, self.vj = self.shown(), 0, []
    for ji, j in enumerate(self.j):
      d = j['dobj'] if not j['flags'] & 0x4020 else None
      while d is not None:
        if d_no not in hide:
          p = m.ptr(d + 12)
          while p is not None:
            self.pobj(p, ji, V, IDX, WGT, T)
            p = m.ptr(p + 4)
        d_no += 1
        d = m.ptr(d + 4)
    self.v = V          # a list of (own joint, envelope or None, position)
    self.tri = np.array(T)

  def pobj(self, p, ji, V, IDX, WGT, T):
    m = self.m
    flags, n = m.u16(p + 12), m.u16(p + 14)
    kind = flags & 0x3000
    desc, o = [], m.ptr(p + 8)
    while m.u32(o) != 0xFF:
      a, t, cnt, comp = struct.unpack_from('>4I', m.d, o)
      desc.append((a, t, cnt, comp, m.u8(o + 0x10), m.u16(o + 0x12), m.ptr(o + 0x14)))
      o += 0x18
    envs = None
    if kind == 0x2000:
      envs, e = [], m.ptr(p + 0x14)
      while (q := m.ptr(e)) is not None:
        one = []
        while (jo := m.ptr(q)) is not None:
          one.append((self.at[jo], m.f(q + 4)[0]))
          q += 8
        envs.append(one)
        e += 4
    own = m.ptr(p + 0x14) if kind == 0 else None
    b, i = m.d[m.ptr(p + 16):m.ptr(p + 16) + n * 32], 0
    CB = {0: 1, 1: 1, 2: 2, 3: 2, 4: 4}
    while i < len(b) and b[i]:
      prim, num = b[i] & 0xF8, struct.unpack_from('>H', b, i + 1)[0]
      i += 3
      first = len(V)
      for _ in range(num):
        mi, pos = 0, None
        for a, t, cnt, comp, frac, stride, arr in desc:
          if t == 0:
            continue
          if a <= 8:
            if a == 0:
              mi = b[i] // 3
            i += 1
            continue
          if t == 1:
            if a in (11, 12):
              w = {0: 2, 1: 3, 2: 4, 3: 2, 4: 3, 5: 4}[comp]
            else:
              w = CB[comp] * ((3 if cnt else 2) if a == 9 else (9 if cnt else 3) if a in (10, 25) else (2 if cnt else 1))
            if a == 9:
              pos = (b, i, comp, frac, 3 if cnt else 2)
            i += w
            continue
          x = b[i] if t == 2 else struct.unpack_from('>H', b, i)[0]
          i += t - 1
          if a == 9:
            pos = (m.d, arr + x * stride, comp, frac, 3 if cnt else 2)
        buf, at, comp, frac, c = pos
        v = np.array(struct.unpack_from('>%d%s' % (c, 'BbHhf'[comp]), buf, at), float)
        if comp != 4:
          v = v / (1 << frac)
        if c == 2:
          v = np.append(v, 0)
        V.append((ji if own is None else (self.at[own] if mi == 1 else ji), tuple(envs[mi]) if envs else None, v))
      r = range(num - 2)
      if prim == 0x90:
        T += [(first + q, first + q + 1, first + q + 2) for q in range(0, num - 2, 3)]
      elif prim == 0x98:
        T += [(first + q, first + q + 1, first + q + 2) for q in r]
      elif prim == 0xA0:
        T += [(first, first + q + 1, first + q + 2) for q in r]
      elif prim == 0x80:
        for q in range(0, num - 3, 4):
          T += [(first + q, first + q + 1, first + q + 2), (first + q, first + q + 2, first + q + 3)]

  def groups(self):
    """vertices by what moves them"""
    if not hasattr(self, 'g'):
      g = {}
      for i, (ji, env, v) in enumerate(self.v):
        g.setdefault((ji, env), []).append(i)
      P = np.array([v for _, _, v in self.v])
      self.g = [(k, np.array(ix), np.c_[P[ix], np.ones(len(ix))]) for k, ix in g.items()]
    return self.g

  def verts(self, W):
    out = np.zeros((len(self.v), 3))
    for (ji, env), ix, P in self.groups():
      if env is None:
        M = W[ji]
      else:
        j = self.j[ji]
        right = None
        if j['flags'] & 4 and not j['flags'] & 2:
          x = ji
          while x >= 0 and not self.j[x]['flags'] & 3:
            x = self.j[x]['parent']
          inv = self.j[x]['inv'] if self.j[x]['inv'] is not None else np.eye(4)
          right = np.linalg.inv(inv) if x == ji else np.linalg.inv(W[x] @ inv) @ W[ji] if self.j[x]['flags'] & 1 else np.linalg.inv(W[x]) @ W[ji]
        if len(env) == 1 and env[0][1] >= .999999:
          k = env[0][0]
          M = W[k] @ self.j[k]['inv'] if right is not None else W[k]
        else:
          M = sum(w * (W[k] @ self.j[k]['inv']) for k, w in env)
        if right is not None:
          M = M @ right
      out[ix] = (P @ M.T)[:, :3]
    return out


class Model:
  def __init__(self, folder, code):
    self.f = f = Fighter(folder, code)
    rest = f.verts(f.pose()) * f.scale
    T = rest[f.tri]
    area = np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1)
    r = np.random.default_rng(1)
    self.k = f.tri[r.choice(len(T), POINTS, p=area / area.sum())]
    u = r.random((POINTS, 2))
    u[u.sum(1) > 1] = 1 - u[u.sum(1) > 1]
    self.u = u
    p = self.points(rest)
    self.height = np.percentile(p[:, 1], 99.5) - np.percentile(p[:, 1], .5)
    self.part = np.c_[abs(p[:, 0]), p[:, 1], p[:, 2]] / self.height      # (the left arm looks as the right one)

  def points(self, v):
    a, b, c = v[self.k[:, 0]], v[self.k[:, 1]], v[self.k[:, 2]]
    return a + self.u[:, :1] * (b - a) + self.u[:, 1:] * (c - a)

  def poses(self, name, frames=FRAMES):
    n, tr = self.f.anim(name)
    out = []
    for t in range(min(int(n), frames)):
      W_ = self.f.pose(tr, t)
      out.append((self.points(self.f.verts(W_) * self.f.scale), self.root(W_)))
    return out

  def root(self, W_):
    return W_[1][2, 3] * self.f.scale                                    # TransN: how far the animation has carried it

  def picture(self, pose, side):
    """side 1: facing right. Each pixel: the part of the body seen there, NaN where there is none"""
    p, at = pose
    x = (p[:, 2] - at) * side
    px, py = np.round(W / 2 + x * PX).astype(int), np.round(H - 30 - p[:, 1] * PX).astype(int)
    ok = (px >= 0) & (px < W) & (py >= 0) & (py < H)
    order = np.argsort((p[:, 0] * -side)[ok])
    im = np.full((H, W, 3), np.nan, np.float32)
    im[py[ok][order], px[ok][order]] = self.part[ok][order]
    return im


def spots(im, height):
  """a picture, cut to the body, with room around it to move it"""
  y, x = np.nonzero(~np.isnan(im[..., 0]))
  n = int(np.ceil(.1 * height * PX))
  return im, n, (y.min() - n, y.max() + n + 1, x.min() - n, x.max() + n + 1) if len(y) else (0, 1, 0, 1)


def unlike(a, b):
  """the share of what a shows that b has nothing like nearby: a part of the body within a fifth of its height of it,
  no further off on the screen than a tenth. (Both together: the further off, the nearer the part has to be)"""
  im, n, (y0, y1, x0, x1) = a
  y0, x0 = max(y0, n), max(x0, n)
  one = im[y0:y1, x0:x1]
  body = ~np.isnan(one[..., 0])
  one, best = one[body], np.full(int(body.sum()), 9., np.float32)
  yy, xx = np.nonzero(body)
  for dy in range(-n, n + 1):
    for dx in range(-n, n + 1):
      off = (dy * dy + dx * dx) / (n * n)
      if off < 1:
        d = b[0][np.clip(yy + y0 + dy, 0, H - 1), np.clip(xx + x0 + dx, 0, W - 1)] - one
        best = np.fmin(best, (d * d).sum(1) / .04 + off)
  return float((best > 1).mean()) if len(best) else np.nan


def differ(a, b):
  return (unlike(a, b) + unlike(b, a)) / 2


HEADER = '''// The first frame a fighter's techs, and its getups, can be told apart. Frame 1 is the first of the action. In the
// game's own order of fighters (FighterData's kind).
//
// all: every tech of the fighter can be told from every other. zekku/readable.py finds these in the game's own
// animations.

typedef struct TechsFrames
{
    unsigned char all;
    unsigned char tech[3];  // each one's own: in place, forward, back, as the fighter faces
    unsigned char up[2][4]; // lying face up, face down: stand, forward, back, attack
} TechsFrames;

#define TECHS_FIGHTERS 27
static const TechsFrames techs_frames[TECHS_FIGHTERS] = {'''


def compare(model, names):
  """how much each option differs from each other: [side][option][other][frame][the other so much sooner or later]"""
  poses = [model.poses(n) for n in names]
  out = np.full((2, len(names), len(names), FRAMES, 2 * NEAR + 1), np.nan)
  for s, side in enumerate((1, -1)):
    pics = [[spots(model.picture(q, side), model.height) for q in p] for p in poses]
    for a in range(len(names)):
      for b in range(len(names)):
        for t in range(len(pics[a])):
          for g in range(-NEAR, NEAR + 1) if a != b else ():
            if 0 <= t + g < len(pics[b]):
              out[s, a, b, t, g + NEAR] = differ(pics[a][t], pics[b][t + g])
  return out


def part(diff, a, b):
  """the frame option a can be told from b by, from either side"""
  last = 0
  for one in diff[:, a, b]:
    seen = np.min(np.maximum.accumulate(np.nan_to_num(one), 0), 1)
    now = np.nan_to_num(one[:, NEAR], nan=1)
    last = max(last, next((f + 1 for f in range(FRAMES) if seen[f] >= LIMIT and now[f] >= LIMIT and
                           not (seen[f] < .5 and (now[f + 1:f + 4] < .05).any())), FRAMES))
  return last


def fighter(args):
  model = Model(*args)
  rows = []
  for names, num in ((TECHS, 3), (UPS[0], 4), (UPS[1], 4)):
    diff = compare(model, names)
    rows.append([max(part(diff, a, b) for b in range(len(names)) if b != a) for a in range(num)])
  return rows


def main(folder):
  codes = sorted({c for c, _ in FIGHTERS})
  with multiprocessing.Pool(min(12, os.cpu_count() or 1)) as pool:
    found = dict(zip(codes, pool.map(fighter, [(folder, c) for c in codes], 1)))
  one = lambda row: '{' + ', '.join(map(str, row)) + '}'                                    # noqa: E731
  out = [HEADER]
  for code, name in FIGHTERS:
    tech, up, down = found[code]
    out.append('    {%d, %s, {%s, %s}}, // %s' % (max(tech), one(tech), one(up), one(down), name))
  here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'patch', 'events', 'techs', 'techs_frames.h')
  with open(here, 'w', encoding='utf-8', newline='\n') as f:
    f.write('\n'.join(out + ['};', '']))
  print('\n'.join(out[1:]))


if __name__ == '__main__':
  if len(sys.argv) != 2:
    raise SystemExit(__doc__)
  main(sys.argv[1])
