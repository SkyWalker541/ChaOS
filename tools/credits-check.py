#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: make check-credits. Everyone the website credits is credited on the
card too: CREDITS.md goes on every card (Licenses/ChaOS.md, by
tools/chaos-image.sh), and each link in the website's credits is in it. The
site and the card had drifted apart: the site named nobody for Dreamcast (the
maintainer, 2026-12-25)."""
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent
page = (root / "web/index.html").read_text()
credits = (root / "CREDITS.md").read_text()
part = page[page.index('<section id="credits"'):]
part = part[:part.index("</section>")]
links = {u.split("#")[0].rstrip("/") for u in re.findall(r'href="(https?://[^"]+)"', part)}
known = {u.split("#")[0].rstrip("/.").lower() for u in re.findall(r"https?://[^\s)>|,;`]+", credits)}
own = "https://github.com/skywalker541/chaos/"
missing = sorted(u for u in links if u.lower() not in known and not u.lower().startswith(own))
for u in missing:
    print("  FAIL: on the website and not in CREDITS.md:", u)
if 'install -m 644 "$ROOT/CREDITS.md" "$C/Licenses/ChaOS.md"' not in (root / "tools/chaos-image.sh").read_text():
    missing.append("card")
    print("  FAIL: tools/chaos-image.sh doesn't put CREDITS.md on the card")
if len(links) < 40:
    missing.append("links")
    print("  FAIL: only", len(links), "links found in the website's credits")
print("credits:", "FAILED" if missing else f"ok ({len(links)} links)")
sys.exit(bool(missing))
