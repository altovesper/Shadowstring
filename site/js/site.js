// Shadowstring landing: the in-hero player, the prologue crawl, the string
// demo, the layer viewer and the pagers. No dependencies, no network calls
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
    hero.classList.add('is-playing');
    player.hidden = false;
    errBox.hidden = true;
    loadBox.hidden = false;
    if (window.ssStage) window.ssStage.hold(true);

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
    iframe.src = GAME + '?embed=1';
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

  // --------------------------------------------------------- prologue crawl
  // The section is tall and its stage is sticky; scroll position picks the
  // line. With reduced motion the CSS shows every line at once instead.
  var story = document.querySelector('[data-story]');
  var kelir = document.querySelector('[data-kelir]');
  var lines = kelir ? Array.prototype.slice.call(kelir.querySelectorAll('[data-lines] li')) : [];
  var lineNum = document.querySelector('[data-line-num]');
  var storyStep = -1;
  var storyTick = false;

  function storyUpdate() {
    storyTick = false;
    var r = story.getBoundingClientRect();
    var span = r.height - window.innerHeight;
    var p = span > 0 ? Math.min(1, Math.max(0, -r.top / span)) : 1;
    var s = Math.min(lines.length - 1, Math.floor(p * lines.length));
    if (s === storyStep) return;
    storyStep = s;
    kelir.setAttribute('data-step', String(s));
    lines.forEach(function (li, i) { li.classList.toggle('is-on', i === s); li.classList.toggle('is-past', i < s); });
    lineNum.textContent = String(s + 1);
  }
  function storyMode() {
    var live = !reduced.matches;
    story.classList.toggle('story--live', live);
    if (live) { storyStep = -1; storyUpdate(); } else { kelir.setAttribute('data-step', 'all'); }
  }
  if (story && kelir) {
    window.addEventListener('scroll', function () {
      if (!story.classList.contains('story--live') || storyTick) return;
      storyTick = true;
      window.requestAnimationFrame(storyUpdate);
    }, { passive: true });
    window.addEventListener('resize', function () { if (story.classList.contains('story--live')) { storyStep = -1; storyUpdate(); } });
    if (reduced.addEventListener) reduced.addEventListener('change', storyMode);
    storyMode();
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
  if (luts.length) {
    if ('IntersectionObserver' in window) {
      var lio = new IntersectionObserver(function (entries) {
        entries.forEach(function (e) { if (e.isIntersecting) { lio.unobserve(e.target); paintLut(e.target); } });
      }, { rootMargin: '400px 0px' });
      luts.forEach(function (cv) { lio.observe(cv); });
    } else {
      luts.forEach(paintLut);
    }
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
