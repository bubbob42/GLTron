"""gltron_run.py <tag> [args...]: GLTron's timedemo (-T) on a real Amiga
through AmiAgent, with the minigl.library its LIBS: has.

  A4K_HOST   the machine (default the A4000D, 192.168.2.132; the PiStorm
             CM4 is 192.168.2.69, DHCP)
  GSHOT=N    GLTron writes frame N to Work:GLTron/GLTronShot-N.bmp (its own
             read-back; no AmiAgent screenshot while GL draws -- those
             coincided with hangs on the A4000D)
  GSOUND=1   with sound (default -s: none)
  GPREFS=".." raw settings lines for the run, ';'-separated (settings.fxVolume = 0)
  GEXP=n     Explosion Detail for the run (0 full, 1 medium, 2 low)
  GLOD=n     Cycle Detail for the run (0 ultra-high, 1 high = default, 2 low, 3 ugly)
  GTUNE=xyz  GLTronTune letters (amiga/include/gl_compat.h): E T L
  GSYNC=n    GLTronSync for the run: display sync 0 off, 1 vertical sync,
             2 three buffers panning, 3 three buffers ChangeScreenBuffer
             (-T runs with 0 otherwise; amiga/video_amiga.c)
  GAT="N lua" GLTronAt for the run: the Lua line (a menu item's store, e.g.
             Menu.ShadowStyle.store(1): a live screen restart) after frame N
  GATCOUNT=k GLTronAtCount: how often (each restart starts the time demo again)
  GENV="A=1;B=x" further variables for the run (e.g. RadeonGLCheck=1); each
             one's value before the run is put back after it (deleted only if
             it did not exist), then checked with GetEnv -- on 3.2 ENV: is a
             link onto ENVARC:, so an UnSetEnv of a user's variable deletes
             their saved setting (2026-11-13: it turned RadeonGL's checker on)
  GLIMIT=s   how long to wait for the end (default 600)
  GEXE=name  the program in Work:GLTron (default GLTron; GLTronCheck = gmake glcheck)
  GPROF=1    a PC profile of the timedemo (GLTronProfile) -> build/hw/<tag>.prof;
             read it with ../RadeonGL/tools/profile.py
  GLIB=path  a minigl.library to put FIRST in LIBS: for the run (else the
             installed one); LIBS: is put back as it was afterwards
  GUPLOAD=0  skip copying dist/GLTron (already there)

Files go to Work:GLTron only, every transfer in parts of at most 50 KB
(put_file joins them on the Amiga, FileSplit cuts big reads). Before a run: Blanker/DPMSManager are sent
CTRL-C (RadeonGL's CxBreak, Work:RadeonGL/CxBreak on the A4000D) and the
run refuses to start while a blank screen is up. The program's text goes to
Work:GLTron/<tag>.out, the library's log (RadeonGL) to <tag>-lib.log; both
are fetched to build/hw/.

Uses RadeonGL's AmiAgent helper (docs/hw/a4000d/a4k.py; the token comes
from ~/.claude.json and is never printed).
"""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, '..', 'RadeonGL', 'docs', 'hw', 'a4000d'))
from a4k import connect, libs_dirs, token  # noqa: E402
import amiga  # noqa: E402  (a4k put its folder on the path)


def connect_slow():
    """For big reads (a 640 x 480 BMP is 900 KB, ~16 s at the measured
    55 KB/s): a 30 s timeout broke one on the A4000D (2026-11-11)."""
    return amiga.Amiga(os.environ.get('A4K_HOST', '192.168.2.132'), 7846, token=token(),
                       timeout=180.0)

DEST = 'Work:GLTron'
OUT = os.path.join(ROOT, 'build', 'hw')

# Every AmiAgent transfer goes in parts of at most 50 KB, with a short pause
# between them (the user's rule for all machines, 2026-11-20): single large
# writes took Hamiller (the Radeon A4000D) and the PiStorm off the network on
# 2026-11-19/20, and long reads had killed AmiAgent before.
SEG = 51200
PAUSE = 0.5
LINE = 200      # the longest Join/Delete line put_file builds (AmigaDOS lines are short)


def quoted(names):
    return ' '.join('"%s"' % s for s in names)


