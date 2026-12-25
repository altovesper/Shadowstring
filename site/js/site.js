// Shadowstring landing: the in-hero player, the string demo, the layer
// viewer, the palette preview and the pagers. The hero scene and the
// prologue live in stage.js and show.js. No dependencies, no network calls
// until the player presses "Main sekarang".
(function () {
  'use strict';

  var reduced = window.matchMedia('(prefers-reduced-motion: reduce)');
  var GAME = 'play/index.html';

  // ------------------------------------------------------------- the player
  var hero = document.querySelector('[data-hero]');
  var playBtn = document.querySelector('[data-play]');
  var player = document.querySelector('[data-player]');
  var frame = document.querySelector('[data-frame]');
  var loadBox = document.querySelector('[data-load]');
  var loadBar = document.querySelector('[data-load-bar]');
  var errBox = document.querySelector('[data-err]');
  var fsBtn = document.querySelector('[data-fullscreen]');
  var exitBtn = document.querySelector('[data-exit]');
  var iframe = null;
  var barTimer = 0;

  function small() {
    return window.matchMedia('(max-width: 760px), (pointer: coarse) and (max-height: 520px)').matches;
  }
  function fsElement() { return document.fullscreenElement || document.webkitFullscreenElement || null; }
  function enterFs(el) {
    var fn = el.requestFullscreen || el.webkitRequestFullscreen;
    if (!fn) return Promise.resolve();
    try { return Promise.resolve(fn.call(el)).catch(function () {}); } catch (e) { return Promise.resolve(); }
  }
  function exitFs() {
    var fn = document.exitFullscreen || document.webkitExitFullscreen;
    if (fsElement() && fn) { try { fn.call(document); } catch (e) { /* already gone */ } }
  }

  function openGame() {
    if (iframe) return;
    var from = window.ssStage && window.ssStage.screenRect ? window.ssStage.screenRect() : null;
    hero.classList.add('is-playing');
    player.hidden = false;
    errBox.hidden = true;
    loadBox.hidden = false;
    if (window.ssStage) window.ssStage.hold(true);
    openFrom(from);

    if (small()) {
      // Phones: the frame takes the whole screen, the game draws its own
      // touch controls. Landscape is requested but not required.
      player.classList.add('player--full');
      document.documentElement.classList.add('is-locked');
      enterFs(player).then(function () {
        if (screen.orientation && screen.orientation.lock) screen.orientation.lock('landscape').catch(function () {});
      });
    }

    var pct = 0;
    loadBar.style.width = '0%';
    barTimer = window.setInterval(function () {
      pct += (90 - pct) * 0.08;
      loadBar.style.width = pct.toFixed(1) + '%';
    }, 120);

    fetch(GAME, { method: 'HEAD', cache: 'no-store' }).then(function (r) {
      if (!r.ok) throw new Error('missing');
      mount();
    }).catch(function () {
      window.clearInterval(barTimer);
      loadBox.hidden = true;
      errBox.hidden = false;
    });
  }

  // The frame grows out of the lit screen in the scene, so it reads as the
  // same screen coming closer rather than a box popping up.
  function openFrom(from) {
    if (!from || reduced.matches || small() || !frame.animate) return;
    var to = frame.getBoundingClientRect();
    if (!to.width) return;
    var sx = from.width / to.width, sy = from.height / to.height;
    var dx = from.left - to.left, dy = from.top - to.top;
    frame.animate([
      { transformOrigin: '0 0', transform: 'translate(' + dx + 'px,' + dy + 'px) scale(' + sx + ',' + sy + ')', opacity: 0.6 },
      { transformOrigin: '0 0', transform: 'none', opacity: 1 }
    ], { duration: 420, easing: 'cubic-bezier(.2,.7,.2,1)' });
    var row = document.querySelector('[data-player-row]');
    if (row && row.animate) row.animate([{ opacity: 0, transform: 'translateY(6px)' }, { opacity: 0, offset: 0.6 }, { opacity: 1, transform: 'none' }], { duration: 520, easing: 'ease-out' });
  }

  function mount() {
    iframe = document.createElement('iframe');
    iframe.className = 'player__game';
    iframe.title = 'Shadowstring, game yang bisa dimainkan';
    iframe.setAttribute('allow', 'fullscreen; autoplay; gamepad');
    iframe.addEventListener('load', function () {
      window.clearInterval(barTimer);
      loadBar.style.width = '100%';
      loadBox.hidden = true;
      frame.classList.add('is-live');
      try { iframe.focus(); } catch (e) { /* focus is best effort */ }
    });
    iframe.src = GAME + '?embed=1&autostart=1';
    frame.appendChild(iframe);
  }

  function closeGame() {
    window.clearInterval(barTimer);
    exitFs();
    if (iframe) { iframe.remove(); iframe = null; }
    frame.classList.remove('is-live');
    player.classList.remove('player--full');
    document.documentElement.classList.remove('is-locked');
    player.hidden = true;
    hero.classList.remove('is-playing');
    if (window.ssStage) window.ssStage.hold(false);
    playBtn.focus();
  }

  if (playBtn && player) {
    playBtn.addEventListener('click', openGame);
    exitBtn.addEventListener('click', closeGame);
    fsBtn.addEventListener('click', function () {
      if (fsElement()) { exitFs(); return; }
      enterFs(player.classList.contains('player--full') ? player : frame).then(function () {
        if (iframe) try { iframe.focus(); } catch (e) { /* best effort */ }
      });
    });
    var syncFs = function () {
      var fsText = fsElement() ? 'Keluar layar penuh' : 'Layar penuh';
      fsBtn.querySelector('.tool__label').textContent = fsText;
      fsBtn.setAttribute('aria-label', fsText);
    };
    document.addEventListener('fullscreenchange', syncFs);
    document.addEventListener('webkitfullscreenchange', syncFs);
    // #main in a link opens the game straight away
    if (location.hash === '#main') openGame();
  }

  // ------------------------------------------------------------ string demo
  var demo = document.querySelector('[data-demo]');
  var cutBtn = document.querySelector('[data-cut]');
  var status = document.querySelector('[data-status]');
  var phaseNum = document.querySelector('[data-phase-num]');
  var says = [
    'Tiga benang. Fase 1: tombak bayang dan lingkar duri.',
    'Benang pertama putus. Fase 2: Sang Penenung menghilang lalu menebas dari belakang.',
    'Benang kedua putus. Fase 3: Mata Terbang ikut turun, tergantung benang.',
    'Benang terakhir putus. Sang Penenung jatuh, Lesat didapat.'
  ];
  if (demo && cutBtn) {
    var phase = 0;
    var busy = false;
    var render = function () {
      demo.setAttribute('data-phase', String(phase));
      phaseNum.textContent = String(Math.min(phase + 1, 3));
      status.textContent = says[phase];
      cutBtn.textContent = phase === 3 ? 'Gantung lagi' : 'Tebas benang';
    };
    cutBtn.addEventListener('click', function () {
      if (busy) return;
      if (phase === 3) {
        phase = 0;
        demo.querySelectorAll('.dstr').forEach(function (s) { s.classList.remove('is-cut'); });
        render();
        return;
      }
      var s = demo.querySelector('.dstr[data-i="' + phase + '"]');
      phase += 1;
      // hit-stop: the world holds 18 ticks (150 ms) before the string falls
      busy = true;
      if (!reduced.matches) demo.classList.add('is-flash');
      window.setTimeout(function () {
        demo.classList.remove('is-flash');
        if (s) s.classList.add('is-cut');
        render();
        busy = false;
      }, reduced.matches ? 0 : 150);
    });
  }

  // The closing's play button starts the same game as the hero's.
  document.querySelectorAll('[data-play-jump]').forEach(function (b) {
    b.addEventListener('click', function () {
      window.scrollTo({ top: 0, behavior: reduced.matches ? 'auto' : 'smooth' });
      var hp = document.querySelector('[data-play]');
      if (hp) hp.click();
    });
  });

  // ------------------------------------------------------------------- ERD
  // Point at a table (or tab to it) to see only it, its relations and the
  // tables at their other end.
  var erd = document.querySelector('.erd');
  if (erd) {
    var edges = erd.querySelectorAll('.e[data-a]');
    var lit = function (name) {
      erd.querySelectorAll('.on').forEach(function (n) { n.classList.remove('on'); });
      if (!name) { erd.classList.remove('is-focus'); return; }
      var near = {}; near[name] = 1;
      edges.forEach(function (e) {
        if (e.dataset.a === name || e.dataset.b === name) { e.classList.add('on'); near[e.dataset.a] = near[e.dataset.b] = 1; }
      });
      erd.querySelectorAll('.b[data-t]').forEach(function (b) { if (near[b.dataset.t]) b.classList.add('on'); });
      erd.classList.add('is-focus');
    };
    erd.querySelectorAll('.b[data-t]').forEach(function (b) {
      b.addEventListener('pointerenter', function () { lit(b.dataset.t); });
      b.addEventListener('focus', function () { lit(b.dataset.t); });
      b.addEventListener('blur', function () { lit(null); });
    });
    erd.addEventListener('pointerleave', function () { lit(null); });
  }

  // ---------------------------------------------------------------- ending
  // The screen waits dark until it is in view, then the lamp flares once and
  // the shadows show. The button lights it again.
  var ending = document.querySelector('[data-ending]');
  if (ending) {
    var light = function () {
      ending.classList.remove('is-lit');
      void ending.offsetWidth;   // restart the animation
      ending.classList.remove('is-dark');
      ending.classList.add('is-lit');
    };
    if (!reduced.matches && 'IntersectionObserver' in window) {
      ending.classList.add('is-dark');
      var eio = new IntersectionObserver(function (es) {
        if (es[0].intersectionRatio < 0.6) return;
        eio.disconnect();
        setTimeout(light, 500);
      }, { threshold: [0.6] });
      eio.observe(ending.querySelector('.ending__screen'));
    }
    ending.querySelector('[data-ending-replay]').addEventListener('click', function () {
      if (reduced.matches) return;
      ending.classList.remove('is-lit');
      ending.classList.add('is-dark');
      setTimeout(light, 350);
    });
  }

  // ----------------------------------------------------------- layer viewer
  var pview = document.querySelector('[data-pview]');
  var cam = document.querySelector('[data-cam]');
  var camOut = document.querySelector('[data-cam-out]');
  if (pview && cam) {
    var plist = Array.prototype.slice.call(pview.querySelectorAll('[data-f]'));
    var drawView = function () {
      var x = parseInt(cam.value, 10);
      plist.forEach(function (el) {
        var f = parseFloat(el.getAttribute('data-f'));
        el.style.backgroundPositionX = Math.round(-x * f) + 'px';
      });
      camOut.textContent = x.toLocaleString('id-ID') + ' px';
    };
    cam.addEventListener('input', drawView);
    drawView();
  }

  // ------------------------------------------------------ hook point viewer
  // The Penenung's idle frame as a shadow, with the three points the game
  // ties its threads to. It breathes on its own until the slider is used.
  var hookBox = document.querySelector('[data-hooks]');
  var hookIn = document.querySelector('[data-hook-frame]');
  var hookOut = document.querySelector('[data-hook-out]');
  if (hookBox && hookIn && window.SS) {
    var hc = hookBox.querySelector('canvas'), hg = hc.getContext('2d');
    var hsil = null, hframe = 0, hauto = true, htimer = 0, hseen = false;
    var NAMES = ['tangan', 'tudung', 'punggung'];
    var drawHooks = function () {
      hg.clearRect(0, 0, 120, 90);
      if (!hsil) return;
      hg.imageSmoothingEnabled = false;
      // sprite region x 72..192, y 87..177: the feet pivot (132, 167) lands at (60, 80)
      hg.drawImage(hsil, hframe * 250 + 72, 87, 120, 90, 0, 0, 120, 90);
      var pts = SS.HEXER_IDLE[hframe];
      // left to right on the screen, so the threads never cross
      var order = [0, 1, 2].sort(function (a, b) { return pts[a][0] - pts[b][0]; });
      for (var k = 0; k < 3; k++) {
        var i = order[k], x = 60 + pts[i][0], y = 80 + pts[i][1];
        hg.fillStyle = '#B8332E';
        SS.line(hg, 60 + (k - 1) * 16, 0, x, y);
        hg.fillRect(x - 1, y - 1, 3, 3);
        hg.fillStyle = '#E0574F';
        hg.fillRect(x, y - 1, 1, 1);
      }
      hookIn.value = hframe;
      hookOut.textContent = (hframe + 1) + ' dari 8';
      hc.setAttribute('aria-label', 'Bingkai ' + (hframe + 1) + ' dari 8: titik ikat di ' + NAMES.join(', '));
    };
    var tickHooks = function () {
      if (!hauto || reduced.matches || !hseen) return;
      hframe = (hframe + 1) % 8;
      drawHooks();
    };
    hookIn.addEventListener('input', function () {
      hauto = false;
      hframe = parseInt(hookIn.value, 10) || 0;
      drawHooks();
    });
    if ('IntersectionObserver' in window) {
      new IntersectionObserver(function (en) { hseen = en[0].isIntersecting; }).observe(hookBox);
    } else hseen = true;
    SS.load('assets/game/hexer-idle.png').then(function (img) {
      hsil = SS.silhouette(img, '#0B0E1A');
      drawHooks();
      htimer = setInterval(tickHooks, 125);
    }, function () {});
  }

  // ------------------------------------------------- palette shader preview
  // The game turns every pixel into one of 8 brightness levels and maps the
  // level to the area's colour (docs/ART_DIRECTION.md 2.2). The same is done
  // here on the Hutan Kelam layers, for areas that are not built yet.
  var luts = Array.prototype.slice.call(document.querySelectorAll('[data-lut]'));
  var WOOD = ['#0A0E14', '#0E142F', '#1F2845', '#363B53', '#3F4557', '#525C70', '#626981', '#8C93A6'];
  function hex(h) { return [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)]; }
  function luma(c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }
  var woodL = WOOD.map(function (h) { return luma(hex(h)); });
  var forest = null;
  function forestImage() {
    if (forest) return forest;
    forest = Promise.all([1, 2, 3, 4, 5].map(function (i) {
      return new Promise(function (ok, fail) {
        var im = new Image(); im.onload = function () { ok(im); }; im.onerror = fail;
        im.src = 'assets/game/forest-' + i + '.png';
      });
    })).then(function (ims) {
      var c = document.createElement('canvas'); c.width = 480; c.height = 270;
      var g = c.getContext('2d');
      var depth = [0.02, 0.12, 0.28, 0.48, 0.72];
      ims.forEach(function (im, i) {
        var x = -Math.round(260 * depth[i]) % 512;
        g.drawImage(im, x, -90); g.drawImage(im, x + 512, -90);
      });
      return g.getImageData(0, 0, 480, 270);
    });
    return forest;
  }
  function paintLut(cv) {
    var pal = cv.getAttribute('data-lut').split(',').map(hex);
    forestImage().then(function (src) {
      var g = cv.getContext('2d');
      var out = g.createImageData(480, 270);
      var d = src.data, o = out.data;
      for (var i = 0; i < d.length; i += 4) {
        var l = 0.2126 * d[i] + 0.7152 * d[i + 1] + 0.0722 * d[i + 2];
        var best = 0, bd = 1e9;
        for (var k = 0; k < 8; k++) { var dd = Math.abs(l - woodL[k]); if (dd < bd) { bd = dd; best = k; } }
        var c = pal[best];
        o[i] = c[0]; o[i + 1] = c[1]; o[i + 2] = c[2]; o[i + 3] = 255;
      }
      g.putImageData(out, 0, 0);
    }).catch(function () { /* the caption still says what it would show */ });
  }
  // painted together when the world section comes near: some previews sit
  // in hidden tab panels, which an observer on the canvas would never see
  var lutScope = document.querySelector('[data-areas]');
  if (luts.length) {
    if ('IntersectionObserver' in window && lutScope) {
      var lio = new IntersectionObserver(function (entries) {
        if (entries.some(function (e) { return e.isIntersecting; })) { lio.disconnect(); luts.forEach(paintLut); }
      }, { rootMargin: '500px 0px' });
      lio.observe(lutScope);
    } else {
      luts.forEach(paintLut);
    }
  }

  // ------------------------------------------------------------ area tabs
  // On wide screens the five areas become a list beside one framed screen.
  // Narrow screens keep them stacked, which reads better on a phone.
  var stage = document.querySelector('[data-areas]');
  if (stage) {
    var tablist = stage.querySelector('[data-tablist]');
    var tabs = Array.prototype.slice.call(stage.querySelectorAll('[role="tab"]'));
    var panels = tabs.map(function (tb) { return document.getElementById(tb.getAttribute('aria-controls')); });
    var wide = window.matchMedia('(min-width: 901px)');
    var current = 0;
    var select = function (i, focus) {
      current = i;
      tabs.forEach(function (tb, k) {
        var on = k === i;
        tb.setAttribute('aria-selected', on ? 'true' : 'false');
        tb.tabIndex = on ? 0 : -1;
        if (stage.classList.contains('is-tabbed')) panels[k].hidden = !on;
      });
      if (focus) tabs[i].focus();
    };
    var mode = function () {
      var on = wide.matches;
      stage.classList.toggle('is-tabbed', on);
      tablist.hidden = !on;
      panels.forEach(function (pn, k) {
        if (on) { pn.setAttribute('role', 'tabpanel'); pn.setAttribute('aria-labelledby', tabs[k].id); pn.tabIndex = 0; pn.hidden = k !== current; }
        else { pn.removeAttribute('role'); pn.setAttribute('aria-labelledby', 'h-' + tabs[k].id.slice(4)); pn.removeAttribute('tabindex'); pn.hidden = false; }
      });
    };
    tabs.forEach(function (tb, i) {
      tb.addEventListener('click', function () { select(i, false); });
      tb.addEventListener('keydown', function (e) {
        var n = tabs.length, to = -1;
        if (e.key === 'ArrowDown' || e.key === 'ArrowRight') to = (i + 1) % n;
        else if (e.key === 'ArrowUp' || e.key === 'ArrowLeft') to = (i - 1 + n) % n;
        else if (e.key === 'Home') to = 0;
        else if (e.key === 'End') to = n - 1;
        if (to < 0) return;
        e.preventDefault();
        select(to, true);
      });
    });
    mode();
    if (wide.addEventListener) wide.addEventListener('change', mode);
  }

  // ----------------------------------------------------------------- pagers
  document.querySelectorAll('[data-pager]').forEach(function (box) {
    var size = parseInt(box.getAttribute('data-size'), 10) || 5;
    var rows = Array.prototype.slice.call(box.querySelectorAll('tbody tr'));
    var info = box.querySelector('[data-pager-info]');
    var prev = box.querySelector('[data-pager-prev]');
    var next = box.querySelector('[data-pager-next]');
    var pages = Math.ceil(rows.length / size);
    var page = 0;
    function show() {
      rows.forEach(function (r, i) { r.hidden = Math.floor(i / size) !== page; });
      var a = page * size + 1;
      var b = Math.min(rows.length, a + size - 1);
      info.textContent = 'Baris ' + a + '–' + b + ' dari ' + rows.length;
      prev.disabled = page === 0;
      next.disabled = page === pages - 1;
    }
    prev.addEventListener('click', function () { if (page > 0) { page -= 1; show(); } });
    next.addEventListener('click', function () { if (page < pages - 1) { page += 1; show(); } });
    show();
  });
})();
