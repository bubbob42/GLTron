#!/usr/bin/env python3
"""Generate icons/guide.info -- the Workbench icon for the AmigaGuide manual.

AmigaOS 3.2's own AmigaGuide icon, ENVARC:Sys/def_amigaguide.info (artwork by
Martin "Mason" Merz; the user's choice, 2026-11-11: "use def_amigaguide.info
for all guides"). The original is kept byte for byte in
icons/guide/def_amigaguide.info: a WBPROJECT icon with 3.2's classic image
and its GlowIcon, default tool SYS:Utilities/MultiView, stack 4096, no tool
types, no position.

The guide icon is that original cut to its artwork (tools/icon_crop.py: the
GlowIcon's transparent margin goes, every pixel stays; the cut is verified),
and nothing else changes. icon.library V44+ draws the GlowIcon, older ones
the classic image.

Usage:
    python3 tools/make_guide_icon.py            # what --write would make
    python3 tools/make_guide_icon.py --write    # save icons/guide.info
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import icon_crop  # noqa: E402

ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, "icons", "guide", "def_amigaguide.info")
DEST = os.path.join(ROOT, "icons", "guide.info")


def build():
    data = open(SRC, "rb").read()
    out, report = icon_crop.crop(data)
    problems = icon_crop.check(data, out)
    if problems:
        sys.exit("make_guide_icon: the cut is wrong: " + "; ".join(problems))
    return out, report


def main():
    out, report = build()
    if "--write" in sys.argv:
        with open(DEST, "wb") as f:
            f.write(out)
        print("wrote %s (%d bytes; 3.2's def_amigaguide.info cut to its art: %s)"
              % (DEST, len(out), report))
    else:
        print("would write %s (%d bytes): %s -- pass --write" % (DEST, len(out), report))


if __name__ == "__main__":
    main()