def take(names, k, head, tail):
    """the end j of names[k:j], as many as fit in one line head + names + tail
    (at least one)"""
    j = k + 1
    while j < len(names) and len(head + quoted(names[k:j + 1]) + tail) <= LINE:
        j += 1
    return j


def amiga_size(a, path):
    """the size of a file on the Amiga, -1 when it is not there"""
    rc, out = a.exec_command('List "%s" LFORMAT %%l' % path, timeout=20)
    try:
        return int(out.strip()) if rc == 0 else -1
    except ValueError:
        return -1


def put_file(a, path, data):
    """data at path on the Amiga, in parts of at most SEG bytes: path.u00,
    .u01, ... are written next to it, joined on the Amiga onto what is joined
    so far, as many per Join as fit in LINE (Join takes no pattern), then
    deleted; the joined size is checked"""
    if len(data) <= SEG:
        a.write_file(path, data)
        time.sleep(PAUSE)
        return
    parts = []
    acc = None
    try:
        for i in range(0, len(data), SEG):
            part = '%s.u%02d' % (path, len(parts))
            a.write_file(part, data[i:i + SEG])
            parts.append(part)
            time.sleep(PAUSE)
        k = 0
        while k < len(parts):
            out = '%s.j%d' % (path, 1 if acc and acc.endswith('.j0') else 0)
            head = 'Join ' + ('"%s" ' % acc if acc else '')
            tail = ' AS "%s"' % out
            j = take(parts, k, head, tail)
            rc, o = a.exec_command(head + quoted(parts[k:j]) + tail, timeout=60)
            if rc != 0:
                raise RuntimeError('Join for %s failed (rc %d): %s' % (path, rc, o.strip()))
            if acc:
                a.exec_command('Delete >NIL: "%s"' % acc, timeout=20)
            acc = out
            k = j
        a.exec_command('Delete >NIL: "%s"' % path, timeout=20)
        rc, o = a.exec_command('Rename "%s" AS "%s"' % (acc, path), timeout=20)
        if rc != 0:
            raise RuntimeError('Rename to %s failed (rc %d): %s' % (path, rc, o.strip()))
        acc = None
    finally:
        left = parts + ([acc] if acc else [])
        k = 0
        while k < len(left):
            j = take(left, k, 'Delete >NIL: ', '')
            a.exec_command('Delete >NIL: ' + quoted(left[k:j]), timeout=30)
            k = j
    n = amiga_size(a, path)
    if n != len(data):
        raise RuntimeError('%s is %d bytes on the Amiga, sent %d' % (path, n, len(data)))


def get_file(a, path):
    """a file of the Amiga's: read at once up to SEG bytes, else fetch_big"""
    n = amiga_size(a, path)
    if n < 0:
        raise RuntimeError('%s is not there' % path)
    if n <= SEG:
        return a.read_file(path)
    return fetch_big(a, path)


def drop(a, *paths):
    """Delete what a run left on the Amiga once it is fetched: thousands of
    files left over in one drawer made Workbench run out of chip memory
    (MiniGL, 2026-11-25). A failed delete is only reported."""
    names = ' '.join('"%s"' % p for p in paths)
    try:
        rc, out = a.exec_command('Delete >NIL: %s QUIET' % names, timeout=30)
        if rc != 0:
            print('could not delete %s (rc %d) %s' % (names, rc, out.strip()))
    except Exception as e:
        print('could not delete %s: %s' % (names, e))


# A run sets or deletes Work:GLTron/GLTron.prefs, and GLTron saves its own at
# the end; the PiStorm's holds the user's settings (2026-11-22). So the
# user's goes aside for the run, renamed on the Amiga (nothing is sent), and
# the run's script puts it back as its last step (PREFS_BACK).
USER_PREFS = DEST + '/GLTron.prefs-user'
PREFS_BACK = ['Delete >NIL: %s/GLTron.prefs' % DEST,
              'If EXISTS %s' % USER_PREFS,
              '  Rename %s AS %s/GLTron.prefs' % (USER_PREFS, DEST),
              'EndIf']


