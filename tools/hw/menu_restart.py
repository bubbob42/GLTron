"""menu_restart.py <tag> [item]: the user's crash path on a real Amiga --
GLTron started into its menu, then keys as a player presses them: Video >
Detail Options > Shadow Type and Return (the live screen restart from inside
a key's callback; Guru 80000003 in 0.7, the user 2026-11-13). Then more keys
(the input still read from the NEW window) and out through Quit.

  A4K_HOST   the machine (default the A4000D, 192.168.2.132)
  item       'sync' (Video > Screen > Display sync: a real restart),
             'shadow' (Shadow Type: since 0.9 the screen is kept) or
             'wide' (Video > Screen > 1280 x 720)
  GUPLOAD=0  skip copying dist/GLTron

The program's text goes to Work:GLTron/<tag>.out, the library's log to
<tag>-lib.log; both are fetched to build/hw/."""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gltron_run as g  # noqa: E402

DEST = g.DEST


def keys(a, names, pause=1.2):
    for k in names:
        a.input_key(k)
        time.sleep(pause)


def main():
    tag = sys.argv[1]
    item = sys.argv[2] if len(sys.argv) > 2 else 'sync'
    a = g.connect()
    rc, st = a.exec_command('Status FULL', timeout=20)
    busy = [l for l in st.splitlines() if 'GLTron' in l or 'GLQuake' in l or 'Doom' in l]
    if busy:
        raise SystemExit('NOT STARTED: a GL program runs already: %r' % busy)
    if os.environ.get('GUPLOAD', '1') != '0':
        g.upload(a)
    out = '%s/%s.out' % (DEST, tag)
    g.prefs_aside(a)
    lines = ['FailAt 1000', 'Stack 20000', 'CD %s' % DEST,
             'Delete >NIL: %s/GLTron.prefs' % DEST,
             'SetEnv RadeonGLLog %s/%s-lib.log' % (DEST, tag),
             'Version LIBS:minigl.library FULL >%s' % out,
             'GLTron -s >>%s' % out,
             'Echo "GLTron rc=$RC" >>%s' % out,
             'UnSetEnv RadeonGLLog'] + g.PREFS_BACK + [
             'Echo >%s/done done' % DEST]
    a.write_file(DEST + '/run', ('\n'.join(lines) + '\n').encode('latin-1'))
    a.exec_command('Delete >NIL: %s/done %s %s/%s-lib.log' % (DEST, out, DEST, tag), timeout=20)
    g.quit_blankers(a)
    a.exec_command('Run >NIL: Execute %s/run' % DEST, timeout=30)
    print('started; waiting for the menu')
    time.sleep(30)
    if item == 'sync':
        # Root: Game, Video* ; Video: Artpack, Details, Screen* ; Screen: Up wraps to Display sync
        path = ['down', 'return', 'down', 'down', 'return', 'up', 'return']
        back = ['escape', 'escape']
    elif item == 'wide':
        # Root: Game, Video* ; Video: Artpack, Details, Screen* ; Screen: 4:3 x7, then 1280 x 720 = 10th
        path = ['down', 'return', 'down', 'down', 'return'] + ['down'] * 9 + ['return']
        back = ['escape', 'escape']
    else:
        # Root: Game, Video* ; Video: Artpack, Details* ; Details: ShadowStyle = 7th
        path = ['down', 'return', 'down', 'return'] + ['down'] * 6 + ['return']
        back = ['escape', 'escape']
    print('keys:', ' '.join(path))
    keys(a, path)
    print('the restart: waiting 15 s')
    time.sleep(15)
    print('more keys, then back to the root menu and Quit')
    # each parent starts on its first item; the root menu wraps round: Up = Quit
    keys(a, ['down', 'up'] + back + ['up', 'return'])
    t0 = time.time()
    done = False
    while time.time() - t0 < 60:
        try:
            a.read_file(DEST + '/done')
            done = True
            break
        except Exception:
            time.sleep(3)
    if not done:
        # the menu did not reach Quit: CTRL-C (GLTron's PollEvents saves and exits)
        rc, cli = a.exec_command('Status COMMAND=GLTron', timeout=20)
        cli = cli.strip()
        print('Quit not reached; Status COMMAND=GLTron ->', repr(cli))
        if cli.isdigit():
            a.exec_command('Break %s C' % cli, timeout=20)
            time.sleep(8)
            try:
                a.read_file(DEST + '/done')
                done = True
            except Exception:
                pass
    print('done' if done else 'NOT DONE (GLTron still running, or the machine is down)')
    for name in ('%s.out' % tag, '%s-lib.log' % tag):
        try:
            data = g.get_file(a, '%s/%s' % (DEST, name))
            open(os.path.join(g.OUT, name), 'wb').write(data)
            print('=== ' + name)
            print(data.decode('latin-1', 'replace').replace('\r', '\n')[-2500:])
            if done:
                g.drop(a, '%s/%s' % (DEST, name))
        except Exception as err:
            print('could not read %s: %s' % (name, err))
    if done:
        g.drop(a, DEST + '/run', DEST + '/done')
    g.prefs_note(a)


if __name__ == '__main__':
    main()
