#!/bin/sh
# make_release.sh -- GLTron for AmigaOS's binary release: release/GLTron.lha
# (one drawer GLTron with the Installer, the manual, COPYING, Files/ -- the
# program, its icon and the game's data -- Icons/ and the complete source,
# GPL) and its Aminet readme, release/GLTron.readme. The form of GLQuake for
# R200's tools/make_release.sh (RadeonGL-GLQuake).
#
#   tools/make_release.sh           the archive (the work tree must be committed:
#                                    the Source drawer is git archive HEAD)
#   tools/make_release.sh --stage   only stages the drawer as dist/Release/GLTron
#                                    (DEV:Release/GLTron in FS-UAE) for the
#                                    Installer test, from the work tree as it is
#   tools/make_release.sh --test-archive   the whole archive from an uncommitted
#                                    tree, as build/release/GLTron-test.lha
#                                    (its Source drawer = HEAD), tested again
#                                    with Amiga LhA
#
# Layout (2026-11-13; the grid of GLQuake's release, which the user had
# aligned: "a bit more spacing between icons and between icons and window
# frame than required"): columns centred on x 72, 184, 316, images bottom-
# aligned on y 68 (the size Workbench 3.2 shows: the GlowIcon's), so the
# labels share one line.
#   release drawer GLTron:    Install        GLTron.guide   COPYING
#   installed drawer GLTron:  GLTron         GLTron.guide
# GLTron.guide's icon is the same file in both, in the same column.
# Windows: inner 408 (three columns) or 252 (two) x 108, plus the borders
# (left 4, right with scroller 18, title 17, bottom with scroller 14); both
# fit a 640 x 256 PAL screen; "show only icons" (the drawers Files, Icons and
# Source have none).
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
cd "$HERE"
VER=$(sed -n 's/^#define GLTRON_AMIGA_VERSION *"\(.*\)"/\1/p' amiga/include/gltron_version.h)
test -n "$VER" || { echo "make_release: no GLTRON_AMIGA_VERSION"; exit 1; }
STAGEONLY=0
TESTARC=0
[ "$1" = "--stage" ] && STAGEONLY=1
[ "$1" = "--test-archive" ] && TESTARC=1
if [ $STAGEONLY = 0 ] && [ $TESTARC = 0 ]; then
	# the Source drawer is the committed tree (git archive), so commit first
	test -z "$(git status --porcelain -- . ':!release')" || { echo "make_release: commit first"; exit 1; }
fi

gmake all >/dev/null
python3 -I tools/check_installer.py package/Install

STAGE=$HERE/build/release
D=$STAGE/GLTron
F=$D/Files                              # no icon: out of sight, the Installer's source
rm -rf "$STAGE"
mkdir -p "$F" "$D/Icons" "$D/Source"
cp dist/GLTron/GLTron "$F/"
cp -R dist/GLTron/data dist/GLTron/art dist/GLTron/scripts dist/GLTron/music "$F/"
cp icons/GLTron.info "$F/GLTron.info"
cp package/Install "$D/Install"
cp icons/Install.info "$D/Install.info"
cp guide/GLTron.guide "$D/GLTron.guide"
cp icons/guide.info "$D/GLTron.guide.info"
cp COPYING "$D/COPYING"
cp icons/text.info "$D/COPYING.info"
cp icons/GLTronDrawer.info "$D/Icons/GLTronDrawer.info"   # the installed drawer's
cp icons/GLTronDrawer.info "$STAGE/GLTron.info"            # the release drawer's
git archive HEAD | tar -x -C "$D/Source"
rm -rf "$D/Source/release"              # no archive inside the archive

# Amiga LhA records the HOST file's mode as the member's protection bits:
# everything readable, writable and deletable, the program executable
find "$STAGE" -type d -exec chmod 755 {} +
find "$STAGE" -type f -exec chmod 644 {} +
chmod 755 "$F/GLTron"

P="python3 -I tools/set_icon_pos.py"
$P "$D/Install.info"        --center-x  72 23     # glow 45 x 45
$P "$D/GLTron.guide.info"   --center-x 184 26     # glow 38 x 42
$P "$D/COPYING.info"        --center-x 316 26     # glow 38 x 42
$P "$F/GLTron.info"         --center-x  72 39     # glow 46 x 29 (Mason's)
$P "$STAGE/GLTron.info"     --no-pos --window  80 40 430 142 --show-icons
$P "$D/Icons/GLTronDrawer.info" --no-pos --window 120 70 274 142 --show-icons

