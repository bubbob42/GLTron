"""drawer_check.py: GLTron's release drawer (before installation) and the
drawer as the Installer leaves it (after) on a real Amiga's Workbench, in
RAM:GLT only -- the form of GLQuake for R200's tools/drawer_check.py. Uses
RadeonGL's docs/hw/a4000d/a4k.py (AmiAgent); host from A4K_HOST (the
A4000T: arkon.fritz.box). Stage first: tools/make_release.sh --stage.
  drawer_check.py put    copy both drawers to RAM:GLT (the data drawers
                         left out: they have no icons)
  drawer_check.py open   open both drawer windows (ARexx WORKBENCH)
  drawer_check.py close  close them
  drawer_check.py clean  close them, delete RAM:GLT"""
import os
import sys

HERE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
R = os.path.join(os.path.dirname(HERE), 'RadeonGL')
sys.path.insert(0, os.path.join(R, 'docs', 'hw', 'a4000d'))
from a4k import connect   # noqa: E402
from gltron_run import put_file   # noqa: E402  (50 KB parts, joined on the Amiga)

S = os.path.join(HERE, 'dist', 'Release')
D = 'RAM:GLT'
WINS = [D + '/GLTron', D + '/Installed']


def put(a):
    a.exec_command('MakeDir >NIL: %s %s/GLTron %s/GLTron/Files %s/GLTron/Icons %s/GLTron/Source '
                   '%s/Installed %s/Installed/data' % ((D,) * 7), timeout=20)

    def rd(p):
        return open(p, 'rb').read()
    put_file(a, D + '/GLTron.info', rd(os.path.join(S, 'GLTron.info')))
    for f in ('Install', 'Install.info', 'GLTron.guide', 'GLTron.guide.info', 'COPYING', 'COPYING.info'):
        put_file(a, '%s/GLTron/%s' % (D, f), rd(os.path.join(S, 'GLTron', f)))
    put_file(a, D + '/Installed.info', rd(os.path.join(S, 'GLTron', 'Icons', 'GLTronDrawer.info')))
    for f in ('GLTron', 'GLTron.info'):
        put_file(a, '%s/Installed/%s' % (D, f), rd(os.path.join(S, 'GLTron', 'Files', f)))
    for f in ('GLTron.guide', 'GLTron.guide.info'):
        put_file(a, '%s/Installed/%s' % (D, f), rd(os.path.join(S, 'GLTron', f)))
    a.exec_command('Protect %s/Installed/GLTron +rwed' % D, timeout=20)
    print('put: RAM:GLT/GLTron (before) and RAM:GLT/Installed (after; its data drawer without an icon)')


def wb(a, cmds):
    src = "/* drawer_check */\naddress WORKBENCH\n" + "\n".join(cmds) + "\nreturn 0"
    a.write_file('RAM:glt.rexx', src.encode('latin-1'))
    print(a.exec_command('SYS:Rexxc/RX RAM:glt.rexx', timeout=30))
    a.exec_command('Delete >NIL: RAM:glt.rexx', timeout=20)


if __name__ == '__main__':
    a = connect()
    op = sys.argv[1] if len(sys.argv) > 1 else 'put'
    if op == 'put':
        put(a)
    elif op == 'open':
        wb(a, ["'WINDOW \"%s\" OPEN'" % w for w in WINS])
    elif op in ('close', 'clean'):
        wb(a, ["'WINDOW \"%s\" CLOSE'" % w for w in WINS])
        if op == 'clean':
            a.exec_command('Delete >NIL: %s %s.info ALL QUIET' % (D, D), timeout=30)
            print('cleaned')
