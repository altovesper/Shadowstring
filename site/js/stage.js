// Hero scene: the Hutan Kelam backdrop drawn the way the game draws it.
// A canvas 300 px tall (the game renders at 480 x 270) is scaled up with
// nearest-neighbour sampling, so the pixels on the page match the game.
// Layer depth factors are the defaults from docs/ART_DIRECTION.md section 7.
(function () {
  'use strict';

  var canvas = document.querySelector('[data-stage]');
  if (!canvas || !canvas.getContext) return;
  var ctx = canvas.getContext('2d');
  var reduced = window.matchMedia('(prefers-reduced-motion: reduce)');

  var H = 300;               // internal height in game pixels
  var LAYER_H = 360;         // Val_DeMar layer height
  var DEPTH = [0.02, 0.12, 0.28, 0.48, 0.72];
  var FOG = [0.34, 0.24, 0.15, 0.07, 0];   // fog mixed in after each layer
  var FRONT = 1.35;
  var MIST = 'rgb(98,105,129)';

  var files = {
    l1: 'assets/game/forest-1.png', l2: 'assets/game/forest-2.png',
    l3: 'assets/game/forest-3.png', l4: 'assets/game/forest-4.png',
    l5: 'assets/game/forest-5.png',
    hero: 'assets/game/hero-idle.png', hexer: 'assets/game/hexer-idle.png'
  };
  var img = {};
  var W = 480;
  var front = null;          // layer 5 bushes, doubled and darkened
  var cam = 0, pointer = 0;
  var running = false, visible = true, held = false, last = 0, raf = 0, t0 = 0;
  var motes = [];

  // Deterministic random so the first frame looks the same on every load.
  var seed = 1919;
  function rnd() { seed = (seed * 16807) % 2147483647; return (seed - 1) / 2147483646; }

  function load() {
    var keys = Object.keys(files);
    return Promise.all(keys.map(function (k) {
      return new Promise(function (ok, fail) {
        var i = new Image();
        i.onload = function () { img[k] = i; ok(); };
        i.onerror = fail;
        i.src = files[k];
      });
    }));
  }

  function makeFront() {
    var c = document.createElement('canvas');
    // Only the bushes between the two trunks: a doubled trunk would read
    // as a flat block in front of the camera.
    c.width = 496; c.height = 152;
    var g = c.getContext('2d');
    g.imageSmoothingEnabled = false;
    g.drawImage(img.l5, 204, 284, 248, 76, 0, 0, 496, 152);
    g.globalCompositeOperation = 'source-atop';
    g.fillStyle = 'rgba(7,9,16,.84)';
    g.fillRect(0, 0, 496, 152);
    front = c;
  }

  function size() {
    var r = canvas.getBoundingClientRect();
    if (!r.width || !r.height) return;
    var aspect = r.width / r.height;
    W = Math.max(160, Math.round(H * aspect));
    canvas.width = W; canvas.height = H;
    ctx.imageSmoothingEnabled = false;
    motes = [];
    for (var i = 0; i < 26; i++) motes.push(newMote(true));
  }

  function newMote(anywhere) {
    var ember = rnd() < 0.45;
    return {
      x: rnd() * W,
      y: anywhere ? rnd() * H : H - 10 - rnd() * 30,
      vy: -(ember ? 6 + rnd() * 10 : 2 + rnd() * 4),
      vx: (rnd() - 0.3) * 4,
      ph: rnd() * 6.28,
      ember: ember
    };
  }

  function tile(im, ox, y) {
    var w = im.width;
    var x = ((Math.round(ox) % w) + w) % w - w;
    for (; x < W; x += w) ctx.drawImage(im, x, y);
  }

  // 1 px lines stepped by hand: canvas strokes would blur on a pixel canvas.
  function thread(x0, y0, x1, y1, color) {
    ctx.fillStyle = color;
    var n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0)) | 0;
    for (var i = 0; i <= n; i++) {
      var k = n ? i / n : 0;
      ctx.fillRect(Math.round(x0 + (x1 - x0) * k), Math.round(y0 + (y1 - y0) * k), 1, 1);
    }
  }

  function draw(t) {
    var top = H - LAYER_H;
    var ground = H - 26;
    var c = cam + pointer;
    for (var i = 0; i < 5; i++) {
      tile(img['l' + (i + 1)], -c * DEPTH[i], top);
      if (FOG[i]) { ctx.globalAlpha = FOG[i]; ctx.fillStyle = MIST; ctx.fillRect(0, 0, W, H); ctx.globalAlpha = 1; }
    }

    // ground of the play layer
    ctx.fillStyle = '#0c1120';
    ctx.fillRect(0, ground, W, H - ground);
    ctx.fillStyle = '#1b2440';
    ctx.fillRect(0, ground, W, 1);

    var portrait = W < H;
    var heroX = Math.round(W * (portrait ? 0.30 : 0.53));
    var hexX = Math.round(W * (portrait ? 0.70 : 0.76));

    // Pahlawan, idle, 11 frames at 10 fps
    var hf = Math.floor(t * 10) % 11;
    ctx.drawImage(img.hero, hf * 180, 0, 180, 180, heroX - 97, ground - 114, 180, 180);

    // Sang Penenung on three strings, swaying at 0.5 Hz with a slow bob
    var sway = Math.sin(t * Math.PI) * 3;
    var bob = Math.round(Math.sin(t * 1.3) * 3);
    var feet = ground - 46 + bob;
    var fx = hexX + Math.round(sway);
    var xf = Math.floor(t * 8) % 8;
    // the sprite faces right; mirror it so it faces the hero
    ctx.save();
    ctx.translate(fx, 0); ctx.scale(-1, 1);
    ctx.drawImage(img.hexer, xf * 250, 0, 250, 250, -137, feet - 167, 250, 250);
    ctx.restore();
    var ay = feet - 167;
    var anchors = [[fx + 26, ay + 108], [fx - 3, ay + 78], [fx - 22, ay + 104]];
    for (var a = 0; a < 3; a++) {
      var tx = hexX + [30, 0, -28][a];
      thread(tx, -2, anchors[a][0], anchors[a][1], '#B8332E');
    }

    // motes: embers drifting up from the camp, dust in the moonlight
    for (var m = 0; m < motes.length; m++) {
      var p = motes[m];
      var a2 = 0.35 + 0.35 * Math.sin(t * 3 + p.ph);
      ctx.globalAlpha = p.ember ? a2 + 0.25 : a2 * 0.5;
      ctx.fillStyle = p.ember ? (a2 > 0.5 ? '#FFD9A0' : '#F0A04B') : '#E6DCC6';
      ctx.fillRect(Math.round(p.x), Math.round(p.y), 1, 1);
    }
    ctx.globalAlpha = 1;

    // front layer passes faster than the world
    if (front) {
      var fw = front.width;
      var fxo = ((Math.round(-c * FRONT) % fw) + fw) % fw - fw;
      for (; fxo < W; fxo += fw) ctx.drawImage(front, fxo, H - 46);
    }
  }

  function step(now) {
    raf = 0;
    if (!running) return;
    var dt = Math.min(0.05, (now - last) / 1000 || 0);
    last = now;
    cam += dt * 9;
    for (var i = 0; i < motes.length; i++) {
      var p = motes[i];
      p.y += p.vy * dt; p.x += (p.vx + Math.sin(now / 900 + p.ph) * 2) * dt;
      if (p.y < -4 || p.x < -4 || p.x > W + 4) motes[i] = newMote(false);
    }
    draw((now - t0) / 1000);
    raf = window.requestAnimationFrame(step);
  }

  function setRunning() {
    var want = visible && !held && !reduced.matches && !document.hidden;
    if (want && !running) {
      running = true; last = performance.now();
      if (!raf) raf = window.requestAnimationFrame(step);
    } else if (!want && running) {
      running = false;
      if (raf) { window.cancelAnimationFrame(raf); raf = 0; }
    }
    if (!running) draw(0);
  }

  load().then(function () {
    makeFront();
    size();
    t0 = performance.now();
    draw(0);
    canvas.classList.add('is-ready');
    setRunning();
    window.addEventListener('resize', function () { size(); if (!running) draw(0); });
    if (reduced.addEventListener) reduced.addEventListener('change', setRunning);
    document.addEventListener('visibilitychange', setRunning);
    if ('IntersectionObserver' in window) {
      new IntersectionObserver(function (e) { visible = e[0].isIntersecting; setRunning(); }).observe(canvas);
    }
    // the camera leans a few pixels toward the pointer
    window.addEventListener('pointermove', function (e) {
      if (e.pointerType !== 'mouse') return;
      pointer = Math.round((e.clientX / window.innerWidth - 0.5) * 24);
    }, { passive: true });
  }).catch(function () {
    canvas.classList.add('is-failed');
  });

  // site.js holds the scene while the game runs, to leave the CPU to it.
  window.ssStage = {
    hold: function (v) { held = !!v; setRunning(); }
  };
})();
