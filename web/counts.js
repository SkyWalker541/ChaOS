/* ChaOS: downloads of the three newest Public Releases and the three newest
 * Pre-Releases, under the buttons at the top. A release's count is the
 * downloads GitHub counts of its card image and its two updates (one per
 * Brick, whichever it took). ChaOS sends nothing about anyone, so these are
 * downloads, not people.
 *
 * Kept fresh (2026-12-12): the counts were kept an hour in each visitor's
 * browser and shown as they were, so after a release was published anyone
 * who had looked in that hour still saw the release before it (2.8.5 and
 * 2.8.11 both). Now the kept counts are shown at once, and asked for again
 * when they are over ten minutes old, which also brings in a release
 * published since. GitHub lets a browser ask 60 times an hour; this asks at
 * most six. When GitHub doesn't answer, the kept counts stay.
 *
 * And not left behind the page (2026-12-12): anyone who had looked in the
 * ten minutes before 2.8.12 was published still saw 2.8.11 first. The page's
 * own Recent releases list names the newest Public Release, so kept counts
 * that don't have it are asked for again at once (behind()). A Pre-Release,
 * which the list doesn't name, still comes within the ten minutes.
 *
 * tools/webcounts-check.js runs pick() and behind() on their own (make
 * check-webcounts). */
(function () {
  var KEY = "chaos-counts-4", FRESH = 10 * 60 * 1000, SHOW = 3;

  /* "2.7.0-test1" and "2.7.0-test" after "2.6.0", before "2.7.0" */
  function newer(a, b) {
    function parts(v) {
      var t = v.split("-test");
      return t[0].split(".").map(Number).concat([t.length < 2 ? 1e9 : t[1] ? +t[1] : 0]);
    }
    var x = parts(a), y = parts(b);
    for (var i = 0; i < Math.max(x.length, y.length); i++)
      if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) > (y[i] || 0);
    return false;
  }

  function sum(r) {
    var v = r.tag_name.replace(/^v/, ""), n = 0;
    (r.assets || []).forEach(function (a) {
      if (a.name === "ChaOS-v" + v + "-brick.img.xz" || a.name === "ChaOS-v" + v + "-brick-app.tar.xz" ||
          a.name === "ChaOS-v" + v + "-brick-root.squashfs.xz") n += a.download_count || 0;
    });
    return { v: v, n: n };
  }

  /* GitHub's list of releases: the newest SHOW published of each kind. A
   * draft, the "testing" pointer and anything not tagged v<version> are
   * left out. */
  function pick(all) {
    var pub = [], pre = [];
    (all || []).forEach(function (r) {
      if (!r || r.draft || !/^v\d+(\.\d+)*(-test\d*)?$/.test(r.tag_name || "")) return;
      (r.prerelease ? pre : pub).push(sum(r));
    });
    function top(list) {
      return list.sort(function (a, b) { return newer(a.v, b.v) ? -1 : newer(b.v, a.v) ? 1 : 0; }).slice(0, SHOW);
    }
    return { pub: top(pub), pre: top(pre) };
  }

  /* Kept counts older than the page: the page lists a Public Release newer
   * than any the counts have. `listed` is the list's first version, or
   * nothing when the page has none */
  function behind(kept, listed) {
    if (!listed || !/^\d+(\.\d+)*$/.test(listed)) return false;
    return !kept || !kept.pub || !kept.pub.length || newer(listed, kept.pub[0].v);
  }

  if (typeof module !== "undefined" && module.exports) {
    module.exports = { pick: pick, newer: newer, behind: behind, FRESH: FRESH };
    return;
  }

  var box = document.getElementById("counts");
  if (!box || !window.fetch) return;

  function line(k, list) {
    var el = box.querySelector('[data-k="' + k + '"]');
    if (!el) return;
    el.textContent = list.map(function (s) { return s.v + ": " + s.n.toLocaleString(); }).join(" · ") + " downloads";
    el.parentNode.hidden = !list.length;
  }
  function show(c) {
    if (!c || (!c.pub.length && !c.pre.length)) return;
    line("pub", c.pub);
    line("pre", c.pre);
    box.hidden = false;
  }

  var kept = null;
  try { localStorage.removeItem("chaos-counts-3"); } catch (e) {}   /* the hour-long one before */
  try { kept = JSON.parse(localStorage.getItem(KEY) || "null"); } catch (e) {}
  if (kept && kept.pub && kept.pre) show(kept); else kept = null;
  var top = document.querySelector(".releases .rel .ver");
  if (kept && Date.now() - kept.at < FRESH &&
      !behind(kept, top ? top.textContent.trim() : "")) return;
  fetch("https://api.github.com/repos/SkyWalker541/ChaOS/releases?per_page=100", { cache: "no-store" })
    .then(function (r) { return r.ok ? r.json() : null; })
    .then(function (all) {
      if (!all) return;
      var c = pick(all);
      c.at = Date.now();
      try { localStorage.setItem(KEY, JSON.stringify(c)); } catch (e) {}
      show(c);
    })
    .catch(function () {});
})();
