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

Files go to Work:GLTron only. Before a run: Blanker/DPMSManager are sent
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


def fetch_big(a, path):
    """A file of the Amiga's, in 64 KB parts with pauses: one long read_file
    killed the A4000D's network three times on 2026-11-11 (USB Ethernet,
    machine up). FileSplit cuts it on the Amiga; the parts are deleted."""
    tool = os.path.join(ROOT, 'dist', 'Test', 'FileSplit')
    a.write_file(DEST + '/FileSplit', open(tool, 'rb').read())
    a.exec_command('Protect %s/FileSplit +rwed' % DEST, timeout=20)
    rc, out = a.exec_command('%s/FileSplit "%s" 65536' % (DEST, path), timeout=60)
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
            a.write_file(adir + '/' + f, data)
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
        a.write_file(DEST + '/Libs/minigl.library', open(os.environ['GLIB'], 'rb').read())
        libs_q = libs_dirs(a)
        lines.append('Assign LIBS: "%s/Libs" %s' % (DEST, libs_q))
    lines += ['SetEnv RadeonGLLog %s/%s-lib.log' % (DEST, tag),
              'Version LIBS:minigl.library FULL >%s/%s.out' % (DEST, tag)]
    # GLOD=n: GLTron's own Detail Options > Cycle Detail for the run (0 ultra-high,
    # 1 high = default, 2 low, 3 ugly) through a minimal GLTron.prefs, removed after
    # GEXP=n: Detail Options > Explosion Detail (0 full, 1 medium, 2 low), the same way
    # GPREFS="a = 1;b = 2": raw settings lines for the run (e.g. settings.fxVolume = 0)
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
    if shot:
        lines.append('SetEnv GLTronShot %s' % shot)
        a.exec_command('Delete >NIL: %s/GLTronShot-#?.bmp' % DEST, timeout=20)
    exe = os.environ.get('GEXE', 'GLTron')     # GEXE=GLTronCheck: the glcheck build
    lines += ['%s -T %s%s >>%s/%s.out' % (exe, sound, args, DEST, tag),
              'Echo "GLTron rc=$RC" >>%s/%s.out' % (DEST, tag),
              'UnSetEnv RadeonGLLog',
              'UnSetEnv GLTronShot',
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
    if os.environ.get('GLOD') or os.environ.get('GEXP') or os.environ.get('GPREFS'):
        lines.append('Delete >NIL: %s/GLTron.prefs' % DEST)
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
        except Exception as e:
            print('no profile', e)
    for f in ('%s.out' % tag, '%s-lib.log' % tag):
        try:
            data = a.read_file(DEST + '/' + f)
            open(os.path.join(OUT, f), 'wb').write(data)
            print('===', f)
            print(data.decode('latin-1').replace('\r', '\n'))
        except Exception as e:
            print('no', f, e)
    if shot and done:
        name = 'GLTronShot-%s.bmp' % shot
        try:
            time.sleep(3)
            data = fetch_big(connect_slow(), DEST + '/' + name)
            path = os.path.join(OUT, '%s-%s' % (tag, name))
            open(path, 'wb').write(data)
            print('shot', path)
        except Exception as e:
            print('no shot', e)


if __name__ == '__main__':
    main()
