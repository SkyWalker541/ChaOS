#!/usr/bin/env python3
# ChaOS: Control Center's icons (src/ccicons.h), drawn here as SVG and kept as
# 48x48 coverage, so the launcher needs no file for them. ChaOS's own drawings.
#
#   tools/genccicons.py            # writes src/ccicons.h
#
# Needs Playwright and Chrome (CHROME names it).
import os, io
from PIL import Image
from playwright.sync_api import sync_playwright

ICONS = {
    'wifi': '<g fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M2.5 9a14 14 0 0 1 19 0M5.8 12.6a9 9 0 0 1 12.4 0M9 16.1a4.4 4.4 0 0 1 6 0"/><circle cx="12" cy="19.4" r=".7" fill="#fff"/></g>',
    'bt': '<g fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M7 7.5l10 9-5 4.5V3l5 4.5-10 9"/></g>',
    'phones': '<path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" d="M4 15v-3a8 8 0 0 1 16 0v3"/><rect x="3" y="14" width="4.500" height="7" rx="1.800" fill="#fff"/><rect x="16.500" y="14" width="4.500" height="7" rx="1.800" fill="#fff"/>',
    'plane': '<path fill="#fff" d="M12 2c.9 0 1.5 1 1.5 2.400v4.800l8 4.800v2l-8-2.500v4.500l2.200 1.700V21.500L12 20.500l-3.700 1V19.700l2.200-1.700v-4.500l-8 2.500v-2l8-4.800V4.400C10.500 3 11.100 2 12 2z"/>',
    'dnd': '<path fill="#fff" d="M20.500 14.200A8.700 8.700 0 0 1 9.800 3.500a8.700 8.700 0 1 0 10.700 10.700z"/>',
    'mute': '<path fill="#fff" d="M3 9.500v5h3.500L11 18.500v-13L6.500 9.500z"/><path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" d="M15 9.500l5 5M20 9.500l-5 5"/>',
    'whisper': '<path fill="#fff" d="M3 9.500v5h3.500L11 18.500v-13L6.500 9.500z"/><path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" d="M14.800 10a3 3 0 0 1 0 4"/><path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" stroke-dasharray=".1 3.600" d="M18 7.300a7.500 7.500 0 0 1 0 9.400"/>',
    'dark': '<circle cx="12" cy="12" r="8.500" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/><path fill="#fff" d="M12 3.500a8.500 8.500 0 0 1 0 17z"/>',
    'sync': '<path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" d="M20 11a8 8 0 0 0-14.500-3.500L4 9M4 4.500V9h4.500M4 13a8 8 0 0 0 14.500 3.500L20 15M20 19.500V15h-4.500"/>',
    'xfer': '<path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" d="M8 20V5M4 9l4-4 4 4M16 4v15M12 15l4 4 4-4"/>',
    'lock': '<rect x="5" y="10.500" width="14" height="10" rx="2.200" fill="#fff"/><path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" d="M8 10.500V7.500a4 4 0 0 1 8 0v3"/>',
    'sun': '<circle cx="12" cy="12" r="4" fill="#fff"/><path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" d="M12 2.500v2.500M12 19v2.500M2.500 12H5M19 12h2.500M5.300 5.300L7 7M17 17l1.700 1.700M18.700 5.300L17 7M7 17l-1.700 1.700"/>',
    'vol': '<path fill="#fff" d="M3 9.500v5h3.500L11 18.500v-13L6.500 9.500z"/><path fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" d="M14.500 9a4.300 4.300 0 0 1 0 6M17.300 6.300a8 8 0 0 1 0 11.400"/>',
    'prev': '<path fill="#fff" d="M19 5v14L9 12zM5 5h2.800v14H5z"/>',
    'pause': '<path fill="#fff" d="M6 4.500h4.200v15H6zM13.800 4.500H18v15h-4.200z"/>',
    'play': '<path fill="#fff" d="M7 4v16l13-8z"/>',
    'next': '<path fill="#fff" d="M5 5v14l10-7zM16.200 5H19v14h-2.800z"/>',
    'note': '<path fill="#fff" d="M9 5.500l11-2.500v12.500a3 3 0 1 1-2-2.800V7.200l-7 1.600v8.700a3 3 0 1 1-2-2.800z"/>',
}
N = 48
out = ["/* SPDX-License-Identifier: GPL-3.0-or-later */",
       "/* ChaOS: made by tools/genccicons.py: Control Center's icons, %dx%d, how much" % (N, N),
       " * of each pixel is drawn */", "#ifndef CHAOS_CCICONS_H", "#define CHAOS_CCICONS_H",
       "#define CCI_SIZE %d" % N,
       "enum { " + ", ".join("CCI_" + k.upper() for k in ICONS) + ", CCI_COUNT };",
       "static const unsigned char CCI[CCI_COUNT][CCI_SIZE * CCI_SIZE] = {"]
with sync_playwright() as p:
    b = p.chromium.launch(executable_path=os.environ.get("CHROME", "/usr/bin/google-chrome"), args=["--no-sandbox"])
    g = b.new_page(viewport={"width": N, "height": N})
    for k, svg in ICONS.items():
        g.set_content('<body style="margin:0;background:#000"><svg style="display:block" viewBox="0 0 24 24" width="%d" height="%d">%s</svg>' % (N, N, svg))
        im = Image.open(io.BytesIO(g.screenshot())).convert("L")
        d = im.tobytes()
        out.append("	{ /* %s */" % k)
        out += ["	" + ",".join(map(str, d[i:i + N])) + "," for i in range(0, len(d), N)]
        out.append("	},")
out += ["};", "#endif", ""]
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
open(os.path.join(root, "src", "ccicons.h"), "w").write("\n".join(out))
