// Hero scene: a shadow play staged in the Hutan Kelam.
// The game's forest layers form the set. A lit screen (kelir) stands in the
// clearing; a campfire in front of it throws the Pahlawan's shadow and the
// Penenung's shadow onto the cloth. The Puppeteer's hand holds the control
// bar above, and the three strings are verlet ropes, so the puppet swings
// when the hand moves. The canvas is 270 px tall like the game (480 x 270)
// and is scaled up with nearest-neighbour sampling.
(function () {
  'use strict';

  var SS = window.SS;
  var canvas = document.querySelector('[data-stage]');
  var hero = document.querySelector('[data-hero]');
  if (!SS || !canvas || !canvas.getContext) return;
  var ctx = canvas.getContext('2d');
  var reduced = window.matchMedia('(prefers-reduced-motion: reduce)');
  var hasFilter = 'filter' in ctx;

  var DEPTH = [0.02, 0.12, 0.28, 0.48, 0.72];
  var FOG = [0.34, 0.24, 0.15, 0.07, 0];
  var MIST = 'rgb(98,105,129)';
  var SHADOW = '#2a130c';
  // Penenung hooks, relative to its feet (the sprite is mirrored to face
  // left), measured on the sprite so every string ends on the body: the hand
  // on the staff, the top of the hood, the back of the robe.
  var HOOKS = [[-7, -38], [12, -52], [25, -30]];

  var img = null, sil = {}, handSprite = null, front = null, fog = null;
  var W = 480, H = 270, G = 246, LB = 270, portrait = false;
  var L = {};                       // layout, in internal pixels
  var heat = 0;                     // the campfire, 0..1 as it catches
  var heroBuf = null, frontBuf = null;
  var embers = new SS.Embers(48, 5);
  var ropes = [new SS.Rope(12), new SS.Rope(12), new SS.Rope(12)];
  var body = { x: 0, y: 0, vx: 0, vy: 0 };
  var ptrX = 0, ptrY = 0, ptrTX = 0, ptrTY = 0, scrollK = 0;
  var running = false, visible = true, held = false, raf = 0, last = 0, t0 = 0;
  var intro = 0;                    // 0..1 over the opening
  var emitAcc = 0;

  var files = {
    l1: 'assets/game/forest-1.png', l2: 'assets/game/forest-2.png', l3: 'assets/game/forest-3.png',
    l4: 'assets/game/forest-4.png', l5: 'assets/game/forest-5.png',
    hero: 'assets/game/hero-idle.png', hexer: 'assets/game/hexer-idle.png'
  };

  function makeFront() {
    // the layer 5 bushes between the trunks, doubled and nearly black
    var c = SS.canvas(496, 152), g = c.getContext('2d');
    g.imageSmoothingEnabled = false;
    g.drawImage(img.l5, 204, 284, 248, 76, 0, 0, 496, 152);
    g.globalCompositeOperation = 'source-atop';
    g.fillStyle = 'rgba(6,7,13,.9)';
    g.fillRect(0, 0, 496, 152);
    front = c;
  }

  function makeFog() {
    // soft banks of mist from a few summed sines, quantised to 4 alpha steps
    var w = 512, h = 34, c = SS.canvas(w, h), g = c.getContext('2d');
    var d = g.createImageData(w, h), a = d.data;
    for (var y = 0; y < h; y++) {
      var vy = 1 - Math.abs(y - h * 0.55) / (h * 0.55);
      for (var x = 0; x < w; x++) {
        var u = x / w * Math.PI * 2;
        var n = 0.5 + 0.25 * Math.sin(u * 3 + 1.3) + 0.15 * Math.sin(u * 7 + y * 0.21) + 0.1 * Math.sin(u * 13 - y * 0.4);
        var v = Math.max(0, n * vy * 1.5 - 0.35);
        v = Math.round(v * 4) / 4;
        var p = (y * w + x) * 4;
        a[p] = 98; a[p + 1] = 105; a[p + 2] = 129; a[p + 3] = Math.min(255, v * 150);
      }
    }
    g.putImageData(d, 0, 0);
    fog = c;
  }

  function layout() {
    var r = canvas.getBoundingClientRect();
    if (!r.width || !r.height) return false;
    var aspect = r.width / r.height;
    portrait = aspect < 0.95;
    if (portrait) {
      W = 240; H = Math.round(W / aspect); G = Math.round(H * 0.5); LB = G + 24;
    } else {
      H = 270; W = Math.max(300, Math.round(H * aspect)); G = H - 24; LB = H;
    }
    canvas.width = W; canvas.height = H;
    frontBuf = SS.canvas(W, 152);
    ctx.imageSmoothingEnabled = false;
    if (portrait) {
      L.fireX = Math.round(W * 0.23);
      L.sx0 = Math.round(W * 0.36); L.sx1 = W - 6;
      L.cam0 = -96;
      L.l5 = -234;      // slide the near trunks off the screen on tall layouts
    } else {
      L.fireX = Math.round(W * 0.5);
      L.sx0 = Math.round(W * 0.555); L.sx1 = Math.min(W - 10, L.sx0 + 196);
      L.cam0 = 0;
      L.l5 = 0;
    }
    L.sy0 = G - 150; L.sy1 = G - 4;
    L.heroX = L.fireX + 40;
    L.pupX = Math.round((L.sx0 + L.sx1) / 2 + 12);
    L.pupY = G - 20;
    // the hand must sit whole below the navigation, whatever the screen
    var nav = hero && hero.querySelector('.top');
    var navB = nav ? (nav.getBoundingClientRect().bottom - r.top) * H / r.height : 20;
    L.barY = Math.round(Math.max(L.sy0 - 30, navB + 4 + 37));
    L.fireY = G - 4;
    body.x = L.pupX; body.y = L.pupY;
    ropes.forEach(function (rp) { rp.ready = false; });
    return true;
  }

  function tile(im, ox, y) {
    var w = im.width;
    var x = ((Math.round(ox) % w) + w) % w - w;
    for (; x < W; x += w) ctx.drawImage(im, x, y);
  }

  function barPose(t) {
    // the hand drifts and leans with the pointer; the intro lowers it in
    var ease = 1 - Math.pow(1 - intro, 3);
    var bx = L.pupX + Math.sin(t * 0.47) * 5 + ptrX * 9;
    var by = L.barY + Math.sin(t * 0.83) * 2 - (1 - ease) * (L.barY + 80);
    var tilt = Math.sin(t * 0.61) * 0.07 + ptrX * 0.12;
    return { x: bx, y: by, tilt: tilt };
  }

  function simulate(dt, t) {
    var bp = barPose(t);
    // the puppet's body: a damped spring under the bar, so it lags and swings
    var tx = bp.x + 2, ty = bp.y + (L.pupY - L.barY);
    var sub = 4, h = dt / sub;
    for (var s = 0; s < sub; s++) {
      body.vx += ((tx - body.x) * 9 - body.vx * 1.6) * h;
      body.vy += ((ty - body.y) * 14 - body.vy * 2.4) * h;
      body.x += body.vx * h; body.y += body.vy * h;
    }
    var ends = SS.bar({ fillRect: function () {} }, bp.x, bp.y, 30, bp.tilt);
    var tops = [[ends[0], ends[1]], [bp.x, bp.y + 4], [ends[2], ends[3]]];
    var wind = Math.sin(t * 0.9) * 6;
    for (var i = 0; i < 3; i++) {
      var hk = HOOKS[i];
      ropes[i].step(tops[i][0], tops[i][1], body.x + hk[0], body.y + hk[1], dt, wind);
    }
    heat = Math.min(1, Math.max(0, (intro - 0.1) * 1.6));
    embers.update(dt, t);
    if (heat > 0.4) {
      emitAcc += dt * 16 * heat;
      while (emitAcc > 1) { embers.spawn(L.fireX, L.fireY - 30, 14); emitAcc -= 1; }
    }
    return bp;
  }

  function puppet(sheet, frame, fx, fy) {
    // Penenung idle frame, mirrored to face the Pahlawan; feet at (fx, fy)
    ctx.save();
    ctx.translate(Math.round(fx), 0); ctx.scale(-1, 1);
    ctx.drawImage(sheet, frame * 250, 0, 250, 250, -136, Math.round(fy) - 167, 250, 250);
    ctx.restore();
  }

  function campfire(fX, t, fl, lit) {
    // a ring of stones, three logs, the back flame, glowing coals, the core
    var i, sx;
    var STONES = [-19, -14, 13, 18];
    for (i = 0; i < STONES.length; i++) {
      sx = fX + STONES[i];
      ctx.fillStyle = '#1c2236'; ctx.fillRect(sx - 2, G - 2, 5, 3);
      ctx.fillStyle = '#7A321A'; ctx.fillRect(sx - 1, G - 3, 3, 1);
    }
    // bloom behind the flame
    ctx.globalCompositeOperation = 'lighter';
    var bg = ctx.createRadialGradient(fX, G - 16, 1, fX, G - 16, 34 * fl);
    bg.addColorStop(0, 'rgba(255,200,120,' + (0.5 * lit).toFixed(3) + ')');
    bg.addColorStop(1, 'rgba(240,140,60,0)');
    ctx.fillStyle = bg; ctx.fillRect(fX - 40, G - 56, 80, 60);
    ctx.globalCompositeOperation = 'source-over';
    SS.flame(ctx, fX, G - 2, 13, 44 * fl, t, heat);
    // logs: dark wood with a lit upper edge and cracks that breathe with the flame
    ctx.fillStyle = '#160d0a';
    for (var lo = 0; lo < 3; lo++) {
      SS.line(ctx, fX - 15, G + 1 - lo, fX + 9, G - 6 - lo);
      SS.line(ctx, fX - 9, G - 6 - lo, fX + 15, G + 1 - lo);
    }
    for (lo = 0; lo < 2; lo++) SS.line(ctx, fX - 12, G - lo, fX + 12, G - lo);
    // cut ends of the logs, lit
    ctx.fillStyle = '#3a2216';
    ctx.fillRect(fX - 16, G - 1, 2, 2); ctx.fillRect(fX + 15, G - 1, 2, 2);
    ctx.fillRect(fX + 9, G - 8, 2, 2); ctx.fillRect(fX - 10, G - 8, 2, 2);
    ctx.fillStyle = '#7A321A';
    SS.line(ctx, fX - 15, G - 2, fX + 8, G - 9);
    SS.line(ctx, fX - 8, G - 9, fX + 15, G - 2);
    var glow = 0.55 + 0.45 * Math.sin(t * 3.1) * Math.sin(t * 1.7 + 1);
    ctx.globalAlpha = (0.55 + glow * 0.45) * Math.min(1, lit + 0.2);
    ctx.fillStyle = '#F0A04B';
    ctx.fillRect(fX - 10, G - 3, 3, 1); ctx.fillRect(fX + 6, G - 4, 2, 1); ctx.fillRect(fX - 2, G - 6, 4, 1);
    ctx.fillStyle = '#FFD9A0';
    ctx.fillRect(fX - 6, G - 1, 12, 1); ctx.fillRect(fX - 3, G - 2, 6, 1);
    ctx.globalAlpha = 1;
    // small flames licking up in front of the logs
    SS.flame(ctx, fX - 6, G - 1, 4, 13 * fl, t + 0.37, heat);
    SS.flame(ctx, fX + 7, G - 1, 3, 10 * fl, t + 0.71, heat);
  }

  function draw(t, bp) {
    var fl = SS.flicker(t);
    var lit = Math.min(1, Math.max(0, (intro - 0.05) * 1.4)) * fl;
    var c = ptrX * 12 + Math.sin(t * 0.21) * 4;
    var cl = c + L.cam0;   // the set can be slid to frame the actors
    var vy = Math.round(scrollK * 10 + ptrY * 2 + Math.sin(t * 0.33) * 1);
    var top = LB - 360;

    ctx.globalCompositeOperation = 'source-over';
    ctx.fillStyle = '#0d1222';
    ctx.fillRect(0, 0, W, H);

    // set: layers 1 to 4 with depth fog
    for (var i = 0; i < 4; i++) {
      tile(img['l' + (i + 1)], -cl * DEPTH[i], top + Math.round(vy * DEPTH[i]));
      if (FOG[i]) { ctx.globalAlpha = FOG[i]; ctx.fillStyle = MIST; ctx.fillRect(0, 0, W, H); ctx.globalAlpha = 1; }
    }
    // far mist bank
    if (fog) {
      ctx.globalAlpha = 0.5;
      tile(fog, -cl * 0.4 - t * 2.5, G - 70 + Math.round(vy * 0.4));
      ctx.globalAlpha = 1;
    }

    // the kelir, its frame, and the shadows on it
    var so = Math.round(-c * 0.6);
    var sx0 = L.sx0 + so, sx1 = L.sx1 + so, sy0 = L.sy0 + Math.round(vy * 0.6), sy1 = L.sy1;
    var sw = sx1 - sx0, sh = sy1 - sy0;
    // glow spilling around the screen into the fog
    ctx.globalCompositeOperation = 'lighter';
    var halo = ctx.createRadialGradient(sx0 + sw * 0.4, sy0 + sh * 0.6, 4, sx0 + sw * 0.4, sy0 + sh * 0.6, sw * 0.95);
    halo.addColorStop(0, 'rgba(240,160,75,' + (0.34 * lit).toFixed(3) + ')');
    halo.addColorStop(1, 'rgba(240,160,75,0)');
    ctx.fillStyle = halo; ctx.fillRect(0, 0, W, H);
    ctx.globalCompositeOperation = 'source-over';

    ctx.save();
    ctx.beginPath(); ctx.rect(sx0, sy0, sw, sh); ctx.clip();
    var kg = ctx.createRadialGradient(sx0 + sw * 0.38, sy0 + sh * 0.62, 2, sx0 + sw * 0.45, sy0 + sh * 0.5, sw * 0.78);
    kg.addColorStop(0, '#FFD9A0'); kg.addColorStop(0.32, '#F0A04B'); kg.addColorStop(0.72, '#7A321A'); kg.addColorStop(1, '#26110C');
    ctx.fillStyle = kg; ctx.fillRect(sx0, sy0, sw, sh);
    // weave of the cloth
    ctx.fillStyle = 'rgba(38,17,12,.07)';
    for (var wx = sx0 + 1; wx < sx1; wx += 3) ctx.fillRect(wx, sy0, 1, sh);
    // shadows thrown by the fire: projected from the flame, a little larger
    var k = 1.32 + (fl - 1) * 0.6;
    var fX = L.fireX + Math.round(-c), fY = L.fireY;
    if (hasFilter) ctx.filter = 'blur(0.6px)';
    ctx.globalAlpha = 0.86;
    var hx = L.heroX + Math.round(-c);
    var hf = Math.floor(t * 10) % 11;
    ctx.drawImage(sil.hero, hf * 180, 0, 180, 180, fX + (hx - 97 - fX) * k, fY + (G - 114 - fY) * k, 180 * k, 180 * k);
    var xf = Math.floor(t * 8) % 8;
    var bx = body.x + Math.round(-c * 0.92), by = body.y;
    ctx.save();
    ctx.translate(fX + (bx - fX) * k, 0); ctx.scale(-k, k);
    ctx.drawImage(sil.hexer, xf * 250, 0, 250, 250, -136, (fY + (by - fY) * k) / k - 167, 250, 250);
    ctx.restore();
    ctx.fillStyle = SHADOW;
    for (var r = 0; r < 3; r++) ropes[r].draw(ctx, Math.round(-c * 0.92), 0, k, fX - Math.round(-c * 0.92), fY);
    if (hasFilter) ctx.filter = 'none';
    ctx.globalAlpha = 1;
    // darken the cloth until the fire catches
    ctx.fillStyle = 'rgba(11,14,26,' + Math.max(0, 0.9 - lit * 0.9).toFixed(3) + ')';
    ctx.fillRect(sx0, sy0, sw, sh);
    ctx.restore();
    // frame: two posts and a beam, lit on the side that faces the fire
    ctx.fillStyle = '#140d0a';
    ctx.fillRect(sx0 - 3, sy0 - 7, 3, sy1 - sy0 + 11);
    ctx.fillRect(sx1, sy0 - 7, 3, sy1 - sy0 + 11);
    ctx.fillRect(sx0 - 8, sy0 - 7, sw + 16, 3);
    ctx.fillStyle = '#7A321A';
    ctx.fillRect(sx0 - 3, sy0 - 4, 1, sy1 - sy0 + 8);
    ctx.fillRect(sx0 - 8, sy0 - 5, sw + 16, 1);
    ctx.fillStyle = '#3a2216';
    ctx.fillRect(sx1, sy0 - 4, 1, sy1 - sy0 + 8);

    // near layer
    tile(img.l5, -cl * DEPTH[4] + L.l5, top + Math.round(vy * DEPTH[4]));

    // ground, warmed around the fire
    ctx.fillStyle = '#0c1120';
    ctx.fillRect(0, G, W, H - G);
    ctx.fillStyle = '#1b2440';
    ctx.fillRect(0, G, W, 1);
    // a pool of firelight on the ground, flattened into the ground plane
    ctx.save();
    ctx.globalCompositeOperation = 'lighter';
    ctx.translate(fX, G + 2); ctx.scale(1, 0.2);
    var gg = ctx.createRadialGradient(0, 0, 2, 0, 0, 120 * fl);
    gg.addColorStop(0, 'rgba(255,190,110,' + (0.7 * lit).toFixed(3) + ')');
    gg.addColorStop(0.35, 'rgba(240,160,75,' + (0.32 * lit).toFixed(3) + ')');
    gg.addColorStop(1, 'rgba(122,50,26,0)');
    ctx.fillStyle = gg; ctx.fillRect(-130, -130, 260, 260);
    ctx.restore();
    ctx.fillStyle = 'rgba(240,160,75,' + (0.5 * lit).toFixed(3) + ')';
    ctx.fillRect(fX - 46, G, 92, 1);

    // low mist over the ground, behind the actors so they stay crisp
    if (fog) {
      ctx.globalAlpha = 0.32;
      tile(fog, -cl * 1.2 - t * 6, G - 22);
      ctx.globalAlpha = 1;
    }

    // the Puppeteer's hand and bar
    var bpx = bp.x + Math.round(-c * 0.92);
    SS.bar(ctx, bpx, bp.y, 30, bp.tilt);
    ctx.drawImage(handSprite, Math.round(bpx) - handSprite.ox, Math.round(bp.y) - handSprite.oy);
    // strings: crimson, the lit side one shade brighter
    ctx.fillStyle = '#B8332E';
    for (var q = 0; q < 3; q++) {
      var rq = ropes[q], en = rq.n - 1;
      rq.draw(ctx, Math.round(-c * 0.92), 0);
      // the knot where the string is tied on
      ctx.fillRect(Math.round(rq.x[en] - c * 0.92) - 1, Math.round(rq.y[en]) - 1, 2, 2);
    }

    // the Penenung, backlit by the screen
    puppet(img.hexer, xf, bx, by);
    // the Pahlawan by the fire, facing the puppet
    // warmed on the side that faces the fire
    var hb = heroBuf.getContext('2d');
    hb.globalCompositeOperation = 'source-over';
    hb.clearRect(0, 0, 180, 180);
    hb.drawImage(img.hero, hf * 180, 0, 180, 180, 0, 0, 180, 180);
    hb.globalCompositeOperation = 'source-atop';
    var lx = fX - (hx - 97), ly = G - 16 - (G - 114);
    var hg = hb.createRadialGradient(lx, ly, 2, lx, ly, 64 * fl);
    hg.addColorStop(0, 'rgba(255,196,120,' + (0.62 * lit).toFixed(3) + ')');
    hg.addColorStop(0.6, 'rgba(240,140,60,' + (0.22 * lit).toFixed(3) + ')');
    hg.addColorStop(1, 'rgba(240,140,60,0)');
    hb.fillStyle = hg; hb.fillRect(0, 0, 180, 180);
    ctx.drawImage(heroBuf, hx - 97, G - 114);


    // warm light over everything near the fire
    ctx.globalCompositeOperation = 'lighter';
    var lg = ctx.createRadialGradient(fX, G - 20, 2, fX, G - 20, 150 * fl);
    lg.addColorStop(0, 'rgba(240,160,75,' + (0.36 * lit).toFixed(3) + ')');
    lg.addColorStop(0.5, 'rgba(122,50,26,' + (0.12 * lit).toFixed(3) + ')');
    lg.addColorStop(1, 'rgba(122,50,26,0)');
    ctx.fillStyle = lg; ctx.fillRect(0, 0, W, H);
    ctx.globalCompositeOperation = 'source-over';
    // the fire itself sits on top of its own light
    campfire(fX, t, fl, lit);
    embers.draw(ctx, Math.round(-c));

    // front bushes and near mist pass faster than the world
    // and catch the firelight on their tops where they pass near it
    if (front) {
      var fb = frontBuf.getContext('2d');
      fb.globalCompositeOperation = 'source-over';
      fb.clearRect(0, 0, W, 152);
      var fw = front.width, fxo = ((Math.round(-cl * 1.35) % fw) + fw) % fw - fw;
      for (; fxo < W; fxo += fw) fb.drawImage(front, fxo, 0);
      fb.globalCompositeOperation = 'source-atop';
      var fy0 = G - (LB - 40);
      var fg = fb.createRadialGradient(fX, fy0 - 10, 2, fX, fy0 - 10, 90 * fl);
      fg.addColorStop(0, 'rgba(240,150,70,' + (0.5 * lit).toFixed(3) + ')');
      fg.addColorStop(1, 'rgba(240,150,70,0)');
      fb.fillStyle = fg; fb.fillRect(0, 0, W, 152);
      ctx.drawImage(frontBuf, 0, LB - 40);
    }

    // night: edges fall away to ink
    var vg = ctx.createRadialGradient(W * 0.6, G - 70, H * 0.25, W * 0.55, G - 60, Math.max(W, H) * 0.8);
    vg.addColorStop(0, 'rgba(8,10,20,0)'); vg.addColorStop(1, 'rgba(8,10,20,.62)');
    ctx.fillStyle = vg; ctx.fillRect(0, 0, W, H);
    if (portrait) {
      var pg = ctx.createLinearGradient(0, G - 10, 0, G + 60);
      pg.addColorStop(0, 'rgba(11,14,26,0)'); pg.addColorStop(1, '#0B0E1A');
      ctx.fillStyle = pg; ctx.fillRect(0, G - 10, W, H - G + 10);
    }

    if (hero) hero.style.setProperty('--flick', (lit * (0.85 + (fl - 1) * 2.5)).toFixed(3));
  }

  function frame(now) {
    raf = 0;
    if (!running) return;
    var dt = Math.min(0.05, (now - last) / 1000 || 0);
    last = now;
    var t = (now - t0) / 1000;
    intro = Math.min(1, t / 1.8);
    ptrX += (ptrTX - ptrX) * Math.min(1, dt * 3);
    ptrY += (ptrTY - ptrY) * Math.min(1, dt * 3);
    var bp = simulate(dt, t);
    draw(t, bp);
    if (intro > 0.45 && hero && !hero.classList.contains('is-lit')) hero.classList.add('is-lit');
    raf = window.requestAnimationFrame(frame);
  }

  function still() {
    // reduced motion, or held while the game runs: one settled frame
    intro = 1;
    var t = 2.4;
    body.x = L.pupX + 2; body.y = L.pupY; body.vx = body.vy = 0;
    ropes.forEach(function (rp) { rp.ready = false; });
    var bp = null;
    heat = 1;
    embers.list = [];
    var er = SS.rng(42);
    for (var i = 0; i < 18; i++) embers.list.push({ x: L.fireX + (er() - 0.5) * 30, y: L.fireY - 30 - er() * 110, vx: 0, vy: 0, age: er() * 1.5, life: 2.4, ph: 0 });
    for (var s = 0; s < 90; s++) bp = simulate(1 / 60, t);
    draw(t, bp);
    if (hero) hero.classList.add('is-lit');
  }

  function setRunning() {
    var want = visible && !held && !reduced.matches && !document.hidden;
    if (want && !running) {
      running = true; last = performance.now();
      if (!raf) raf = window.requestAnimationFrame(frame);
    } else if (!want && running) {
      running = false;
      if (raf) { window.cancelAnimationFrame(raf); raf = 0; }
    }
    if (!running && img) still();
  }

  SS.loadAll(files).then(function (loaded) {
    img = loaded;
    sil.hero = SS.silhouette(img.hero, SHADOW);
    sil.hexer = SS.silhouette(img.hexer, SHADOW);
    handSprite = SS.hand();
    heroBuf = SS.canvas(180, 180);
    makeFront(); makeFog();
    if (!layout()) return;
    t0 = performance.now();
    canvas.classList.add('is-ready');
    if (reduced.matches) still(); else { intro = 0; draw(0, barPose(0)); }
    setRunning();
    window.addEventListener('resize', function () { if (layout() && !running) still(); });
    if (reduced.addEventListener) reduced.addEventListener('change', setRunning);
    document.addEventListener('visibilitychange', setRunning);
    if ('IntersectionObserver' in window) {
      new IntersectionObserver(function (e) { visible = e[0].isIntersecting; setRunning(); }).observe(canvas);
    }
    // the Puppeteer's hand follows the pointer a little
    window.addEventListener('pointermove', function (e) {
      if (e.pointerType !== 'mouse') return;
      ptrTX = e.clientX / window.innerWidth - 0.5;
      ptrTY = e.clientY / window.innerHeight - 0.5;
    }, { passive: true });
    window.addEventListener('scroll', function () {
      var h = canvas.clientHeight || 1;
      scrollK = Math.min(1, Math.max(0, window.scrollY / h));
    }, { passive: true });
  }).catch(function () {
    canvas.classList.add('is-failed');
  });

  window.ssStage = {
    hold: function (v) { held = !!v; setRunning(); },
    // the lit screen in page coordinates, so the game can open from it
    screenRect: function () {
      var r = canvas.getBoundingClientRect();
      if (!W || !r.width) return null;
      var sx = r.width / W, sy = r.height / H;
      return { left: r.left + L.sx0 * sx, top: r.top + L.sy0 * sy, width: (L.sx1 - L.sx0) * sx, height: (L.sy1 - L.sy0) * sy };
    }
  };
})();
