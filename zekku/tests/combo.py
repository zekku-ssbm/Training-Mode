"""Combo Training's rules (combo_rules.h) on a PC: tables, and random combos against a second version written only from
the rules in words. Needs a C compiler for this PC on PATH (gcc, clang or cc).

  combo.py [random combos, 100000]
"""
import ctypes as C
import math
import os
import random
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
COMBOS = 100000
READY, ON, OVER = range(3)
NOT, VOID, KO, FELL, HITBACK, ESCAPED, DROPPED = range(7)
NEW, SAME, KEEP = range(3)
MOVE, MORE = 1, 2
ACTED, PUNISH, TRUE = range(3)


class Seen(C.Structure):
  _fields_ = [(n, C.c_int) for n in ('dead', 'me_dead', 'stunned', 'control', 'able', 'acted', 'me_hit', 'hit')] + [('percent', C.c_float)]


class Combo(C.Structure):
  _fields_ = [(n, C.c_int) for n in ('state', 'hits', 'control', 'free', 'acted', 'hitback')] + [('start', C.c_float), ('percent', C.c_float)]


class Move(C.Structure):
  _fields_ = [('damage', C.c_float)] + [(n, C.c_int) for n in ('angle', 'growth', 'base', 'set')]


class Stick(C.Structure):
  _fields_ = [('x', C.c_float), ('y', C.c_float)]


