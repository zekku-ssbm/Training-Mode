"""Faults a player saw, each made to happen in the running game and looked at in its memory.

A test build (build.py with TM_PROBE=1) has probe.c in it: it plays a script of inputs and settings one frame at a time
and keeps what is asked of every frame. Game below writes the script and reads the answer through any object with
read(address, length) and write(address, bytes) on the emulated memory. Every case says 'ok' or 'fault' and what it saw.
"""
import re
import struct
import time

PROBE = 0x81900000
CMDS, FIELDS, ROWS, WORDS = 2048, 300, 1500, 301
AT = dict(go=8, done=12, tick=16, matches=20, beat=24, cmd_num=28, cmd_next=32, field_num=36, length=40, row_num=44,
          x=48 + 4 + 64)
AT['cmds'] = AT['x'] + 128
AT['fields'] = AT['cmds'] + CMDS * 20
AT['rows'] = AT['fields'] + FIELDS * 8
PAD, POKE, OPTION, SAVE, LOAD, PLACE, CALL, SAY = range(8)
ME, ME2, CPU, CPU2, ABS, EVENT, ITEM = range(7)
SLOTS = {'me': ME, 'me2': ME2, 'cpu': CPU, 'cpu2': CPU2}
A, B, X, Y, Z, L, R, START = 0x100, 0x200, 0x400, 0x800, 0x10, 0x40, 0x20, 0x1000
LEFT, RIGHT, DOWN, UP = 1, 2, 4, 8
FIGHTER = {  # what is kept of a fighter: its place in his data, bytes, kind
  'state': (0x10, 4, 'i'), 'anim': (0x14, 4, 'i'), 'face': (0x2C, 4, 'f'), 'vx': (0x80, 4, 'f'), 'vy': (0x84, 4, 'f'),
  'kx': (0x8C, 4, 'f'), 'ky': (0x90, 4, 'f'), 'x': (0xB0, 4, 'f'), 'y': (0xB4, 4, 'f'), 'air': (0xE0, 4, 'i'),
  'frame': (0x894, 4, 'f'), 'pct': (0x1830, 4, 'f'), 'hitlag': (0x195C, 4, 'f'), 'sx': (0x620, 4, 'f'), 'sy': (0x624, 4, 'f'),
  'cx': (0x638, 4, 'f'), 'cy': (0x63C, 4, 'f'), 'held': (0x65C, 4, 'i'), 'trig': (0x650, 4, 'f'), 'shield': (0x1998, 4, 'f'),
  'f18': (0x2218, 4, 'i'), 'f1c': (0x221C, 4, 'i'), 'v1': (0x2340, 4, 'f'), 'instance': (0x18EC, 2, 'i'), 'jumps': (0x1968, 1, 'i'),
}
WATCH = {'timer': (0x8046B6C4, 4, 'i')}
FD, BATTLEFIELD, STORY, FOUNTAIN = 32, 31, 8, 2
FALCON, DK, FOX, BOWSER, LINK, MARTH, NESS, PEACH, ICS, PUFF, SAMUS, YOSHI, ZELDA, SHEIK, FALCO, GANON = 0, 1, 2, 5, 6, 9, 11, 12, 14, 15, 16, 17, 18, 19, 20, 25
LAB = 'Training Lab'
GENERAL, CPUS, RECORD, INFO = 0, 1, 2, 3


class Frame(dict):
  def __getattr__(self, k):
    return self[k]


class Frames(list):
  """Every frame of a script: rows[i].cpu.state and on; t is the script's own frame."""

  def of(self, who, what):
    return [r[who][what] for r in self]

  def runs(self, who='cpu', what='state', start=0):
    """[(value, frames in a row)]"""
    out = []
    for r in self:
      if r.t < start:
        continue
      if out and out[-1][0] == r[who][what]:
        out[-1][1] += 1
      else:
        out.append([r[who][what], 1])
    return [tuple(x) for x in out]


