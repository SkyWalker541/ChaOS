/* ChaOS's site: the little boot, the button tabs, and the device screens. */
(function () {
  "use strict";

  /* ---- the little boot: the Brick's boot (tools/genchaosmotion.py's
   * boot_frame), only its mark, played small on the header's logo a moment
   * after the page loads. The mark's cells are the boot's left of x 440; each
   * 12 px cell is 4 px of the 64 px mark, drawn at the header img's size. */
  var B = window.CHAOS_BOOT;
  var SLOW = 3.2, DELAY = 500;
  var reduced = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  var brand = document.querySelector(".brand"), mark = brand && brand.querySelector("img");
  var running = false;

  function little() {
    if (running || reduced || !B || !mark) return;
    var r = mark.getBoundingClientRect();
    if (!r.width) return;
    var cells = B.cells.filter(function (c) { return c[0] < 440; });
    var u = r.width / 64;                 /* css px per mark px */
    var k = u * 4 / B.cell;               /* boot px -> css px */
    var pad = 140;                        /* room for the pixels to fly in from */
    var cv = document.createElement("canvas");
    /* Everything is placed on whole device pixels, the way the browser draws
     * the img that takes over at the end, so the last frame and the img are
     * the same pixels and nothing shifts when they swap. */
    var dpr = window.devicePixelRatio || 1;
    var x0 = Math.round(r.left * dpr) / dpr - pad, y0 = Math.round(r.top * dpr) / dpr - pad;
    var W = Math.round(r.width) + pad * 2, H = Math.round(r.height) + pad * 2;
    cv.id = "mark-boot";
    cv.width = Math.round(W * dpr); cv.height = Math.round(H * dpr);
    cv.style.width = W + "px"; cv.style.height = H + "px";
    cv.style.left = x0 + "px"; cv.style.top = y0 + "px";
    document.body.appendChild(cv);
    var ctx = cv.getContext("2d");
    brand.classList.add("booting");
    running = true;
    var end = (B.delayMax + B.flight) * 1000 * SLOW, start = null, sz = 4 * u;
    function frame(now) {
      if (start === null) start = now;
      var t = Math.min(now - start, end) / 1000 / SLOW, i, c, q, off;
      ctx.clearRect(0, 0, cv.width, cv.height);
      for (i = 0; i < cells.length; i++) {
        c = cells[i];
        q = (t - c[6] * B.delayMax) / B.flight;
        if (q <= 0) continue;
        if (q > 1) q = 1;
        off = c[5] * k * 1.4 * Math.pow(1 - q, 3);
        ctx.globalAlpha = Math.min(1, q / 0.35);
        ctx.fillStyle = B.colors[c[2]];
        ctx.fillRect(Math.round((pad + 4 * u + (c[0] - 230) * k + c[3] * off) * dpr),
                     Math.round((pad + (c[1] - 288) * k + c[4] * off) * dpr),
                     Math.round(sz * dpr), Math.round(sz * dpr));
      }
      ctx.globalAlpha = 1;
      if (now - start < end) { requestAnimationFrame(frame); return; }
      brand.classList.remove("booting");
      requestAnimationFrame(function () { requestAnimationFrame(function () { cv.remove(); running = false; }); });
    }
    requestAnimationFrame(frame);
  }
  if (window.scrollY < 40) {
    if (brand && !reduced && B) brand.classList.add("booting");
    window.addEventListener("load", function () { setTimeout(little, DELAY); });
  }
  var lockup = document.getElementById("lockup");
  if (lockup) lockup.addEventListener("click", function () { window.scrollTo({ top: 0 }); little(); });

  /* ---- button tabs ---------------------------------------------------- */
  var tabs = document.querySelectorAll('.tabs [role="tab"]');
  Array.prototype.forEach.call(tabs, function (tab, n) {
    tab.addEventListener("click", function () { select(tab); });
    tab.addEventListener("keydown", function (e) {
      var d = e.key === "ArrowRight" ? 1 : e.key === "ArrowLeft" ? -1 : 0;
      if (!d) return;
      var next = tabs[(n + d + tabs.length) % tabs.length];
      next.focus(); select(next);
    });
  });
  function select(tab) {
    Array.prototype.forEach.call(tabs, function (t) {
      var on = t === tab;
      t.setAttribute("aria-selected", on ? "true" : "false");
      t.tabIndex = on ? 0 : -1;
      document.getElementById(t.dataset.tab).hidden = !on;
    });
  }

  /* ---- device screens: chips under each to switch ---------------------- */
  Array.prototype.forEach.call(document.querySelectorAll(".device[data-screens]"), function (fig) {
    var list, img = fig.querySelector("img"), chips = fig.querySelector(".chips");
    try { list = JSON.parse(fig.dataset.screens); } catch (e) { return; }
    function show(i) {
      img.style.opacity = "0";
      setTimeout(function () {
        img.src = "img/" + list[i][0] + ".webp";
        img.alt = list[i][1] + ", on the Brick";
        img.onload = function () { img.style.opacity = "1"; };
      }, 140);
      Array.prototype.forEach.call(chips.children, function (b, j) { b.setAttribute("aria-pressed", j === i ? "true" : "false"); });
    }
    img.alt = list[0][1] + ", on the Brick";
    if (list.length < 2) return;
    list.forEach(function (s, i) {
      var b = document.createElement("button");
      b.type = "button"; b.textContent = s[1];
      b.setAttribute("aria-pressed", i === 0 ? "true" : "false");
      b.addEventListener("click", function () { show(i); });
      chips.appendChild(b);
    });
    list.forEach(function (s) { var p = new Image(); p.src = "img/" + s[0] + ".webp"; });
  });

  /* ---- the hero: what ChaOS adds, one screen and one line at a time ---- */
  var hero = document.querySelector(".hero-device img"), cap = document.querySelector(".hero-cap");
  if (hero && cap && !reduced) {
    var cycle = [
      ["home-pixelnames", "Pixel Names, ChaOS's own theme"],
      ["ps-shelf", "PlayStation, discs and all"],
      ["chaos-shader", "CRT, LCD and PT shaders you can tune"],
      ["pm-list", "PC games through PortMaster"],
      ["pico8-shelf", "PICO-8, with your own copy"],
      ["lore-read", "Audiobooks in Lore, read along"],
      ["cheats", "Cheats, chosen from a list"],
      ["romm", "Your RomM library, on the Brick"],
      ["sync", "Saves in step with Syncthing"],
      ["shader-gb-speed", "A speed check for every look"],
      ["home-pixelcards", "Pixel Cards, ChaOS's other theme"]
    ], at = 0;
    cycle.forEach(function (s) { var p = new Image(); p.src = "img/" + s[0] + ".webp"; });
    /* A crossfade: the next screen fades in over the one showing, then takes
     * its place, so the picture never dips to black between screens. */
    var bez = hero.parentNode, top = hero.cloneNode(false);
    top.className = "hero-next"; top.alt = ""; top.setAttribute("aria-hidden", "true");
    bez.appendChild(top);
    setInterval(function () {
      if (document.hidden) return;
      at = (at + 1) % cycle.length;
      var s = cycle[at];
      cap.style.opacity = "0";
      top.onload = function () {
        top.classList.add("in");
        setTimeout(function () { cap.textContent = s[1]; cap.style.opacity = "1"; }, 450);
        setTimeout(function () {
          hero.src = top.src; hero.alt = s[1] + ", on the Brick";
          hero.onload = function () { top.classList.remove("in"); };
        }, 1000);
      };
      top.src = "img/" + s[0] + ".webp";
    }, 4800);
  }
})();

