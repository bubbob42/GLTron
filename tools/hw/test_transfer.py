"""test_transfer.py: host test for GLTron's 50 KB transfer helpers (put_file, get_file,
fetch_big) against a fake AmiAgent: a dict file system that runs Join,
Delete, Rename, List and FileSplit like the Amiga does. No Amiga is
contacted. Run: python3 tools/hw/test_transfer.py (needs dist/GLTron)."""
import os
import random
import re
import shlex
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
import gltron_run as g  # noqa: E402

g.time.sleep = lambda s: None
SEG = 51200


class FakeAmiga:
    def __init__(self, fail_join_at=None):
        self.fs = {}
        self.max_write = 0
        self.max_read = 0
        self.max_cmd = 0
        self.max_join_args = 0
        self.joins = 0
        self.fail_join_at = fail_join_at

    def write_file(self, path, data):
        self.max_write = max(self.max_write, len(data))
        self.fs[path] = bytes(data)

    def read_file(self, path):
        if path not in self.fs:
            raise IOError('object not found: ' + path)
        self.max_read = max(self.max_read, len(self.fs[path]))
        return self.fs[path]

    def exec_command(self, cmd, timeout=None):
        self.max_cmd = max(self.max_cmd, len(cmd))
        w = shlex.split(cmd)
        w = [x for x in w if x != '>NIL:']
        op = w[0]
        if op == 'List':
            p = w[1]
            return (0, '%d\n' % len(self.fs[p])) if p in self.fs else (20, '')
        if op == 'Join':
            i = w.index('AS')
            src, out = w[1:i], w[i + 1]
            self.max_join_args = max(self.max_join_args, len(src))
            self.joins += 1
            if self.fail_join_at == self.joins:
                return 20, 'Join: disk full'
            if out in src or any(s not in self.fs for s in src):
                return 20, 'Join: bad input'
            self.fs[out] = b''.join(self.fs[s] for s in src)
            return 0, ''
        if op == 'Delete':
            for p in w[1:]:
                if '#?' in p:
                    rx = re.compile(re.escape(p).replace(re.escape('#?'), '.*') + '$', re.I)
                    for k in [k for k in self.fs if rx.match(k)]:
                        del self.fs[k]
                else:
                    self.fs.pop(p, None)
            return 0, ''
        if op == 'Rename':
            a, b = w[1], w[3]
            if b in self.fs or a not in self.fs:
                return 20, 'Rename: object exists'
            self.fs[b] = self.fs.pop(a)
            return 0, ''
        if op.endswith('/FileSplit'):
            p, n = w[1], int(w[2])
            data = self.fs[p]
            k = 0
            for i in range(0, len(data), n):
                self.fs['%s.p%02d' % (p, k)] = data[i:i + n]
                k += 1
            return 0, 'FileSplit: %d parts\n%d\n' % (k, k)
        if op in ('Protect', 'MakeDir'):
            return 0, ''
        raise AssertionError('unexpected command: ' + cmd)


def blob(n, seed):
    r = random.Random(seed)
    return bytes(r.getrandbits(8) for _ in range(n))


fails = 0


def check(name, cond):
    global fails
    print(('ok   ' if cond else 'FAIL ') + name)
    if not cond:
        fails += 1


CASES = [('Work:GLTron/GLTron', n) for n in (0, 1, SEG, SEG + 1, 2 * SEG, 430748, 900000)]
CASES.append(('Work:GLTron/music/song_revenge_of_cats.it', 638032))
for T, n in CASES:
    a = FakeAmiga()
    a.fs[T] = b'old version'
    d = blob(n, n)
    g.put_file(a, T, d)
    left = sorted(k for k in a.fs if k != T)
    check('put %7d bytes: identical, writes <= 50 KB, no parts left %s'
          % (n, left if left else ''),
          a.fs.get(T) == d and a.max_write <= SEG and not left)
    check('put %7d bytes: command lines <= 200 chars (%d, Join inputs <= %d, %d Joins)'
          % (n, a.max_cmd, a.max_join_args, a.joins), a.max_cmd <= 200)

T = 'Work:GLTron/GLTron'
a = FakeAmiga(fail_join_at=2)
try:
    g.put_file(a, T, blob(900000, 1))
    check('a failing Join raises', False)
except RuntimeError as e:
    check('a failing Join raises (%s)' % e, True)