def prefs_aside(a):
    """The user's GLTron.prefs aside as GLTron.prefs-user before a run. One
    already there is the user's, left by a run that did not finish: then the
    GLTron.prefs beside it is a run's and may go."""
    if amiga_size(a, USER_PREFS) >= 0:
        print('the user\'s GLTron.prefs is still aside from an unfinished run: %s' % USER_PREFS)
        return
    if amiga_size(a, DEST + '/GLTron.prefs') < 0:
        return
    rc, out = a.exec_command('Rename "%s/GLTron.prefs" AS "%s"' % (DEST, USER_PREFS), timeout=20)
    if rc != 0 or amiga_size(a, USER_PREFS) < 0:
        raise SystemExit('NOT STARTED: the user\'s GLTron.prefs could not go aside (rc %d): %s'
                         % (rc, out.strip()))
    print('the user\'s GLTron.prefs is aside as %s until the run ends' % USER_PREFS)


def prefs_note(a):
    """after a run: say so when the user's GLTron.prefs did not come back"""
    if amiga_size(a, USER_PREFS) >= 0:
        print('** the user\'s GLTron.prefs is NOT back yet: it is %s (the run did not '
              'finish; the next run\'s end puts it back) **' % USER_PREFS)


def fetch_big(a, path):
    """A file of the Amiga's, in SEG-byte parts with pauses: one long
    read_file killed the A4000D's network three times on 2026-11-11 (USB
    Ethernet, machine up). FileSplit cuts it on the Amiga; the parts are
    deleted."""
    tool = os.path.join(ROOT, 'dist', 'Test', 'FileSplit')
    put_file(a, DEST + '/FileSplit', open(tool, 'rb').read())
    a.exec_command('Protect %s/FileSplit +rwed' % DEST, timeout=20)
    rc, out = a.exec_command('%s/FileSplit "%s" %d' % (DEST, path, SEG), timeout=60)
    if rc != 0:
        raise RuntimeError('FileSplit: %s' % out.strip())
    n = int(out.strip().splitlines()[-1])
    data = b''
    for i in range(n):
        data += a.read_file('%s.p%02d' % (path, i))
        time.sleep(2)
    a.exec_command('Delete >NIL: "%s.p#?"' % path, timeout=30)
    return data