class Game:
  def __init__(self, memory):
    self.m = memory
    self.box = None

  def u32(self, a):
    return struct.unpack('>I', self.m.read(a, 4))[0]

  def i(self, name):
    return struct.unpack('>i', self.m.read(PROBE + AT[name], 4))[0]

  def set(self, name, v):
    self.m.write(PROBE + AT[name], struct.pack('>i', v))

  def state(self):
    return {k: self.i(k) for k in ('matches', 'beat', 'tick', 'go', 'done')}

  def ready(self):
    b = self.m.read(PROBE, 8)
    if b != b'ZKPROBE1':
      return False
    n = self.i('beat')
    time.sleep(.2)
    return self.i('beat') > n

  def wait(self, what, fn, seconds=10):
    end = time.time() + seconds
    while time.time() < end:
      if fn():
        return
      time.sleep(.005)
    raise TimeoutError('%s: %s' % (what, self.state()))

  def where(self):
    """The words the game's own stack points at (a file's name, an assertion's), when it stands still."""
    stack = self.m.read(0x804DEC00, 0x10000)
    seen = []
    for a in range(0, len(stack), 4):
      v = struct.unpack_from('>I', stack, a)[0]
      if 0x80003100 <= v < 0x81700000:
        b = self.m.read(v, 40).split(b'\0')[0]
        if 5 <= len(b) < 40 and all(32 <= c < 127 for c in b) and (b'.' in b or b'_' in b) and b not in [x[1] for x in seen]:
          seen.append((hex(0x804DEC00 + a), b))
    print('  stands with', *[x[1].decode() for x in seen][:40])
    code = [struct.unpack_from('>I', stack, a)[0] for a in range(0, len(stack), 4)]
    print('  code', *['%08x' % v for v in code if 0x80005940 <= v < 0x803B7000 and v % 4 == 0][:60])

  def go(self, step):
    """The routine's step, as its match (zekku/FORMAT.md's box)."""
    if self.box is None:
      mem, i = self.m.read(0x80000000, 0x1800000), -1
      while (i := mem.find(b'MLROUBOX', i + 1)) >= 0:
        if struct.unpack_from('>I', mem, i + 8)[0] == 0x80000000 + i:
          self.box = 0x80000000 + i
    if self.m.read(self.box + 0x12, 1)[0] != step:
      n = self.i('matches')
      self.m.write(self.box + 0x1C, struct.pack('>I', step))
      self.m.write(self.box + 0x18, struct.pack('>I', self.u32(self.box + 0x18) + 1))
      self.wait('step %d' % step, lambda: self.i('matches') > n and self.m.read(self.box + 0x12, 1)[0] == step, 25)
      time.sleep(.3)
    self.wait('the match', lambda: self.play([], 3) is not None, 10)
    self.play([], 60)

  def play(self, script, frames, more=None):
    """script: [(frame, what, ...)] of pad(), poke() and the rest below; -> Frames"""
    script = sorted(script, key=lambda c: c[0])
    fields = [(SLOTS[w], v[1], v[0]) for w in SLOTS for v in FIGHTER.values()]
    extra = dict(WATCH, **(more or {}))
    fields += [(v[3] if len(v) > 3 else ABS, v[1], v[0]) for v in extra.values()]
    self.m.write(PROBE + AT['cmds'], b''.join(struct.pack('>hBB4I', c[0], c[1], c[2], *[x & 0xFFFFFFFF for x in c[3:7]]) for c in script))
    self.m.write(PROBE + AT['fields'], b''.join(struct.pack('>BBHI', b, 0, n, a) for b, n, a in fields))
    self.set('cmd_num', len(script)); self.set('field_num', len(fields)); self.set('length', frames)
    n = self.i('go') + 1
    self.set('go', n)
    self.wait('the script', lambda: self.i('done') == n, 15 + frames / 30)
    rows, out = self.i('row_num'), Frames()
    raw = self.m.read(PROBE + AT['rows'], rows * WORDS * 4)
    kinds = [v[2] for _ in SLOTS for v in FIGHTER.values()] + [v[2] for v in extra.values()]
    for r in range(rows):
      words = [struct.unpack_from('>' + k, raw, r * WORDS * 4 + 4 + i * 4)[0] for i, k in enumerate(kinds)]
      f, i = Frame(t=struct.unpack_from('>i', raw, r * WORDS * 4)[0]), 0
      for w in SLOTS:
        f[w] = Frame(zip(FIGHTER, words[i:i + len(FIGHTER)]))
        i += len(FIGHTER)
        f[w]['inlag'] = f[w].f18 >> 13 & 1        # 0x221A 0x20
        f[w]['stun'] = f[w].f1c >> 25 & 1         # 0x221C 0x02
        f[w]['dead'] = f[w].f1c >> 30 & 0
      f.update(zip(extra, words[i:]))
      out.append(f)
    return out


def _f(v):
  return struct.unpack('>I', struct.pack('>f', v))[0]


def pad(at, buttons=0, x=0, y=0, cx=0, cy=0, l=0, r=0, port=0):
  return (at, PAD, port, buttons, struct.unpack('>I', struct.pack('>4b', x, y, cx, cy))[0], l << 8 | r, 0)


def tap(at, buttons=0, frames=1, port=0, **kw):
  return [pad(at, buttons, port=port, **kw), pad(at + frames, port=port)]


def poke(at, who, where, value, size=4):
  return (at, POKE, who, where, _f(value) if isinstance(value, float) else value, size, 0)


def option(at, menu, row, value):
  return (at, OPTION, 0, menu, row, value, 0)


def place(at, who, x, y=0., face=1, ground=1):
  return (at, PLACE, who, _f(float(x)), _f(float(y)), face, ground)


def call(at, fn, *args):
  return (at, CALL, len(args), fn, *(list(args) + [0, 0, 0])[:3])


def save(at):
  return (at, SAVE, 0, 0, 0, 0, 0)


def load(at):
  return (at, LOAD, 0, 0, 0, 0, 0)


def say(at, kind, queue, number=0):
  return (at, SAY, 0, kind, queue, number, 0)


def shown(g, n):
  """What the build shows a program that looks in (PROBE_SHOW), and the readouts: 2 how many, 3 kind, 5 number."""
  return g.u32(PROBE + AT['x'] + 4 * n)


READ = dict(says=(PROBE + AT['x'] + 8, 4, 'i'), sort=(PROBE + AT['x'] + 12, 4, 'i'), said=(PROBE + AT['x'] + 20, 4, 'i'))


def osd(g, at, *ids):
  """Those readouts on, by their numbers (ASM/training-mode/Globals.s), the others off."""
  return poke(at, ABS, g.u32(0x804D3EE0) + 0x1F24, sum(1 << i for i in ids))


# the Lab's rows
PCT, BEHAVE, SHIELDS, INTANG, SDI, SDIDIR, TDI, _, TECHS, MASH, GROUND, AIR, SHIELD, FRAMES, HITS, SHIELDHITS = range(16)
TECH, GETUP = 100, 101       # on the page Tech Options
FIRST = {PCT: 0, BEHAVE: 0, SHIELDS: 1, INTANG: 0, SDI: 0, SDIDIR: 0, TDI: 5, TECH: 1, GETUP: 1, MASH: 0, GROUND: 1, AIR: 1, SHIELD: 1, FRAMES: 0, HITS: 1, SHIELDHITS: 1}


def lab(gap=8., pct=0, at=0, **cpu):
  """The Lab set up: the CPU `gap` in front of the player, in the middle, and its settings (SDI, DI and the rest off)."""
  rows = {**FIRST, **{globals()[k]: v for k, v in cpu.items()}}
  rows[PCT] = pct
  out = [pad(at)] + [option(at, CPUS + (0x100 * (TECHS + 1) if k >= 100 else 0), k % 100, v) for k, v in rows.items()]
  out += [option(at, RECORD, 2, 0), option(at, RECORD, 4, 0), option(at, GENERAL, 0, 0)]
  return out + [place(at, ME, -gap / 2, 0, 1), place(at, CPU, gap / 2, 0, -1)]


class Case:
  def __init__(self, match, fn):
    self.match, self.fn, self.name = match, fn, fn.__name__

  def run(self, g):
    good, seen = self.fn(g)
    return ('ok' if good else 'fault'), seen


CASES = []


def case(*match):
  def keep(fn):
    CASES.append(Case(match, fn))
    return fn
  return keep