def build():
  cc = next(filter(None, map(shutil.which, ('gcc', 'clang', 'cc'))), None)
  if not cc:
    raise SystemExit('no C compiler for this PC (gcc, clang or cc) on PATH')
  out = os.path.join(tempfile.mkdtemp(prefix='combo-'), 'combo.dll' if os.name == 'nt' else 'combo.so')
  subprocess.run([cc, '-O1', '-shared', '-Wall', '-Werror=implicit-function-declaration', *([] if os.name == 'nt' else ['-fPIC']),
                  os.path.join(HERE, 'combo_host.c'), '-o', out, '-lm'], check=True, stdin=subprocess.DEVNULL,
                 creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
  lib = C.CDLL(out)
  for name in ('host_stale', 'host_kb'):
    getattr(lib, name).restype = C.c_float
  lib.host_range.argtypes = [C.c_float, C.c_int, C.c_int, C.c_int]
  lib.host_stale.argtypes = [C.c_float, C.c_int]
  lib.host_kb.argtypes = [C.POINTER(Move), C.c_float, C.c_int, C.c_float]
  lib.host_knockdown.argtypes = [C.POINTER(Move), C.c_int, C.c_float]
  lib.host_across.argtypes = [C.c_float, C.c_float, C.c_float, C.c_int, C.c_float, C.POINTER(Stick)]
  lib.host_ground.argtypes = [C.c_float, C.c_int, C.c_int]
  lib.host_combo.argtypes = [C.POINTER(Seen), C.c_int, C.c_float, C.c_int, C.POINTER(C.c_int), C.POINTER(Combo)]
  return lib


L = build()


def play(frames, percent=0.0, rule=PUNISH):
  """frames: dicts; gives (how it ended, at which frame, the combo)"""
  a = (Seen * len(frames))(*[Seen(**f) for f in frames])
  at, combo = C.c_int(), Combo()
  return L.host_combo(a, len(frames), percent, rule, C.byref(at), C.byref(combo)), at.value, combo


def in_words(frames, percent, rule):
  """the same from the words alone: looks back over all frames each time, keeps no counters"""
  began, hits, last_stun, start = None, 0, None, percent
  for i, f in enumerate(frames):
    if began is None:
      if f['dead'] or f['me_dead']:
        return VOID, i, 0, start
      if not f['stunned']:
        start = f['percent']
        continue
      began = i
    if f['dead']:
      return KO, i, hits, start
    if f['me_dead']:
      return (FELL if hits else VOID), i, hits, start
    if f['stunned']:
      hits += f['hit'] == MOVE
      last_stun = i
      continue
    since = frames[last_stun + 1:i + 1]
    out = HITBACK if any(x['me_hit'] for x in since) else ESCAPED if any(x['acted'] for x in since) else DROPPED
    if out == HITBACK and rule != ACTED:
      return (HITBACK if hits else VOID), i, hits, start
    free = next((n for n, x in enumerate(since) if x['control']), None)
    acted = next((n for n, x in enumerate(since) if x['acted']), None)
    if ((rule == TRUE and f['able']) or (rule == PUNISH and free is not None and len(since) - free > 45) or
        (rule == ACTED and acted is not None and len(since) - acted >= 30) or len(since) > 240):
      return (out if hits else VOID), i, hits, start
  return NOT, len(frames), hits, start


def frame(stunned=0, control=0, able=0, acted=0, hit=0, percent=0.0, dead=0, me_dead=0, me_hit=0):
  return dict(dead=dead, me_dead=me_dead, stunned=stunned, control=control, able=able, acted=acted, me_hit=me_hit, hit=hit, percent=percent)


HIT = frame(stunned=1, hit=MOVE, percent=10.0)
STUN = frame(stunned=1, percent=10.0)
AIR = frame(able=1, percent=10.0)
FREE = frame(control=1, able=1, percent=10.0)


class Rules(unittest.TestCase):
  def test_over_after_46_frames_in_control(self):
    out, at, combo = play([frame(), HIT] + [STUN] * 20 + [FREE] * 100)
    self.assertEqual((out, at, combo.hits), (DROPPED, 22 + 45, 1))

  def test_a_hit_on_the_last_frame_goes_on(self):
    self.assertEqual(play([HIT] + [FREE] * 45 + [HIT] + [STUN] * 5)[0], NOT)
    self.assertEqual(play([HIT] + [FREE] * 46 + [HIT])[:2], (DROPPED, 46))

  def test_the_count_starts_with_control_not_with_being_able(self):
    # (or a round would start over under their own escape)
    self.assertEqual(play([HIT] + [AIR] * 60 + [FREE] * 45)[0], NOT)
    self.assertEqual(play([HIT] + [AIR] * 60 + [FREE] * 46)[:2], (DROPPED, 60 + 46))

  def test_once_started_it_counts_whatever_they_do(self):
    # (a jump, a landing: no new wait on top of it)
    out, at, _ = play([HIT] + [FREE] + [AIR] * 100)
    self.assertEqual((out, at), (DROPPED, 46))

  def test_never_stalls(self):
    self.assertEqual(play([HIT] + [AIR] * 1000)[:2], (DROPPED, 241))

  def test_escaped_or_dropped(self):
    acted = dict(FREE, acted=1)
    self.assertEqual(play([HIT, acted] + [FREE] * 60)[0], ESCAPED)
    # hit again after it: what they did before does not count any more
    self.assertEqual(play([HIT, acted, HIT] + [FREE] * 60)[0], DROPPED)

  def test_two_things_on_one_frame(self):
    self.assertEqual(play([HIT, dict(HIT, dead=1, me_dead=1)])[0], KO)
    self.assertEqual(play([HIT, dict(HIT, me_dead=1)])[0], FELL)
    self.assertEqual(play([HIT, dict(HIT, me_hit=1)])[0], NOT)          # a trade
    self.assertEqual(play([HIT, dict(FREE, me_hit=1)])[0], HITBACK)
    self.assertEqual(play([HIT] + [FREE] * 45 + [dict(FREE, me_hit=1)])[0], HITBACK)

  def test_hits(self):
    more, tick = dict(HIT, hit=MORE), dict(HIT, hit=MOVE)
    self.assertEqual(play([tick, more, more, STUN, tick] + [FREE] * 50)[2].hits, 2)
    self.assertEqual(play([frame(percent=5.0, hit=MOVE)] * 10)[2].state, READY)  # a laser stuns nobody

  def test_a_grab_they_got_out_of_is_not_counted(self):
    self.assertEqual(play([STUN] * 30 + [FREE] * 60)[0], VOID)
    self.assertEqual(play([STUN] * 30 + [frame(dead=1)])[0], KO)

  def test_damage(self):
    c = play([frame(percent=30.5), dict(HIT, percent=42.25)] + [dict(FREE, percent=42.25)] * 60, 0)[2]
    self.assertAlmostEqual(c.percent - c.start, 11.75, 4)

  def test_true_combo(self):
    self.assertEqual(play([HIT] + [STUN] * 9 + [AIR], rule=TRUE)[:2], (DROPPED, 10))
    self.assertEqual(play([HIT] + [frame()] * 9 + [HIT, STUN], rule=TRUE)[0], NOT)

  def test_the_original_rule(self):
    acted = dict(AIR, acted=1)
    self.assertEqual(play([HIT] + [AIR] * 5 + [acted] + [AIR] * 60, rule=ACTED)[:2], (ESCAPED, 6 + 29))
    self.assertEqual(play([HIT] + [FREE] * 200, rule=ACTED)[0], NOT)     # they have done nothing yet
    self.assertEqual(play([HIT, acted, dict(AIR, me_hit=1)] + [AIR] * 60, rule=ACTED)[:2], (HITBACK, 1 + 29))
    # the original's one fault here: hit in those frames, it started over all the same, in the middle of the combo
    self.assertEqual(play([HIT, acted] + [AIR] * 28 + [HIT] + [STUN] * 60, rule=ACTED)[0], NOT)

  def test_right(self):
    self.assertEqual([L.host_right(o, h, g) for o, h, g in
                      ((DROPPED, 3, 3), (DROPPED, 2, 3), (KO, 1, 3), (KO, 1, 0), (DROPPED, 9, 0), (HITBACK, 4, 3), (FELL, 3, 3))],
                     [1, 0, 1, 1, 0, 1, 1])

  def test_what_is_next(self):
    done = C.c_int(0)
    nx = lambda after, right, out=DROPPED, lost=0: L.host_next(after, out, lost, right, C.byref(done), 3)   # noqa: E731
    self.assertEqual([nx(1, r) for r in (1, 1, 0, 1, 1, 1, 1)], [SAME] * 5 + [NEW, SAME])
    self.assertEqual(done.value, 1)
    self.assertEqual((nx(1, 0, VOID), done.value), (SAME, 1))
    self.assertEqual([nx(0, 0), nx(0, 1), nx(0, 0, VOID)], [NEW] * 3)
    self.assertEqual([nx(2, 1), nx(2, 0), nx(2, 1, KO, 1), nx(2, 0, VOID, 1), nx(2, 0, VOID)], [KEEP, KEEP, NEW, NEW, KEEP])

  def test_same_words_as_slippi(self):
    stunned = {*range(0x4B, 0x5C), 0x26, 0xB9, 0xC1, *range(0xDF, 0xE9), *range(0x10A, 0x131), *range(0x147, 0x153)} - {0x125}
    control = {*range(0x0E, 0x19), 0x27, 0x28, 0x29, *range(0x2D, 0x41), 0xD4}
    self.assertEqual({s for s in range(-1, 700) if L.host_stunned(s)}, stunned)
    self.assertEqual({s for s in range(-1, 700) if L.host_control(s)}, control)


class Ranges(unittest.TestCase):
  def test_borders(self):
    r = lambda p, n=3: L.host_range(p, n, 40, 80)   # noqa: E731
    self.assertEqual([r(p) for p in (0, 39, 39.9, 39.999, 40, 40.1, 79.99, 80, 999)], [0, 0, 0, 0, 1, 1, 1, 2, 2])
    self.assertEqual([r(p, 2) for p in (39.9, 40, 80, 300)], [0, 1, 1, 1])
    self.assertEqual({r(p, 1) for p in range(300)}, {0})

  def test_no_gap_no_overlap_any_order(self):
    first, last = C.c_int(), C.c_int()
    for num in (1, 2, 3):
      for a in range(0, 121, 7):
        for b in [*range(0, 121, 5), a]:
          ends = []
          for i in range(num):
            if L.host_ends(i, num, a, b, C.byref(first), C.byref(last)):
              ends.append((i, first.value, last.value))
          at = 0
          for n, (i, lo, hi) in enumerate(ends):       # each begins where the one before ended, the last has no end
            self.assertEqual(lo, at, (num, a, b, ends))
            self.assertEqual(hi == 1000, n == len(ends) - 1, (num, a, b, ends))
            at = hi + 1
          for p in range(0, 130):
            for q in (p, p + 0.5, p + 0.99):
              mine = [i for i, lo, hi in ends if lo <= int(q) and int(q) <= hi]
              self.assertEqual(mine, [L.host_range(q, num, a, b)], (num, a, b, q))


class Numbers(unittest.TestCase):
  def test_stale(self):
    self.assertAlmostEqual(L.host_stale(14, 0), 14, 5)
    self.assertAlmostEqual(L.host_stale(14, 1), 12.74, 4)
    self.assertAlmostEqual(L.host_stale(10, 3), 7.6, 4)
    self.assertAlmostEqual(L.host_stale(10, 9), 5.5, 4)
    self.assertAlmostEqual(L.host_stale(10, 30), 5.5, 4)

  def test_knockback(self):
    def by_hand(m, p, stale, w):
      d = m.set or int(m.damage)
      p = 10 if m.set else int(p) + m.damage * (1 - sum(.09 - .01 * i for i in range(stale)))
      return m.growth / 100 * (1.4 * 200 / (w + 100) * (p / 10 + p * d / 20) + 18) + m.base
    for m in (Move(12, 361, 100, 30, 0), Move(8, 80, 120, 0, 0), Move(3, 90, 100, 0, 60), Move(16.5, 45, 90, 40, 0)):
      for w in (60, 75, 100, 117):
        for stale in (0, 1, 5, 9):
          for p in (0, 0.9, 33.3, 150):
            self.assertAlmostEqual(L.host_kb(m, p, stale, w), by_hand(m, p, stale, w), 2)
          k = L.host_knockdown(m, stale, w)
          if m.set:
            self.assertEqual(k, 0 if L.host_kb(m, 0, stale, w) >= 80 else -1)
          else:
            self.assertGreaterEqual(L.host_kb(m, k, stale, w), 80)
            if k:
              self.assertLess(L.host_kb(m, k - 1, stale, w), 80)

  def test_across(self):
    def di(degrees, side, flat_up=0, much=1, kb=3):
      s = Stick()
      L.host_across(kb * math.cos(math.radians(degrees)), kb * math.sin(math.radians(degrees)), side, flat_up, much, C.byref(s))
      return round(s.x, 2) + 0, round(s.y, 2) + 0
    self.assertEqual([di(90, 1), di(90, -1), di(93, 1), di(45, -1), di(45, 1)], [(1, 0), (-1, 0), (1, .05), (-.71, .71), (.71, -.71)])
    self.assertEqual([di(0, 1), di(0, 1, 1), di(180, -1), di(0, 1, kb=0)], [(0, -1), (0, 1), (0, -1), (0, 0)])
    self.assertEqual(di(90, -1, much=.6), (-.6, 0))
    for d in range(0, 360, 3):
      for side in (1, -1):
        for up in (0, 1):
          x, y = di(d, side, up)
          self.assertAlmostEqual(x * math.cos(math.radians(d)) + y * math.sin(math.radians(d)), 0, 1)   # across, always
          self.assertGreaterEqual(x * side, -.05)
          x2, y2 = di(180 - d, -side, up)                                                                 # and mirrored
          self.assertEqual((x, y), (-x2 + 0, y2), (d, side, up))

  def test_smash_di(self):
    self.assertEqual([L.host_ground(g, 7, 4) for g in (0, 24, 24.1, 40, -1)], [1, 1, 0, 0, 0])   # 4 frames of hitlag are 4 tries
    for hitlag in range(1, 21):
      for tries in range(0, 12):
        self.assertEqual(sum(L.host_sdi(f, tries, hitlag) for f in range(hitlag + 5)), min(tries, hitlag))


class Random(unittest.TestCase):
  def test_random_combos(self):
    """made-up combos, likely and unlikely ones, against the words"""
    rng = random.Random(590)
    ends, frames_all = {}, 0
    for n in range(COMBOS):
      odd = rng.random() < .3
      frames, percent = [], round(rng.uniform(0, 150), 2)
      start = percent
      for _ in range(rng.randrange(1, 12)):
        kind = rng.choice(('hit', 'hit', 'stun', 'air', 'free', 'free', 'down', 'more', 'long'))
        for i in range(rng.choice((1, 3, 20, 44, 45, 46, 60)) if kind != 'long' else rng.choice((239, 240, 241, 300))):
          f = frame(stunned=kind in ('hit', 'stun', 'more'), control=kind == 'free', able=kind in ('free', 'air', 'long'),
                    hit=(MOVE if kind == 'hit' else MORE if kind == 'more' else 0) if i == 0 else 0)
          if f['hit']:
            percent += round(rng.uniform(.5, 25), 2)
          f['acted'] = int(f['able'] and rng.random() < .02)
          for k, p in (('dead', .0008), ('me_dead', .0005), ('me_hit', .0015)):
            f[k] = int(rng.random() < p)
          if odd and rng.random() < .05:
            k = rng.choice([x for x in f if x != 'percent'])
            f[k] = rng.randrange(3) if k == 'hit' else 1 - f[k]
          f['percent'] = percent
          frames.append(f)
      rule = rng.randrange(3)
      out, at, combo = play(frames, start, rule)
      o2, at2, hits, first = in_words(frames, start, rule)
      self.assertEqual((out, at, combo.hits), (o2, at2, hits), 'combo %d' % n)
      self.assertAlmostEqual(combo.start, first, 3)
      ends[out] = ends.get(out, 0) + 1
      frames_all += at
    print('\n%d combos, %d frames; ended %s' % (COMBOS, frames_all, {('not', 'void', 'KO', 'fell', 'hit back', 'escaped', 'dropped')[k]: v for k, v in sorted(ends.items())}))
    self.assertEqual(set(ends), set(range(7)))


if __name__ == '__main__':
  if len(sys.argv) > 1:
    COMBOS = int(sys.argv.pop())
  unittest.main()