def upload(a):
    src = os.path.join(ROOT, 'dist', 'GLTron')
    a.exec_command('MakeDir >NIL: %s' % DEST, timeout=20)
    n = 0
    for dirpath, dirnames, filenames in os.walk(src):
        rel = os.path.relpath(dirpath, src)
        adir = DEST if rel == '.' else DEST + '/' + rel.replace(os.sep, '/')
        if rel != '.':
            a.exec_command('MakeDir >NIL: "%s"' % adir, timeout=20)
        for f in sorted(filenames):
            if f.startswith('.') or f.endswith('.uaem'):
                continue
            data = open(os.path.join(dirpath, f), 'rb').read()
            put_file(a, adir + '/' + f, data)
            n += len(data)
    a.exec_command('Protect %s/#? +rwed' % DEST, timeout=20)
    print('uploaded %d KB' % (n // 1024))


def quit_blankers(a):
    """Blanker, DPMSManager and (on the PiStorm) NewMode, which holds a new
    screen's OpenScreen -- MiniGL's GLSmoke 'hung' on that, 2026-11-11."""
    host = os.environ.get('A4K_HOST', '192.168.2.132')
    if host == '192.168.2.132':
        cmd = 'Work:RadeonGL/CxBreak'
    else:
        cmd = 'Work:Testing/C/CxBreak NewMode Blanker DPMSManager'
    cx = a.exec_command(cmd, timeout=30)[1]
    print('CxBreak:', ' | '.join(l.strip() for l in cx.splitlines() if l.strip()))
    if 'STILL RUNNING' in cx:
        a.input_move_rel(5, 0)
        time.sleep(0.5)
        a.input_move_rel(-5, 0)
        time.sleep(1.5)
        cx = a.exec_command(cmd, timeout=30)[1]
    titles = [s['title'] for s in a.screens()]
    if 'STILL RUNNING' in cx or any('dpms' in t.lower() or 'blank' in t.lower() for t in titles):
        raise SystemExit('NOT STARTED: a blanker is still running or its screen is up %r' % titles)


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    tag = sys.argv[1]
    args = ' '.join(sys.argv[2:])
    os.makedirs(OUT, exist_ok=True)
    a = connect()

    rc, st = a.exec_command('Status FULL', timeout=20)
    busy = [l for l in st.splitlines() if 'GLTron' in l or 'GLQuake' in l or 'GLBench' in l
            or 'GLSmoke' in l]
    if busy:
        raise SystemExit('NOT STARTED: a GL program runs already: %r' % busy)

    if os.environ.get('GUPLOAD', '1') != '0':
        upload(a)

    shot = os.environ.get('GSHOT', '')
    sound = '' if os.environ.get('GSOUND') else '-s '
    lines = ['FailAt 1000', 'Stack 20000', 'Avail >NIL: FLUSH', 'CD %s' % DEST]
    libs_q = None
    if os.environ.get('GLIB'):
        a.exec_command('MakeDir >NIL: %s/Libs' % DEST, timeout=20)
        put_file(a, DEST + '/Libs/minigl.library', open(os.environ['GLIB'], 'rb').read())
        libs_q = libs_dirs(a)
        lines.append('Assign LIBS: "%s/Libs" %s' % (DEST, libs_q))
    lines += ['SetEnv RadeonGLLog %s/%s-lib.log' % (DEST, tag),
              'Version LIBS:minigl.library FULL >%s/%s.out' % (DEST, tag)]
    # GLOD=n: GLTron's own Detail Options > Cycle Detail for the run (0 ultra-high,
    # 1 high = default, 2 low, 3 ugly) through a minimal GLTron.prefs, removed after
    # GEXP=n: Detail Options > Explosion Detail (0 full, 1 medium, 2 low), the same way
    # GPREFS="a = 1;b = 2": raw settings lines for the run (e.g. settings.fxVolume = 0)
    prefs_aside(a)
    if os.environ.get('GLOD') or os.environ.get('GEXP') or os.environ.get('GPREFS'):
        prefs = 'settings.version = 0.70\n'
        for l in os.environ.get('GPREFS', '').split(';'):
            if l.strip():
                prefs += l.strip() + '\n'
        if os.environ.get('GLOD'):
            prefs += 'settings.lod = %s\n' % os.environ['GLOD']
        if os.environ.get('GEXP'):
            prefs += 'settings.explosion_detail = %s\n' % os.environ['GEXP']
        a.write_file(DEST + '/GLTron.prefs', (prefs + 'save_completed = 1\n').encode())
    else:
        a.exec_command('Delete >NIL: %s/GLTron.prefs' % DEST, timeout=20)
    if os.environ.get('GTUNE'):
        lines.append('SetEnv GLTronTune %s' % os.environ['GTUNE'])
    if os.environ.get('GSYNC'):
        lines.append('SetEnv GLTronSync %s' % os.environ['GSYNC'])
    genv = [(k.strip(), v.strip()) for k, v in
            (e.split('=', 1) for e in os.environ.get('GENV', '').split(';') if '=' in e)]
    genv_old = {}
    for k, v in genv:
        rc_old, old = a.exec_command('GetEnv %s' % k, timeout=20)
        genv_old[k] = old.strip() if rc_old == 0 else None
        lines.append('SetEnv %s %s' % (k, v))
    if os.environ.get('GAT'):
        lines.append('SetEnv GLTronAt "%s"' % os.environ['GAT'])
        lines.append('SetEnv GLTronAtCount %s' % os.environ.get('GATCOUNT', '1'))
    prof = os.environ.get('GPROF')
    if prof:
        lines.append('SetEnv GLTronProfile %s/%s.prof' % (DEST, tag))
        if os.environ.get('GPROFLONGS'):
            lines.append('SetEnv GLTronProfileLongs %s' % os.environ['GPROFLONGS'])
    # GSUM=1: frame GSHOT's checksum in the .out instead of a BMP (nothing
    # big to fetch: Hamiller's network dropped twice reading a shot, 2026-11-28)
    shotsum = os.environ.get('GSUM', '') != ''
    if shot and shotsum:
        lines.append('SetEnv GLTronShotSum 1')
    if shot:
        lines.append('SetEnv GLTronShot %s' % shot)
        a.exec_command('Delete >NIL: %s/GLTronShot-#?.bmp' % DEST, timeout=20)
    # GLOADSHOT=N: the Nth loading-screen frame (GLTronLoadShot, video_amiga.c)
    loadshot = os.environ.get('GLOADSHOT', '')
    if loadshot:
        lines.append('SetEnv GLTronLoadShot %s' % loadshot)
        a.exec_command('Delete >NIL: %s/GLTronLoadShot-#?.bmp' % DEST, timeout=20)
    exe = os.environ.get('GEXE', 'GLTron')     # GEXE=GLTronCheck: the glcheck build
    lines += ['%s -T %s%s >>%s/%s.out' % (exe, sound, args, DEST, tag),
              'Echo "GLTron rc=$RC" >>%s/%s.out' % (DEST, tag),
              'UnSetEnv RadeonGLLog',
              'UnSetEnv GLTronShot',
              'UnSetEnv GLTronLoadShot',
              'UnSetEnv GLTronShotSum',
              'UnSetEnv GLTronProfile',
              'UnSetEnv GLTronProfileLongs',
              'UnSetEnv GLTronTune',
              'UnSetEnv GLTronSync',
              'UnSetEnv GLTronAt',
              'UnSetEnv GLTronAtCount']
    for k, v in genv:
        if genv_old[k] is None:
            lines.append('UnSetEnv %s' % k)
        else:
            lines.append('SetEnv %s "%s"' % (k, genv_old[k]))
    if libs_q is not None:
        lines += ['Assign LIBS: %s' % libs_q, 'Avail >NIL: FLUSH']
    lines += PREFS_BACK
    lines.append('Echo >%s/done done' % DEST)
    a.write_file(DEST + '/run', ('\n'.join(lines) + '\n').encode('latin-1'))
    a.exec_command('Delete >NIL: %s/done %s/%s.out %s/%s-lib.log' % (DEST, DEST, tag, DEST, tag),
                   timeout=20)

    quit_blankers(a)
    a.exec_command('Run >NIL: Execute %s/run' % DEST, timeout=30)
    t0 = time.time()
    limit = float(os.environ.get('GLIMIT', '600'))
    done = False
    while time.time() - t0 < limit:
        try:
            a.read_file(DEST + '/done')
            done = True
            break
        except Exception:
            time.sleep(3)
    print('done' if done else 'NOT DONE after %.0f s' % limit, '%.0f s' % (time.time() - t0))
    for k, v in genv:
        rc_now, now = a.exec_command('GetEnv %s' % k, timeout=20)
        now = now.strip() if rc_now == 0 else None
        print('variable %s: before %r, after %r%s' % (k, genv_old[k], now,
              '' if now == genv_old[k] else '  ** NOT PUT BACK **'))
    if prof and done:
        try:
            data = fetch_big(a, '%s/%s.prof' % (DEST, tag))
            open(os.path.join(OUT, tag + '.prof'), 'wb').write(data)
            print('profile', os.path.join(OUT, tag + '.prof'), len(data))
            drop(a, '%s/%s.prof' % (DEST, tag))
        except Exception as e:
            print('no profile', e)
    # each file is deleted on the Amiga once it is saved here; a run that did
    # not finish keeps everything (GLTron may still be writing)
    for f in ('%s.out' % tag, '%s-lib.log' % tag):
        try:
            data = get_file(a, DEST + '/' + f)
            open(os.path.join(OUT, f), 'wb').write(data)
            print('===', f)
            print(data.decode('latin-1').replace('\r', '\n'))
            if done:
                drop(a, DEST + '/' + f)
        except Exception as e:
            print('no', f, e)
    if shot and done and not shotsum:
        name = 'GLTronShot-%s.bmp' % shot
        try:
            time.sleep(3)
            data = fetch_big(connect_slow(), DEST + '/' + name)
            path = os.path.join(OUT, '%s-%s' % (tag, name))
            open(path, 'wb').write(data)
            print('shot', path)
            drop(a, DEST + '/' + name)
        except Exception as e:
            print('no shot', e)
    if loadshot and done:
        name = 'GLTronLoadShot-%s.bmp' % loadshot
        try:
            time.sleep(3)
            data = fetch_big(connect_slow(), DEST + '/' + name)
            path = os.path.join(OUT, '%s-%s' % (tag, name))
            open(path, 'wb').write(data)
            print('loading shot', path)
            drop(a, DEST + '/' + name)
        except Exception as e:
            print('no loading shot', e)
    if done:
        drop(a, DEST + '/run', DEST + '/done')
    prefs_note(a)


if __name__ == '__main__':
    main()
