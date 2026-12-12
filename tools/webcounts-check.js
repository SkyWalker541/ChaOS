// SPDX-License-Identifier: GPL-3.0-or-later
// ChaOS: the website's download counts (web/counts.js): the newest three
// Public Releases and the newest three Pre-Releases, from GitHub's list of
// releases. Written 2026-12-12, when the counts showed the release before
// 2.8.11 for an hour after it was published (each browser kept them an
// hour): counts.js now keeps them ten minutes at most before asking again.
"use strict";
const { pick, newer, behind, FRESH } = require("../web/counts.js");
let bad = 0;
const ck = (ok, what) => { console.log((ok ? "ok:   " : "FAIL: ") + what); if (!ok) bad = 1; };
const rel = (v, pre, dl, draft) => ({
  tag_name: "v" + v, prerelease: pre, draft: !!draft,
  assets: [
    { name: `ChaOS-v${v}-brick.img.xz`, download_count: dl },
    { name: `ChaOS-v${v}-brick-app.tar.xz`, download_count: 1 },
    { name: `ChaOS-v${v}-brick-root.squashfs.xz`, download_count: 1 },
    { name: "SHA256SUMS", download_count: 500 },
  ],
});
// GitHub's order is by creation, not by version: a test build drafted before
// a Public one, and old drafts, come first
const all = [
  rel("2.8.13-test", true, 9, true),
  rel("2.8.14-test", true, 0),
  rel("2.8.11", false, 0),
  rel("2.8.12-test", true, 4),
  rel("2.8.10", false, 17),
  rel("2.8.9-test", true, 6),
  rel("2.8.7-test", true, 7),
  rel("2.8.5", false, 38),
  rel("2.7.7", false, 90),
  { tag_name: "testing", prerelease: true, draft: false, assets: [] },
  { tag_name: "portlibs", prerelease: false, draft: false, assets: [] },
];
const c = pick(all);
const vs = (l) => l.map((s) => s.v).join(" ");
ck(vs(c.pub) === "2.8.11 2.8.10 2.8.5", "Public: the newest three, newest first (" + vs(c.pub) + ")");
ck(vs(c.pre) === "2.8.14-test 2.8.12-test 2.8.9-test", "Pre-Release: the newest three, no drafts (" + vs(c.pre) + ")");
ck(c.pub[0].n === 2 && c.pub[1].n === 19, "a count is the image and both updates, nothing else");
ck(pick([]).pub.length === 0 && pick(null).pre.length === 0, "nothing published: nothing shown");
const one = pick([rel("2.8.11", false, 3)]);
ck(one.pub.length === 1 && one.pre.length === 0, "fewer than three: as many as there are");
ck(newer("2.8.10", "2.8.9") && newer("2.8.11", "2.8.11-test") && newer("2.8.11-test", "2.8.10"),
   "versions compare as numbers, a test build before its release");
ck(FRESH <= 10 * 60 * 1000, "kept counts are asked for again after ten minutes at most");
// What broke (2026-12-12): counts kept from before 2.8.12 was published went
// on showing 2.8.11 first for up to ten minutes after the page listed 2.8.12
ck(behind(c, "2.8.12"), "the page lists a newer Public Release than the kept counts: asked again at once");
ck(!behind(c, "2.8.11") && !behind(c, "2.8.10"), "kept counts with the page's newest: kept");
ck(!behind(c, "") && !behind(c, "Soon") && !behind(c, "2.8.12-test"), "no version on the page, or not a Public one: kept");
ck(behind({ pub: [], pre: [] }, "2.8.12") && behind(null, "2.8.12"), "nothing kept: asked");
process.exit(bad);