def text(g, holder):
  """The first line of the Text object `holder` points at; a sign that is no letter or digit is '.'"""
  raw = g.m.read(g.u32(g.u32(holder) + 0x5C), 300)
  signs = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'
  out, i = '', 14                           # (past the line's place, color and size)
  while i < len(raw) - 1 and raw[i] != 0x0F:
    if raw[i] in (0x20, 0x40):
      out += signs[raw[i + 1]] if raw[i] == 0x20 and raw[i + 1] < len(signs) else '.'
      i += 1
    i += 1
  return out


def event_data(g):
  return g.u32(g.u32(g.u32(PROBE + AT['x'] + 4) + 8) + 0x2C)


CTR = dict(hitnum=(6, 1, 'i', EVENT), cstate=(4, 1, 'i', EVENT), kind=(14, 1, 'i', EVENT), since=(8, 1, 'i', EVENT))
SPOT, ROLLS = 235, (233, 234)


# --- the Lab: display ---------------------------------------------------------

@case(LAB, FOX, FALCO, FD)
def advance_on_l_with_a_shielding_opponent(g):
  """Frame advance on L: the press is the frame's, not the player's shield."""
  s = lab(30, BEHAVE=1) + [option(20, GENERAL, 0, 1)]
  for i in range(8):
    s += [pad(30 + i * 6, L, l=255), pad(33 + i * 6)]
  r = g.play(s + [option(90, GENERAL, 0, 0)], 95)
  states = {x.me.state for x in r if x.t > 30}
  return not states & set(range(178, 183)), (sorted(states), r.runs('cpu')[-3:], [x.t for x in r if 20 < x.t < 90])


@case(LAB, FOX, FALCO, FD)
def light_hits_are_countered(g):
  """Fox's drill does not knock down: the answer comes as the hitstun ends."""
  r = g.play(lab(6, pct=0) + tap(20, X, 2) + [pad(27, 0, cy=-80), pad(29), pad(33, 0, y=-80), pad(36)], 120, CTR)
  return answered(r, 'cpu', {SPOT})


@case(LAB, FALCO, MARTH, FD)
def a_laser_is_countered(g):
  r = g.play(lab(30) + tap(20, B, 2), 140, CTR)
  return answered(r, 'cpu', {SPOT})


@case(LAB, FOX, FALCO, FD)
def a_jab_is_countered(g):
  r = g.play(lab(8) + tap(20, A), 90, CTR)
  return answered(r, 'cpu', {SPOT})


@case(LAB, SHEIK, DK, FD)
def needles_are_countered(g):
  r = g.play(lab(40) + tap(20, B, 1) + tap(40, L), 160, CTR)
  return answered(r, 'cpu', {SPOT})


@case(LAB, FOX, FALCO, FD)
def an_air_hit_is_countered(g):
  """A weak hit in the air: airdodge as its hitstun ends."""
  r = g.play(lab(6) + [place(18, CPU, 5, 14, -1, 0)] + tap(20, A, y=50), 120, CTR)
  return answered(r, 'cpu', {236, 43})


def answered(r, who, want):
  stun = [x.t for x in r if x[who].stun]
  if not stun:
    hit = [x.t for x in r if x[who].hitlag > 0]
    if not hit:
      return False, ('not hit', r.runs('me'), r.runs(who))
    stun = hit
  first = next((x.t for x in r if x.t >= stun[-1] and x[who].state in want), None)
  late = None if first is None else first - stun[-1]
  return late is not None and late <= 3, 'answers %s frames after the hitstun; %s' % (late, r.runs(who))


@case(LAB, MARTH, FALCO, FD)
def a_broken_grab_is_countered(g):
  r = g.play(lab(12, MASH=3) + tap(20, Z), 260, CTR)
  free = next((x.t for x in r if x.cpu.state in (229, 230)), None)
  got = next((x.t for x in r if free and x.t > free and x.cpu.state in (SPOT, 236)), None)
  return got is not None, (free, got, r.runs())


@case(LAB, MARTH, FALCO, FD)
def a_pummel_keeps_the_count_of_hits(g):
  """What was planned for hit 2 comes with hit 2 of the grab, not again with the first."""
  s = lab(9, HITS=9) + tap(20, A) + tap(80, Z) + tap(120, A) + tap(160, y=80)
  r = g.play(s, 230, CTR)
  n = [(x.t, x.hitnum) for i, x in enumerate(r) if i == 0 or r[i - 1].hitnum != x.hitnum]
  return [k for _, k in n][-3:] == [0, 1, 2] or [k for _, k in n] == [0, 1, 2, 0], (n, r.runs(), r.runs('me'))


@case(LAB, FALCON, FOX, FD)
def sdi_more_than_once(g):
  """High SDI: more than one step in a long hitlag."""
  steps, n = [], 0
  for k in range(4):                        # (a hitlag made 30 frames long)
    r = g.play(lab(8, SDI=3, SDIDIR=1, pct=20) + tap(20, 0, cy=80) + [], 60)
    hit = next((x.t for x in r if x.cpu.inlag), 32)
    r = g.play(lab(8, SDI=3, SDIDIR=1, pct=20) + tap(20, 0, cy=80) + [poke(hit + 1, CPU, 0x195C, 30.)], 90)
    lag = [x.cpu for x in r if x.cpu.inlag]
    n = len(lag)
    steps.append(sum(abs(b.x - a.x) + abs(b.y - a.y) > 1 for a, b in zip(lag, lag[1:])))
  return min(steps) > 2, ('steps in %d frames of hitlag' % n, steps)


