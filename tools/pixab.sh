#!/bin/sh
# pixab.sh <outdir> <frame>... -- after a TimedemoPixAB* autotest: render
# each frame's null-card dumps (dist/Test/td-old<N>-f<N>.r2d and
# td-new<N>-f<N>.r2d) with RadeonGL's r200view and compare the pictures.
# Prints "frame N: IDENTICAL" or the number of pixels that differ.
OUT="$1"; shift
VIEW="${R200VIEW:-../RadeonGL/build/host/r200view}"
mkdir -p "$OUT"
rc=0
for f in "$@"; do
    for side in old new; do
        "$VIEW" "dist/Test/td-$side$f-f$f.r2d" "$OUT/$side$f.ppm" >/dev/null 2>&1 ||
            { echo "frame $f: no $side picture"; rc=1; continue 2; }
    done
    if cmp -s "$OUT/old$f.ppm" "$OUT/new$f.ppm"; then
        echo "frame $f: IDENTICAL"
    else
        python3 -I - "$OUT/old$f.ppm" "$OUT/new$f.ppm" "$f" <<'EOF'
import sys
def ppm(p):
    d = open(p, 'rb').read()
    parts = d.split(b'\n', 3)          # P6, size, maxval, pixels
    return parts[1], parts[3]
sa, a = ppm(sys.argv[1]); sb, b = ppm(sys.argv[2])
if sa != sb:
    print('frame %s: sizes differ' % sys.argv[3]); sys.exit()
n = sum(1 for i in range(0, len(a), 3) if a[i:i+3] != b[i:i+3])
print('frame %s: %d pixels differ' % (sys.argv[3], n))
EOF
        rc=1
    fi
done
exit $rc