if [ $STAGEONLY = 1 ]; then
	rm -rf dist/Release/GLTron dist/Release/GLTron.info
	mkdir -p dist/Release
	cp -R "$D" "$STAGE/GLTron.info" dist/Release/
	echo "make_release: staged as dist/Release/GLTron (DEV:Release/GLTron), GLTron $VER"
	exit 0
fi

# Amiga LhA under vamos runs out of locks over some hundred files ("no more
# lock slots! max=1024"): pack in parts, join with tools/join_lha.py
cat > "$HERE/build/release.vamosrc" <<EOF
[volumes]
proj=$HERE
tmp=/tmp

[assigns]
t=tmp:
EOF
PARTS=$STAGE/parts
mkdir -p "$PARTS/pkg/GLTron"
cp "$STAGE/GLTron.info" "$PARTS/pkg/"
for e in "$D"/* "$D"/.[!.]*; do
	[ -e "$e" ] || continue
	[ "$(basename "$e")" = Source ] || cp -Rp "$e" "$PARTS/pkg/GLTron/"
done
n=0; k=0
for f in "$D"/Source/* "$D"/Source/.[!.]*; do
	[ -f "$f" ] || continue
	[ $n = 0 ] && { k=$((k+1)); mkdir -p "$PARTS/top$k/GLTron/Source"; }
	cp -p "$f" "$PARTS/top$k/GLTron/Source/"
	n=$(( (n+1) % 100 ))
done
for d in "$D"/Source/*/; do
	d=$(basename "$d")
	mkdir -p "$PARTS/src-$d/GLTron/Source"
	cp -Rp "$D/Source/$d" "$PARTS/src-$d/GLTron/Source/"
done
for r in $(ls "$PARTS"); do
	(cd "$PARTS/$r" && "$HOME/Developer/AmigaTools/venv-amitools/bin/vamos" -c "$HERE/build/release.vamosrc" -q -H disable -C 68020 -m 131072 -- \
		"$HOME/Developer/AmigaTools/Lha_40/Lha" -r a "proj:build/release/parts/$r.lha" "#?" >/dev/null)
done
python3 -I tools/join_lha.py "$STAGE/GLTron.lha" $(ls "$PARTS"/*.lha)
python3 -I tools/check_lha_bits.py "$STAGE/GLTron.lha" $(find "$D" "$STAGE/GLTron.info" -type f | wc -l)
# tested again with the Amiga's LhA (every member's CRC; unpacking under
# vamos trips over its lock manager when LhA enters the drawers it makes):
# as many members tested as files were staged
NFILES=$(find "$D" "$STAGE/GLTron.info" -type f | wc -l | tr -d ' ')
NTEST=$(cd "$STAGE" && "$HOME/Developer/AmigaTools/venv-amitools/bin/vamos" -c "$HERE/build/release.vamosrc" -q -H disable -C 68020 -m 131072 -- \
	"$HOME/Developer/AmigaTools/Lha_40/Lha" t "proj:build/release/GLTron.lha" | sed -n 's/^\([0-9]*\) objects successfully tested.*/\1/p')
[ "$NTEST" = "$NFILES" ] && echo "make_release: Amiga LhA tested $NTEST members, all staged files" \
	|| { echo "make_release: LhA tested ${NTEST:-none} of $NFILES"; exit 1; }
if [ $TESTARC = 1 ]; then
	mv "$STAGE/GLTron.lha" "$STAGE/GLTron-test.lha"
	echo "make_release: build/release/GLTron-test.lha ($(ls -l "$STAGE/GLTron-test.lha" | awk '{print $5}') bytes; a test, not for release)"
	exit 0
fi
mkdir -p release
cp "$STAGE/GLTron.lha" release/GLTron.lha
sed "s/@VERSION@/$VER/g" package/GLTron.readme > release/GLTron.readme
echo "make_release: release/GLTron.lha, GLTron $VER ($(ls -l release/GLTron.lha | awk '{print $5}') bytes), release/GLTron.readme"