@case(LAB, FALCON, FOX, 31)
def a_jump_answer_near_the_edge(g):
  out = []
  for row, v in (('GROUND', 21), ('GROUND', 22), ('AIR', 2), ('AIR', 3)):
    s = lab(8, **{row: v})
    if row == 'GROUND':
      s += [place(1, ME, 52, 0, 1), place(1, CPU, 60, 0, -1)] + tap(20, A)
    else:
      s += [place(1, ME, 52, 0, 1), place(18, CPU, 58, 14, -1, 0)] + tap(20, A, y=50)
    r = g.play(s, 400)
    out.append((row, v, round(min(r.of('cpu', 'y'))), max(r.of('cpu', 'x')) // 1, r.runs()[:9]))
  return all(o[2] > -100 for o in out), out


# --- throws -------------------------------------------------------------------

THROWS = {'f': dict(x=80), 'b': dict(x=-80), 'u': dict(y=80), 'd': dict(y=-80)}


def let_go(g, tdi, way):
  """(the stick on a throw's last frame, the knockback as it lets go)"""
  r = g.play(lab(10, pct=60, TDI=tdi) + tap(20, Z) + tap(45, 0, **way), 150)
  thrown = [i for i, x in enumerate(r) if 239 <= x.cpu.state <= 243]
  if not thrown or thrown[-1] + 2 >= len(r):
    return None, r.runs()[:6]
  a, b = r[thrown[-1]].cpu, r[thrown[-1] + 1].cpu
  return a, b


def throw_di(g, tdi, who):
  """In or out: across the way the throw sends, on the side it says. A throw straight up (90 to 94 degrees) has no side."""
  import math
  bad, seen = 0, []
  known = g.__dict__.setdefault('known', {})
  for name, way in THROWS.items():
    if (who, name) not in known:
      known[who, name] = let_go(g, 5, way)
    a, b = known[who, name]
    c, d = let_go(g, tdi, way)
    if a is None or c is None:
      seen.append((name, 'no throw', b, d))
      bad += 1
      continue
    size = math.hypot(b.kx, b.ky)
    across = abs(b.kx * c.sx + b.ky * c.sy) / size / (math.hypot(c.sx, c.sy) or 1)
    side = c.sx * b.kx * (1 if tdi == 2 else -1)
    good = across < .25 and (side > 0 or abs(b.kx) / size < .08 or abs(c.sx) < .1)
    bad += not good
    seen.append((name, 'ok' if good else 'WRONG', 'sent %d deg' % math.degrees(math.atan2(b.ky, b.kx)), 'stick %.2f %.2f' % (c.sx, c.sy)))
  return bad == 0, seen


for _who, _name in ((FOX, 'fox'), (MARTH, 'marth'), (SHEIK, 'sheik'), (FALCON, 'falcon'), (NESS, 'ness'), (PEACH, 'peach'), (GANON, 'ganon'), (PUFF, 'puff'), (8, 'mario'), (13, 'pikachu'), (10, 'mewtwo'), (SAMUS, 'samus')):
  for _k, _way in ((1, 'in'), (2, 'out')):
    def _fn(g, k=_k, who=_who):
      return throw_di(g, k, who)
    _fn.__name__ = 'throws_%s_%s' % (_name, _way)
    case(LAB, _who, FALCO if _who != FALCO else FOX, FD)(_fn)


# --- the events of their own --------------------------------------------------
LCL, LEDGE, WAVE = 'L-Cancel Training', 'Ledgedash Training', 'Wavedash Training'
LCD = dict(total=(0x22, 2, 'i', EVENT), ff=(0x1A, 1, 'i', EVENT))
WVD = dict(at=(0x60, 1, 'i', EVENT), early=(0x62, 1, 'i', EVENT), tries=(0x6C, 4, 'i', EVENT), wt=(0x5C, 4, 'i', EVENT))
LDD = dict(reset=(0xC, 2, 'i', EVENT), clock=(0x28, 4, 'i', EVENT), did=(0x30, 1, 'i', EVENT), left=(0x1990, 4, 'i', ME))


def lcl_text(g):
  d = event_data(g)
  return text(g, d + 0x24), text(g, d + 0x28)


@case(LCL, MARTH, None, BATTLEFIELD)
def a_drop_through_a_platform_is_no_aerial(g):
  g.play([place(0, ME, 0, 0, 1)] + tap(20, X, 2) + tap(36, cy=-80), 120, LCD)
  before = lcl_text(g)
  r = g.play([place(0, ME, -38, 28, 1)] + tap(20, y=-80, frames=3), 100, LCD)
  after = lcl_text(g)
  return before == after and 'Press' in before[0], (before, after, r.runs('me'))


@case(LCL, MARTH, None, FD)
def the_fastfall_of_an_autocancel_is_told(g):
  """A short hop with a neutral air that ends in the air, fastfallen late: the frame shows."""
  out = []
  for late in (2, 6):
    r = g.play([place(0, ME, 0, 0, 1)] + tap(20, X, 2) + [pad(25, A), pad(26), pad(40 + late, y=-80), pad(43 + late)], 110, LCD)
    out.append((lcl_text(g), r.runs('me')))
  return out[0][0][1] != out[1][0][1], out


@case(WAVE, MARTH, None, FD)
def one_airdodge_is_one(g):
  """A second press after the airdodge says nothing of when it was."""
  out = []
  for second in (0, 1):
    s = [place(0, ME, 0, 0, 1), pad(20, X), pad(21), pad(29, R, 40, -70, r=255)]
    s += [pad(31, R | L, 40, -70, r=255, l=255)] if second else []
    r = g.play(s + [pad(36)], 120, WVD)
    out.append((text(g, event_data(g) + 0x10), r[-1].tries, max(r.of('me', 'air')), r.runs('me')))
  return out[0][0] == out[1][0] and any(k[0] == 236 and k[1] > 2 for k in out[1][3]), out


@case(LEDGE, FOX, None, FD)
def the_c_stick_lets_go_of_the_ledge(g):
  """Let go too early, as the ledge is caught: the tip says so for the C-stick as for the stick."""
  out = []
  for way in (dict(y=-80), dict(cy=-80), dict(cx=80)):
    r = g.play([pad(0), place(4, ME, 89, -14, -1, 0)], 40, dict(LDD, tip=(0x5F, 1, 'i', EVENT)))
    t = next((x.t for x in r if x.me.state == 252), None)
    if t is None:
      return False, ('no ledge', r.runs('me'))
    r = g.play([pad(0), place(4, ME, 89, -14, -1, 0), pad(t + 4, **way), pad(t + 6)], 60, dict(LDD, tip=(0x5F, 1, 'i', EVENT)))
    out.append((way, any(x.tip & 0x40 for x in r if x.t > t), r.runs('me')[:5]))
    g.play([pad(0)], 200)
  return all(o[1] for o in out), out


# --- partners -----------------------------------------------------------------

@case(LAB, FOX, ICS, FD)
def nana_keeps_her_shield(g):
  """Popo's shield is hit and hers is not: she still shields."""
  r = g.play(lab(9, BEHAVE=1, SHIELD=0, SHIELDHITS=5) + tap(150, A) + tap(200, A), 280)
  up = [x for x in r if 140 < x.t]
  down = [x.t for x in up if not 178 <= x.cpu2.state <= 182 or x.cpu2.state == 180]
  hit = [x.t for x in up if x.cpu.state == 181]
  return bool(hit) and not down, ('Popo hit at', hit[:1], 'Nana down at', down[:3], r.runs('cpu2')[-8:])


@case(LAB, FOX, ICS, FD)
def nanas_shield_is_endless_too(g):
  r = g.play(lab(9, BEHAVE=1, SHIELDS=2, SHIELD=0, SHIELDHITS=9) + tap(60, A) + tap(100, A), 400)
  return min(x.cpu2.shield for x in r if x.t > 30) > 55, [(w, round(min(x[w].shield for x in r if x.t > 30), 1)) for w in ('cpu', 'cpu2')]


@case(LAB, ICS, FOX, FD)
def nana_forgets_what_was_before_the_load(g):
  """Popo runs, the state is loaded in the middle of it and nobody touches the controller: she stands."""
  # (she has walked up to where he was put before the save)
  r = g.play(lab(40) + [save(160), pad(180, x=80), pad(204, x=-80), pad(220), load(220)], 320)
  after = [x.me2 for x in r if x.t > 221]
  return max(abs(a.x - after[0].x) for a in after) < 2, (r.runs('me2')[-6:], [round(a.x, 1) for a in after][::12])


@case(LAB, ICS, FOX, BATTLEFIELD)
def moving_the_opponent_brings_nana(g):
  r = g.play(lab(40) + tap(40, DOWN), 80)
  return 1, r.runs()


# --- save states ----------------------------------------------------------------

def same_after_load(g, how, at, frames=50, gap=12., pct=30, before=()):
  """What follows a state saved in the middle of a move, loaded again: the same frames."""
  # (after the load the player goes on as he did after the save: what he held, and what he pressed next)
  pads = [c for c in how if c[1] == PAD]
  held = [(at + frames, *c[1:]) for c in pads if c[0] <= at][-1:]
  again = held + [(c[0] + frames, *c[1:]) for c in pads if at < c[0] < at + frames]
  s = lab(gap, pct=pct, TDI=5) + list(before) + [c for c in how if c[0] < at + frames] + [save(at), load(at + frames)] + again
  state = g.u32(g.u32(PROBE + AT['x'] + 4) + 0x2C)
  g.m.write(state, bytes(8))
  for _ in range(6):                        # (nobody still holds anybody)
    if {(x.me.state, x.cpu.state) for x in g.play([pad(0), option(0, CPUS, MASH, 3)], 60)[-3:]} == {(14, 14)}:
      break
  r = g.rows = g.play(s, at + frames * 2, dict(there=(state, 4, 'i')))
  if not any(x.there for x in r):
    return True, 'refused'
  a = [x for x in r if at <= x.t < at + frames]
  b = [x for x in r if at + frames <= x.t < at + frames * 2]
  if not a or not b:
    return False, 'no frames'
  best, why = 0, None
  for skip in (0, 1):                       # (a load may show the saved frame itself first)
    n = 0
    for p, q in zip(a, b[skip:]):
      off = [w for w in ('me', 'cpu') if p[w].state != q[w].state or abs(p[w].x - q[w].x) > .02 or abs(p[w].y - q[w].y) > .02]
      if off:
        w = off[0]
        if n >= best:
          why = (w, p[w].state, q[w].state, round(p[w].x, 2), round(q[w].x, 2), round(p[w].y, 2), round(q[w].y, 2))
        break
      n += 1
    best = max(best, n)
  return best >= frames - 6, '%d of %d the same, saved in %s/%s %s' % (best, frames, a[0].me.state, a[0].cpu.state, why if best < frames - 6 else '')


def saves(who, cpu, moves):
  def fn(g):
    out, bad = [], 0
    for name, how, at in moves:
      good, seen = same_after_load(g, how, at)
      bad += not good
      out.append((name, seen))
    return bad == 0, out
  return fn


GRAB = tap(20, Z)
for _n, _w in (('fox', FOX), ('falcon', FALCON), ('sheik', SHEIK), ('samus', SAMUS), ('yoshi', YOSHI), ('peach', PEACH), ('ness', NESS), ('puff', PUFF), ('link', LINK), ('dk', DK)):
  _fn = saves(_w, FALCO, [('neutral b', tap(20, B, 30), 34), ('side b', tap(20, B, 3, x=80), 34), ('up b', tap(20, B, 3, y=80), 34),
                          ('down b', tap(20, B, 3, y=-80), 34), ('grab', GRAB, 44),
                          ('throw f', GRAB + tap(45, x=80), 52), ('throw b', GRAB + tap(45, x=-80), 52),
                          ('throw u', GRAB + tap(45, y=80), 52), ('throw d', GRAB + tap(45, y=-80), 52)])
  _fn.__name__ = 'saved_in_a_move_' + _n
  case(LAB, _w, FALCO, FD)(_fn)


# (what turns shots around or takes them in, saved while it is up; a file cannot begin on those frames)
for _n, _w, _how in (('marios_cape', 8, tap(20, B, 3, x=80)), ('doctors_cape', 22, tap(20, B, 3, x=80)), ('foxs_reflector', FOX, [pad(20, B, y=-80)]),
                     ('ness_magnet', NESS, [pad(20, B, y=-80)]), ('zeldas_crystal', ZELDA, tap(20, B, 3)), ('marths_counter', MARTH, tap(20, B, 3, y=-80))):
  _fn = saves(_w, FALCO, [('frame %d' % at, _how, 20 + at) for at in (4, 8, 12, 16, 20, 24)])
  _fn.__name__ = 'saved_with_' + _n + '_up'
  case(LAB, _w, FALCO, FD)(_fn)


def in_flight(how, ats, gap=60.):
  """A state saved while a shot is on its way: after a load it is on its way again and hits on the same frame."""
  def fn(g):
    out, bad = [], 0
    for at in ats:
      good, seen = same_after_load(g, how, at, frames=80, gap=gap)
      hit = [x.t for x in g.rows if x.cpu.state not in (14, 0) and at < x.t]
      hits = [[t for t in hit if a <= t < a + 80] for a in (at, at + 80)]
      # (refused is no fault; a shot that hits nobody says nothing)
      bad += seen != 'refused' and not (good and hits[0] and hits[1] and abs(hits[1][0] - 80 - hits[0][0]) <= 1)
      out.append((at, seen, [h[:1] for h in hits]))
    return bad == 0 and any(o[1] != 'refused' for o in out), out
  return fn


for _n, _w, _how, _ats, _gap in (
    ('marios_fireball', 8, tap(20, B, 3), (45, 60, 70), 60.), ('luigis_fireball', 7, tap(20, B, 3), (45, 60), 50.),
    ('doctors_pill', 22, tap(20, B, 3), (45, 60, 70), 60.), ('samuss_missile', SAMUS, tap(20, B, 3, x=80), (45, 60, 75), 70.),
    ('pikachus_jolt', 13, tap(20, B, 3), (45, 60, 75), 50.),
    ('ness_fire', NESS, tap(20, B, 3, x=80), (42, 46), 40.),
    ('icicles', ICS, tap(20, B, 3), (45, 60), 40.)):
  _fn = in_flight(_how, _ats, _gap)
  _fn.__name__ = 'saved_with_' + _n + '_on_its_way'
  case(LAB, _w, FALCO, FD)(_fn)


def transforms(by_hand):
  """Down B to the other one and back, a state saved on frames all through it: the one behind sleeps meanwhile."""
  def fn(g):
    there, back = tap(20, B, 3, y=-80), tap(110, B, 3, y=-80)
    before = [option(1, RECORD, 4, 1)] if by_hand else []
    out, bad = [], 0
    for at in (22, 26, 30, 35, 41, 47, 53, 59, 75, 90, 105, 113, 118, 125, 130, 135, 145, 160):
      good, seen = same_after_load(g, there + back, at, before=before)
      bad += not good or seen == 'refused'
      out.append((at, seen))
    g.play([pad(0), option(0, RECORD, 4, 0)], 5)
    return bad == 0, out
  return fn


for _n, _w in (('sheik', SHEIK), ('zelda', ZELDA)):
  for _p in (0, 1):
    _fn = transforms(_p)
    _fn.__name__ = 'saved_in_the_transformation_of_' + _n + ('_as_the_opponent' if _p else '')
    case(LAB, *((FOX, _w) if _p else (_w, FOX)), FD)(_fn)


@case(LAB, ICS, FOX, FD)
def nana_dead_or_alive_in_the_state(g):
  """A state saved after her death has her asleep, one from before it brings her back, loaded over a game where she lives
  and over one where she is dead."""
  dies = place(60, ME2, 0, -300, 1, 0)
  # (alive first: only her leader's death or a load brings her back)
  alive = g.play(lab(40) + [save(40), dies, load(240)], 320)
  dead = g.play(lab(40) + [dies, save(240), load(300)], 380)
  over = g.play(lab(40) + [load(20)], 100)         # (that state again, over the same game)
  states = lambda r, a, b: [x.me2.state for x in r if a < x.t < b]  # noqa: E731
  return (11 not in states(alive, 0, 60) + states(alive, 243, 320) + states(dead, 0, 60) and states(alive, 230, 240)[-1] == 11 and
          set(states(dead, 303, 380) + states(over, 23, 100)) == {11},
          [r.runs('me2')[-8:] for r in (alive, dead, over)])


# --- more of the Lab ------------------------------------------------------------

@case(LAB, FOX, FALCO, FD)
def many_readouts(g):
  """Seven kinds of readout for one player, a new one every few frames: more than the five there is room for."""
  import random
  rnd = random.Random(1)
  s = [pad(0)]
  for i in range(240):
    s.append(say(2 + i * 2, rnd.randrange(7), 0, i))
  r = g.play(s, 700, READ)
  return len(r) > 600 and len(g.play([], 400)) > 300, r[-1].says


@case(LAB, FOX, FALCO, FD)
def di_line_of_throws(g):
  d = shown(g, 8)
  n = dict(a=(d + 20, 4, 'i'), b=(d + 24, 4, 'i'), va=(d + 28, 4, 'i'), vb=(d + 32, 4, 'i'))
  r = g.play(lab(10, pct=60) + [option(0, GENERAL, 8, 1)] + tap(20, Z) + tap(60, y=80) + [option(290, GENERAL, 8, 0)], 300, n)
  fly = [x for x in r if x.cpu.stun and x.cpu.state not in (239, 240, 241, 242)]
  return bool(fly) and all(x.a + x.b > 2 for x in fly[2:]), (len(fly), [(x.a, x.b) for x in fly[:3]], r.runs()[-6:])


def di_line_of_a_hit(g):
  d = shown(g, 8)
  n = dict(a=(d + 20, 4, 'i'), b=(d + 24, 4, 'i'))
  r = g.play(lab(8, pct=60) + [option(0, GENERAL, 8, 1)] + tap(20, 0, cy=80) + [option(190, GENERAL, 8, 0)], 200, n)
  fly = [x for x in r if x.cpu.stun or x.cpu.inlag]
  return bool(fly) and sum(x.a + x.b > 2 for x in fly) > 10, (len(fly), [(x.a, x.b) for x in fly[::8]])


for _n, _w in (('falco', FALCO), ('sheik', SHEIK), ('zelda', ZELDA), ('ice climbers', ICS)):
  def _fn(g):
    return di_line_of_a_hit(g)
  _fn.__name__ = 'di_line_of_a_hit_on_' + _n.replace(' ', '_')
  case(LAB, FOX, _w, FD)(_fn)


@case(LAB, FOX, FALCO, FD)
def raw_stick_of_the_opponent_played_by_hand(g):
  """Info Display on the opponent while the CPU is under your control: the stick is the one that moves him."""
  out = []
  for ply, mode in ((0, 0), (1, 1)):
    s = lab(60) + [option(2, INFO, 0, ply), option(2, INFO, 3, 8)] + ([option(2, RECORD, 4, mode)] if mode else []) + [pad(20, x=40)]
    g.play(s, 60)
    out.append(text(g, PROBE + AT['x'] + 36))
    g.play([option(0, RECORD, 4, 0), option(0, INFO, 3, 0)], 5)
  return out[0] == out[1], out


@case(LAB, FOX, FALCO, FD)
def a_color_goes_with_the_load(g):
  """An electric hit, then a load of the state from before it."""
  c = {'c%d' % i: (0x408 + 4 * i, 4, 'I', CPU) for i in range(96)}
  out = []
  for how, at in ((tap(60, B, 2, y=-80), 64), (tap(60, B, 2, y=-80), 70)):
    r = g.play(lab(6, pct=20) + [save(40)] + how + [load(at)], 110, c)
    was = next(x for x in r if x.t == 41)
    now = next(x for x in r if x.t == at + 1)
    hit = next(x for x in r if x.t == at - 1)
    out.append((at, [(k, hex(was[k]), hex(hit[k]), hex(now[k])) for k in c if was[k] != now[k] and not 0x80000000 <= now[k] < 0x81800000]))
  return all(not o[1] for o in out), out


@case(LAB, MARTH, FALCO, FD)
def what_was_recorded_is_played(g):
  out, bad = [], 0
  for name, how in (('light shield', [pad(30, l=70), pad(50)]), ('dash back', [pad(30, x=-45), pad(31, x=-80), pad(40)]),
                    ('slow turn', [pad(30, x=-22), pad(31, x=-80), pad(40)]), ('dash dance', [pad(30, x=80), pad(38, x=-30), pad(39, x=-80), pad(45, x=20), pad(46, x=80), pad(52)])):
    pressed = [option(8, RECORD, 0, -1)]
    r = g.play(lab(60) + pressed + [option(12, RECORD, 2, 1)] + how + [option(80, RECORD, 2, 2)], 150)
    a, b = [x for x in r if 13 <= x.t < 78], [x for x in r if x.t > 80]
    i = next((i for i, x in enumerate(a) if x.me.state != 14), 0)
    j = next((j for j, x in enumerate(b) if x.me.state != 14), 0)
    n = 0
    for p, q in zip(a[i:], b[j:]):
      if p.me.state != q.me.state or abs(p.me.vx - q.me.vx) > .01 or abs(p.me.trig - q.me.trig) > .01:
        break
      n += 1
    bad += n < 25
    out.append((name, n, Frames(a[i:]).runs('me')[:5], Frames(b[j:]).runs('me')[:5], [round(x.me.trig, 2) for x in (a[i:] + a)[:1] + (b[j:] + b)[:1]]))
  g.play([option(0, RECORD, 2, 0)], 3)
  return bad == 0, out


@case(LAB, SAMUS, FALCO, BATTLEFIELD)
def a_homing_missile_follows(g):
  it = dict(kind=(0x10, 4, 'i', ITEM), ix=(0x4C, 4, 'f', ITEM), iy=(0x50, 4, 'f', ITEM), ivy=(0x44, 4, 'f', ITEM))
  out = []
  for y, ground in ((0, 1), (30, 1)):
    r = g.play(lab(70) + [place(1, CPU, 30, y, -1, ground)] + [pad(4, x=62), pad(20, B, x=62), pad(23)], 120, it)
    fly = [x for x in r if x.kind == 95 and x.me.state != 14]
    out.append((y, [(round(x.ix), round(x.iy, 1)) for x in fly[::8]], round(r[60].cpu.y, 1), r.runs('me')))
  teams = g.m.read(0x8046DB70, 1)[0], [g.m.read(g.u32(g.u32(0x80453080 + i * 0xE90 + 0xB0) + 0x2C) + 0x61B, 1)[0] for i in (0, 1)]
  return any(o[1] and o[1][-1][1] - o[1][0][1] > 5 for o in out[1:]), (teams, out)


@case(LAB, FOX, FALCO, FD)
def acting_after_a_buffered_step_is_read(g):
  """Out of an aerial's landing: a frame of standing, a step, then the attack."""
  out = []
  for name, end in (('jab after standing', [pad(61, A), pad(63)]), ('step then jab', [pad(56, x=45), pad(61), pad(64, A), pad(66)])):
    r = g.play(lab(60) + [osd(g, 0, 16)] + tap(20, X, 2) + tap(28, A) + end, 130, READ)
    land = [x.t for x in r if 70 <= x.me.state <= 74]
    out.append((name, 'readouts', r[-1].says - r[20].says, 'said', r[-1].said, 'landing', land[:1] + land[-1:], r.runs('me')[-6:]))
  return all(o[2] == 1 for o in out), out


@case(LAB, FALCO, FOX, FD)
def acting_out_of_a_laser_is_read(g):
  """You are the one hit: Info for the opponent under your control."""
  out = []
  for wait in (0, 2):
    s = lab(40, GROUND=1, FRAMES=wait) + [osd(g, 0, 28)] + tap(30, B, 2)
    r = g.play(s, 160, READ)
    stun = [x.t for x in r if x.cpu.stun]
    act = next((x.t for x in r if stun and x.t > stun[-1] and x.cpu.state == SPOT), None)
    out.append((wait, 'readouts', r[-1].says - r[10].says, 'said', r[-1].said, stun[-1:], act, r.runs()[:7]))
  return all(o[2] > 0 for o in out), out


@case(LAB, BOWSER, FALCO, FD)
def the_state_name_in_throws(g):
  r = g.play(lab(12) + [option(1, INFO, 0, 1), option(1, INFO, 3, 2)] + tap(20, Z) + tap(50, A) + tap(90, x=80), 200)
  one = text(g, PROBE + AT['x'] + 36)
  r = g.play(lab(12) + tap(20, B, 2, x=80) + tap(70, x=80), 300)
  g.play([option(0, INFO, 0, 0), option(0, INFO, 3, 0)], 5)
  return True, (one, r.runs())


# --- events from before -----------------------------------------------------------
SDI_EVENT, ARMADA = 'SDI Training', 'Armada-Shine Training'


@case(SDI_EVENT, MARTH, None, FD)
def marth_cannot_jump_out_of_up_airs(g):
  """Jumping at once and not doing any SDI: Fox's second hit must come."""
  s = []
  for t in range(0, 1200, 2):
    s.append(pad(t, X if t % 4 == 0 else 0))
  r = g.play(s, 1200)
  hits = [(x.t, x.cpu.frame) for i, x in enumerate(r) if i and x.me.pct > r[i - 1].me.pct and x.cpu.state == 68]
  first = [t for t, f in hits if f < 10 and t < 1180]
  out = [t for t in first if not any(0 < u - t < 8 for u, _ in hits)]
  return len(first) > 3 and not out, '%d first hits, out of %d of them without SDI' % (len(first), len(out))


@case(ARMADA, ICS, None, FD)
def nana_changes_sides_too(g):
  out = []
  for k in range(6):
    r = g.play([pad(0)] + tap(10, LEFT, 2) + [pad(14)], 40)
    out.append((round(r[-1].me.x), round(r[-1].me2.x), r[-1].me2.state))
  return all(a * b > 0 and abs(a - b) < 40 for a, b, _ in out), out


@case(LAB, PEACH, SAMUS, FD)
def nothing_is_saved_unasked(g):
  """A minute of any buttons but the D-Pad, turnips and all: no state is saved."""
  import random
  rnd = random.Random(5)
  state = g.u32(g.u32(PROBE + AT['x'] + 4) + 0x2C)
  g.m.write(state, bytes(8))
  s = lab(20)
  for t in range(20, 1400, 6):
    s.append(pad(t, rnd.choice((0, A, B, X, Z, R, L, A | B)), rnd.choice((-80, 0, 80)), rnd.choice((-80, -80, 0, 80)), l=0))
  saved = 0
  for _ in range(3):
    r = g.play(s, 1400, dict(there=(state, 4, 'i')))
    saved = max(x.there for x in r)
  return saved == 0, (saved, len(r))


@case(LAB, FOX, MARTH, FD)
def di_on_hits_to_either_side(g):
  """In and out on a back air to the left, a down smash behind and an up smash: across the way it sends, on the side it says."""
  import math
  bad, out = 0, []
  back = [place(1, ME, 4, 0, 1), place(1, CPU, -4, 0, 1)]
  for name, how in (('back air', back + tap(20, X, 2) + tap(28, 0, cx=-80)), ('down smash behind', back + tap(20, 0, cy=-80)),
                    ('up smash', tap(20, 0, cy=80)), ('down smash in front', tap(20, 0, cy=-80))):
    known = None
    for tdi in (5, 1, 2):
      r = g.play(lab(8, pct=70, TDI=tdi) + how, 110)
      last = next((i for i, x in enumerate(r) if x.cpu.inlag and not r[i + 1].cpu.inlag), None) if any(x.cpu.inlag for x in r[:-1]) else None
      if last is None:
        out.append((name, 'not hit'))
        bad += 1
        break
      a, b = r[last].cpu, r[last + 1].cpu
      if tdi == 5:
        known = b
        continue
      size = math.hypot(known.kx, known.ky)
      across = abs(known.kx * a.sx + known.ky * a.sy) / size / (math.hypot(a.sx, a.sy) or 1)
      side = a.sx * known.kx * (1 if tdi == 2 else -1)
      good = across < .25 and (side > 0 or abs(known.kx) / size < .08 or abs(a.sx) < .1)
      bad += not good
      out.append((name, 'in' if tdi == 1 else 'out', 'ok' if good else 'WRONG', 'sent %d deg' % math.degrees(math.atan2(known.ky, known.kx)), 'stick %.2f %.2f' % (a.sx, a.sy)))
  return bad == 0, out


def tag_shown(g):
  """A name tag given to the player in the match, as picking one does: is its plate drawn over the fighter?"""
  g.play([pad(0), call(5, 0x800355E0, 0, 0), call(8, 0x802FD28C, 0)], 40)     # Melee's Player_SetNametagSlotID, and the tag anew
  plate = g.u32(g.u32(g.u32(0x804A1EE0) + 0x28) + 0x10)
  hidden = g.u32(plate + 0x14) & 0x10
  g.play([call(0, 0x800355E0, 0, 0x78)], 3)
  return hidden == 0, 'shown' if hidden == 0 else 'hidden'


for _n, _m in (('lab', (LAB, FOX, FALCO, BATTLEFIELD)), ('wavedash', (WAVE, FOX, None, BATTLEFIELD)), ('ledgedash', (LEDGE, FOX, None, FD)),
               ('lcancel', (LCL, MARTH, None, BATTLEFIELD)), ('reversal', ('Reversal Training', FOX, FALCO, BATTLEFIELD))):
  def _fn(g):
    return tag_shown(g)
  _fn.__name__ = 'the_name_tag_in_' + _n
  case(*_m)(_fn)


@case(SDI_EVENT, MARTH, None, FD)
def the_event_can_be_left_between_a_reset_and_the_throw(g):
  """The reset takes Fox's attacks off the count and leaves his hits: what a match's end sums up then must not stop the game."""
  g.play([pad(t, X if t % 4 == 0 else 0) for t in range(0, 700, 2)], 700)
  g.play([pad(0), call(1, 0x80036324, 1)], 4)                      # Melee's Player_GetStaleMoveTableIndexPtr2: the counts
  counts = g.u32(PROBE + AT['x'])
  for _ in range(80):
    attacks, hits, often = (g.u32(counts + at) for at in (0x2C, 0x1D8, 0xDC8))
    if attacks == 0 and hits > 0 and often:
      g.play([pad(0), call(1, 0x80039450, 1)], 30)                 # pl_80039450, as the match's end calls it for each player
      return True, '%d hits, no attack' % hits
    g.play([pad(0)], 5)
  return False, 'never seen with hits and no attack'