check('a failing Join leaves no parts behind %s' % sorted(a.fs), not a.fs)

for n in (100, SEG, SEG + 1, 921654):
    a = FakeAmiga()
    a.fs[g.DEST + '/x.out'] = d = blob(n, n + 7)
    got = g.get_file(a, g.DEST + '/x.out')
    left = sorted(k for k in a.fs if k not in (g.DEST + '/x.out', g.DEST + '/FileSplit'))
    check('get %6d bytes: identical, reads <= 50 KB, no parts left %s'
          % (n, left if left else ''), got == d and a.max_read <= SEG and not left)

a = FakeAmiga()
try:
    g.get_file(a, g.DEST + '/missing.out')
    check('get of a missing file raises', False)
except RuntimeError:
    check('get of a missing file raises', True)

src = os.path.join(ROOT, 'dist', 'GLTron')
a = FakeAmiga()
g.upload(a)
want = {}
for dp, dn, fn in os.walk(src):
    rel = os.path.relpath(dp, src)
    ad = g.DEST if rel == '.' else g.DEST + '/' + rel.replace(os.sep, '/')
    for f in fn:
        if not f.startswith('.') and not f.endswith('.uaem'):
            want[ad + '/' + f] = open(os.path.join(dp, f), 'rb').read()
check('upload of dist/GLTron: %d files identical, writes <= 50 KB (%d), lines <= 200 (%d)'
      % (len(want), a.max_write, a.max_cmd),
      a.fs == want and a.max_write <= SEG and a.max_cmd <= 200)

# drop(): what a run leaves is deleted once fetched, nothing else
a = FakeAmiga()
tag = 'h-fix-1920x1080-ultra'
made = [g.DEST + '/' + n for n in ('%s.out' % tag, '%s-lib.log' % tag, '%s.prof' % tag,
                                   'GLTronShot-110.bmp', 'run', 'done')]
for p in made:
    a.fs[p] = b'x'
a.fs[g.DEST + '/GLTron'] = b'program'
a.fs[g.DEST + '/GLTron.prefs'] = b'the user\'s settings'
for p in made[:4]:
    g.drop(a, p)
g.drop(a, g.DEST + '/run', g.DEST + '/done')
check('drop deletes the run\'s files only, lines <= 200 (%d), left: %s'
      % (a.max_cmd, sorted(a.fs)),
      sorted(a.fs) == [g.DEST + '/GLTron', g.DEST + '/GLTron.prefs'] and a.max_cmd <= 200)

# prefs_aside() + PREFS_BACK: the user's GLTron.prefs survives a run


def run_script(a, lines):
    """the run script's If EXISTS / EndIf, Delete and Rename, as Execute does"""
    skip = False
    for l in lines:
        w = l.split()
        if w[0] == 'If':
            skip = w[2] not in a.fs
        elif w[0] == 'EndIf':
            skip = False
        elif not skip:
            rc, out = a.exec_command(l)
            assert rc == 0, (l, out)


P = g.DEST + '/GLTron.prefs'
U = g.USER_PREFS
mine = b'settings.width = 1280\nsave_completed = 1\n'
for case, before in (('user prefs, finished run', {P: mine}),
                     ('no user prefs', {}),
                     ('prefs left aside by an unfinished run', {U: mine, P: b'a run\'s'})):
    a = FakeAmiga()
    a.fs.update(before)
    g.prefs_aside(a)
    a.fs[P] = b'settings.version = 0.70\n'          # the run's test prefs
    a.fs[P] = b'what GLTron saved at its end'      # GLTron saves on exit
    run_script(a, g.PREFS_BACK)
    want = {P: mine} if mine in before.values() else {}
    check('prefs: %s -> %s' % (case, sorted(a.fs)), a.fs == want)


class NoRename(FakeAmiga):
    def exec_command(self, cmd, timeout=None):
        if cmd.startswith('Rename'):
            return 20, 'Rename: disk write-protected'
        return FakeAmiga.exec_command(self, cmd, timeout)


a = NoRename()
a.fs[P] = mine
try:
    g.prefs_aside(a)
    check('prefs: a failing Rename stops the run', False)
except SystemExit as e:
    check('prefs: a failing Rename stops the run (%s)' % e, a.fs == {P: mine})

print('FAILURES: %d' % fails)
sys.exit(1 if fails else 0)