/* ChaOS: the Sections button on a phone opens the sections under the
 * header; a pick, a tap elsewhere or Escape closes them. */
(() => {
  const top = document.querySelector('.top');
  const btn = document.querySelector('.jump');
  if (!top || !btn) return;
  const set = (open) => { top.classList.toggle('open', open); btn.setAttribute('aria-expanded', open ? 'true' : 'false'); };
  btn.addEventListener('click', (e) => { e.stopPropagation(); set(!top.classList.contains('open')); });
  document.getElementById('sections').addEventListener('click', (e) => { if (e.target.closest('a')) set(false); });
  document.addEventListener('click', (e) => { if (!top.contains(e.target)) set(false); });
  document.addEventListener('keydown', (e) => { if (e.key === 'Escape') set(false); });
})();

/* ChaOS: one page at a time (the maintainer, 2026-12-31: pages, not one long
 * scroll). Every section is still in index.html, so with no script it is the
 * one page it was, and every link made to a place in it (#shaders, #faq) still
 * finds it: the place's page is shown, and for a feature that feature alone,
 * with the list of them beside it. */
(() => {
  const pages = [...document.querySelectorAll('.page')];
  const view = document.querySelector('.topic-view'), nav = document.querySelector('.topics');
  const features = document.getElementById('features'), links = [...document.querySelectorAll('.links a')];
  if (!pages.length || !view || !nav) return;
  const names = [...nav.querySelectorAll('a')].map((a) => a.hash.slice(1));

  /* a feature, and what follows it up to the next: its notes, its table */
  const topics = {};
  let at = null;
  for (const el of [...view.children]) {
    if (names.includes(el.id)) {
      at = document.createElement('div');
      at.className = 'topic';
      view.insertBefore(at, el);
      topics[el.id] = at;
    }
    if (at) at.appendChild(el);
  }
  /* from one to the next, in the list's order */
  names.forEach((id, i) => {
    if (!topics[id]) return;
    const p = document.createElement('p');
    p.className = 'next';
    for (const [k, word] of [[i - 1, 'Before'], [i + 1, 'Next']]) {
      const to = names[k] && nav.querySelector(`a[href="#${names[k]}"]`);
      if (!to) { p.append(document.createElement('span')); continue; }
      const a = document.createElement('a'), small = document.createElement('small');
      small.textContent = word;
      a.href = to.hash;
      a.append(small, to.textContent);
      p.append(a);
    }
    topics[id].append(p);
  });

  function show(first) {
    let id = decodeURIComponent(location.hash.slice(1));
    let el = id && id !== 'top' ? document.getElementById(id) : null;
    const page = (el && el.closest('.page')) || document.getElementById('home');
    const topic = el && el.closest('.topic');
    if (!el || !el.closest('.page')) el = null;
    pages.forEach((p) => { p.hidden = p !== page; });
    Object.values(topics).forEach((t) => { t.hidden = t !== topic; });
    features.classList.toggle('open', !!topic);
    nav.querySelectorAll('a').forEach((a) => { a.classList.toggle('on', topics[a.hash.slice(1)] === topic && !!topic); });
    links.forEach((a) => {
      const on = a.hash === '#' + page.id;
      a.classList.toggle('on', on);
      if (on) a.setAttribute('aria-current', 'page'); else a.removeAttribute('aria-current');
    });
    const h = page.querySelector('h2');
    document.title = (topic ? topic.querySelector('h3, h4').firstChild.textContent.trim() + ' - ' : page.id !== 'home' && h ? h.textContent + ' - ' : '') + 'ChaOS for the TrimUI Brick';
    /* a page or a feature from its top; a place inside one, at that place */
    const whole = !el || el === page || (topic && topic.firstElementChild === el);
    const on = nav.querySelector('a.on');
    if (on && nav.scrollWidth > nav.clientWidth) nav.scrollLeft = on.offsetLeft - nav.clientWidth / 2 + on.offsetWidth / 2;
    if (!first || id) {
      if (whole) window.scrollTo({ top: 0, behavior: 'instant' });
      else el.scrollIntoView({ behavior: 'instant' });
    }
  }
  window.addEventListener('hashchange', () => show(false));
  show(true);
})();
