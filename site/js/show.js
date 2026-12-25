// The prologue as a shadow play. The section is tall and its stage is
// sticky; the scroll position is the play's clock (P runs 0..7, one unit
// per prologue line). Every figure is a silhouette cut from the game's own
// sprite sheets, thrown on a lit screen. With reduced motion one composed
// still is drawn and the lines are shown as plain text.
(function () {
  'use strict';

  var SS = window.SS;
  var story = document.querySelector('[data-story]');
  var canvas = document.querySelector('[data-show]');
  if (!SS || !story || !canvas || !canvas.getContext) return;
  var ctx = canvas.getContext('2d');
  var lines = Array.prototype.slice.call(story.querySelectorAll('[data-lines] li'));
  var reduced = window.matchMedia('(prefers-reduced-motion: reduce)');
  var hasFilter = 'filter' in ctx;
  var INK = '#170b07';

  var img = null, sil = {}, handSprite = null, swordSprite = null;
  var W = 480, H = 300, S = {};
  var P = 0, shownLine = -1;
  var running = false, visible = false, raf = 0, last = 0, t0 = 0;
  var lampFire = new SS.Fire(7, 12, 21), campFire = new SS.Fire(15, 24, 33);
  var embers = new SS.Embers(40, 9);
  var emitAcc = 0;

  var files = {
    hero: 'assets/game/hero-idle.png', run: 'assets/game/hero-run.png',
    hexer: 'assets/game/hexer-idle.png', warden: 'assets/game/warden-idle.png',
    worm: 'assets/game/worm-idle.png', eye: 'assets/game/eye-flight.png'
  };
  // frame size and frame count per sheet
  var SHEET = { hero: [180, 11], run: [180, 8], hexer: [250, 8], warden: [140, 10], worm: [90, 9], eye: [150, 8] };
  // Where strings tie on, per frame, from SS.anchors (filled after load);
  // the Penenung uses the game's own table instead.
  var ANCH = {};
  // The Penenung's three hooks come from SS.hexerHook (the game's table);
  // fig() draws the sheet centred, so the sheet x at the feet is 125.
  function knot(x, y) { ctx.fillRect(Math.round(x) - 1, Math.round(y) - 1, 2, 2); }

  function makeSword() {
    // the hung blade from the logo, as a cut-out: ring, grip, guard, blade
    var c = SS.canvas(16, 64), g = c.getContext('2d', { willReadFrequently: true });
    g.fillStyle = INK;
    g.beginPath(); g.arc(8, 4, 3.6, 0, Math.PI * 2); g.fill();
    g.fillRect(6.5, 7, 3, 10);
    g.fillRect(1, 17, 14, 3);
    g.beginPath(); g.moveTo(5.5, 20); g.lineTo(10.5, 20); g.lineTo(9.5, 60); g.lineTo(8, 64); g.lineTo(6.5, 60); g.closePath(); g.fill();
    var d = g.getImageData(0, 0, 16, 64), a = d.data;
    for (var i = 3; i < a.length; i += 4) a[i] = a[i] >= 110 ? 255 : 0;
    g.putImageData(d, 0, 0);
    g.clearRect(7, 3, 2, 2);
    return c;
  }

  function layout() {
    var r = canvas.getBoundingClientRect();
    if (!r.width || !r.height) return false;
    var aspect = r.width / r.height;
    if (aspect < 0.9) { W = 210; H = Math.round(W / aspect); } else { H = 300; W = Math.round(H * aspect); }
    canvas.width = W; canvas.height = H;
    ctx.imageSmoothingEnabled = false;
    var narrow = aspect < 0.9;
    S.x0 = Math.round(W * (narrow ? 0.04 : 0.07)); S.x1 = W - S.x0;
    S.y0 = Math.round(H * (narrow ? 0.1 : 0.09)); S.y1 = Math.round(H * (narrow ? 0.6 : 0.68));
    if (reduced.matches) { S.y0 = Math.round(H * 0.07); S.y1 = H - 10; }
    S.w = S.x1 - S.x0; S.h = S.y1 - S.y0;
    S.narrow = narrow;
    return true;
  }

  function u(x) { return S.x0 + x * S.w; }

  // draw one frame of a silhouette sheet with its feet at (x, y)
  function fig(name, frame, x, y, opt) {
    opt = opt || {};
    var sh = SHEET[name], fs = sh[0], k = opt.scale || 1;
    var src = sil[name];
    var f = ((frame % sh[1]) + sh[1]) % sh[1];
    var foot = opt.foot || fs * 0.67;   // sprite feet sit about two thirds down
    ctx.save();
    if (opt.alpha != null) ctx.globalAlpha = opt.alpha;
    if (hasFilter && opt.blur) ctx.filter = 'blur(' + opt.blur.toFixed(2) + 'px)';
    ctx.translate(Math.round(x), Math.round(y));
    ctx.scale(opt.flip ? -k : k, k);
    ctx.drawImage(src, f * fs, 0, fs, fs, -fs / 2, -foot, fs, fs);
    ctx.restore();
  }

  function draw(t) {
    var kf = SS.kf, fl = SS.flicker(t, 1.3);
    var light = kf(P, [[0, 0.02], [0.55, 1], [3.05, 1], [3.4, 0.12], [4.8, 0.16], [5.2, 0.04], [6.2, 0.3], [6.95, 0.9]]);
    var lampOn = kf(P, [[0, 0], [0.35, 1], [3.05, 1], [3.25, 0]]);
    var red = kf(P, [[3.15, 0], [3.7, 1], [4.85, 1], [5.2, 0]]);
    var camp = kf(P, [[4.85, 0], [5.35, 1]]);

    ctx.globalCompositeOperation = 'source-over';
    ctx.fillStyle = '#0B0E1A'; ctx.fillRect(0, 0, W, H);

    // ---- the screen
    ctx.save();
    ctx.beginPath(); ctx.rect(S.x0, S.y0, S.w, S.h); ctx.clip();
    var campX = u(0.3);
    var cx = S.x0 + S.w * 0.5 + (campX - S.x0 - S.w * 0.5) * camp;
    var cy = S.y0 + S.h * (0.42 + 0.5 * camp);
    var kg = ctx.createRadialGradient(cx, cy, 2, cx, cy, S.w * (0.72 - camp * 0.1));
    kg.addColorStop(0, '#FFD9A0'); kg.addColorStop(0.42, '#F0A04B'); kg.addColorStop(0.8, '#7A321A'); kg.addColorStop(1, '#26110C');
    ctx.fillStyle = kg; ctx.fillRect(S.x0, S.y0, S.w, S.h);
    ctx.fillStyle = 'rgba(38,17,12,.06)';
    for (var wx = S.x0 + 1; wx < S.x1; wx += 3) ctx.fillRect(wx, S.y0, 1, S.h);
    // dim with the lamp, then redden while the strings rule
    var lit = Math.max(light * (lampOn > 0.5 || camp > 0.5 ? fl : 1), camp * 0.45 * fl);
    ctx.fillStyle = 'rgba(11,14,26,' + Math.max(0, 0.94 - lit * 0.94).toFixed(3) + ')';
    ctx.fillRect(S.x0, S.y0, S.w, S.h);
    if (red > 0.01) {
      ctx.globalCompositeOperation = 'lighter';
      var rg = ctx.createRadialGradient(S.x0 + S.w / 2, S.y0, 4, S.x0 + S.w / 2, S.y0, S.w * 0.8);
      rg.addColorStop(0, 'rgba(184,51,46,' + (0.32 * red).toFixed(3) + ')'); rg.addColorStop(1, 'rgba(184,51,46,0)');
      ctx.fillStyle = rg; ctx.fillRect(S.x0, S.y0, S.w, S.h);
      ctx.globalCompositeOperation = 'source-over';
    }
    if (camp > 0.01) {
      ctx.globalCompositeOperation = 'lighter';
      var cg = ctx.createRadialGradient(campX, S.y1, 2, campX, S.y1, S.h * 1.1 * fl);
      cg.addColorStop(0, 'rgba(240,160,75,' + (0.5 * camp).toFixed(3) + ')'); cg.addColorStop(1, 'rgba(122,50,26,0)');
      ctx.fillStyle = cg; ctx.fillRect(S.x0, S.y0, S.w, S.h);
      ctx.globalCompositeOperation = 'source-over';
    }

    var floor = S.y1;
    var bob = Math.sin(t * 2.2);

    // scene 1: simpingan, puppets stuck in the trunk at both sides
    var simp = kf(P, [[1.1, 0], [1.45, 1], [2.9, 1], [3.3, 0]]);
    if (simp > 0.01) {
      var sk = S.narrow ? 1 : 2;
      fig('warden', 0, u(0.1), floor + 8 * (1 - simp), { alpha: simp, foot: 97, scale: sk });
      fig('worm', 0, u(0.9), floor + 6 * (1 - simp), { alpha: simp, flip: true, foot: 58, scale: sk });
    }

    // scenes 1 to 2: the Puppeteer's hand, the bar, and the Penenung
    if (P > 0.75 && P < 3.2) {
      var drop = P > 2.4 ? Math.pow((P - 2.4) / 0.6, 2) * S.h * 1.4 : 0;
      var hy = kf(P, [[0.75, -0.9], [1.4, 0]]) * S.h * 0.5;
      var px = u(kf(P, [[1.0, 0.7], [2.3, 0.6]])) + Math.sin(t * 0.7) * 4;
      var barY = S.y0 + S.h * 0.18 + hy + drop + Math.sin(t * 0.9) * 1.5;
      var tilt = Math.sin(t * 1.1) * 0.12;
      var blur = P > 2.4 ? Math.min(3, (P - 2.4) * 6) : 0;
      // the string the Puppeteer himself hung from; it parts at P = 2.4
      ctx.fillStyle = INK;
      var wristY = barY - handSprite.oy;   // top of the sleeve
      if (P < 2.4) SS.line(ctx, px, S.y0 - 2, px, wristY);
      else {
        var up = kf(P, [[2.4, 1], [2.75, 0]]);
        SS.line(ctx, px, S.y0 - 2, px, S.y0 + (wristY - S.y0) * 0.45 * up);
      }
      ctx.save();
      if (hasFilter && blur) ctx.filter = 'blur(' + blur.toFixed(2) + 'px)';
      ctx.globalCompositeOperation = 'source-over';
      var ends = SS.bar(ctx, px, barY, 34, tilt, INK);
      ctx.drawImage(handSprite, Math.round(px) - handSprite.ox, Math.round(barY) - handSprite.oy);
      ctx.restore();
      // the puppet below, dancing on three threads
      var feetY = barY + S.h * 0.55 + bob * 3;
      var fx = px + Math.sin(t * 1.4) * 5;
      var tops = [[ends[0], ends[1]], [px, barY + 4], [ends[2], ends[3]]];
      ctx.fillStyle = INK;
      var pf = Math.floor(t * 8);
      for (var i = 0; i < 3; i++) {
        var pk = SS.hexerHook(pf, i, 125);
        SS.line(ctx, tops[i][0], tops[i][1], fx + pk[0], feetY + pk[1]);
        knot(fx + pk[0], feetY + pk[1]);
      }
      fig('hexer', pf, fx, feetY, { flip: true, foot: 167, blur: blur, scale: 1 + blur * 0.05 });
    }

    // scene 3: the lamp goes out; strings come down looking for a back
    var grow = kf(P, [[3.15, 0], [3.95, 1]]);
    var tendrilA = kf(P, [[3.1, 0], [3.2, 1], [4.05, 1], [4.35, 0]]);
    if (grow > 0.01 && tendrilA > 0.01) {
      ctx.globalAlpha = tendrilA;
      var n = S.narrow ? 6 : 9;
      for (var s = 0; s < n; s++) {
        var h = (0.35 + 0.45 * ((s * 37) % 11) / 11) * S.h * grow;
        var x = S.x0 + S.w * (0.06 + s * (0.88 / (n - 1)));
        var pts = [];
        for (var j = 0; j <= 10; j++) {
          var v = j / 10;
          pts.push(x + Math.sin(t * 0.9 + s * 1.7 + v * 2) * 6 * v * v, S.y0 - 2 + h * v);
        }
        ctx.fillStyle = '#B8332E';
        SS.polyline(ctx, pts);
        var tx = pts[pts.length - 2], ty = pts[pts.length - 1];
        ctx.fillRect(Math.round(tx) - 1, Math.round(ty), 1, 2);
        ctx.fillRect(Math.round(tx), Math.round(ty) + 2, 2, 1);
      }
      ctx.globalAlpha = 1;
    }

    // scene 4: everything in the land dances on a string
    if (P > 3.8 && P < 5.1) {
      var ps = (P - 3.85) / 1.2;
      var cast = [
        ['hexer', 0, floor - S.h * 0.12, 167, true, 8, 1],
        ['eye', 0.28, S.y0 + S.h * 0.48, 92, true, 10, 2],
        ['warden', 0.54, floor - 4, 97, true, 9, 2],
        ['worm', 0.8, floor - 1, 58, true, 9, 2]
      ];
      var pk = S.narrow ? 0.5 : 1;
      for (var m = 0; m < cast.length; m++) {
        var cm = cast[m];
        var ux = 1.15 + cm[1] - ps * 2.2;
        if (ux < -0.25 || ux > 1.25) continue;
        var mx = u(ux), my = cm[2] + Math.sin(t * 3 + m * 1.9) * 4 - Math.abs(Math.sin(t * 2.4 + m)) * 5;
        ctx.fillStyle = '#B8332E';
        var sc = Math.max(1, Math.round(cm[6] * pk));
        var nf = SHEET[cm[0]][1], ff = ((Math.floor(t * cm[5]) + m) % nf + nf) % nf;
        var half = SHEET[cm[0]][0] / 2, dir = cm[4] ? -1 : 1;
        // every member of the cast hangs on its own strings, tied where the
        // body is in this very frame: one for the eye, two for the worm, three
        // for the hooded ones
        var ties = cm[0] === 'eye' ? [1] : cm[0] === 'worm' ? [0, 2] : [0, 1, 2];
        for (var ti = 0; ti < ties.length; ti++) {
          var hx, hy;
          if (cm[0] === 'hexer') {
            var hk = SS.hexerHook(ff, ties[ti], 125);
            hx = mx + hk[0] * sc; hy = my + hk[1] * sc;
          } else {
            var ap = ANCH[cm[0]] ? ANCH[cm[0]][ff][ties[ti]] : [half, cm[3] - 30];
            hx = mx + dir * (ap[0] - half) * sc; hy = my + (ap[1] - cm[3]) * sc;
          }
          var topX = hx + (ties[ti] - 1) * 4 * sc + Math.sin(t + m + ti) * 3;
          SS.line(ctx, topX, S.y0 - 2, hx, hy);
          knot(hx, hy);
        }
        fig(cm[0], Math.floor(t * cm[5]) + m, mx, my, { flip: cm[4], foot: cm[3], scale: sc });
      }
    }

    // scenes 5 to 6: the camp, the blade, and the one who picks it up
    var keep = kf(P, [[6.4, 1], [6.6, 0]]);   // picked up when the Pahlawan reaches it
    if (camp > 0.01 && keep > 0.01) {
      ctx.globalAlpha = Math.min(1, camp * 1.4) * keep;
      ctx.drawImage(swordSprite, Math.round(u(0.37)) - 8, floor - 50);
      ctx.globalAlpha = 1;
    }
    var kx = kf(P, [[5.9, -0.08], [6.55, 0.41]]);
    if (P > 5.85) {
      var moving = P < 6.55;
      fig(moving ? 'run' : 'hero', Math.floor(t * (moving ? 12 : 10)), u(kx), floor + 2, { scale: S.narrow ? 1 : 2, foot: 114 });
    }
    var fore = kf(P, [[6.15, -1], [6.8, 0]]);
    if (P > 6.1) {
      var ex = u(0.8), ey = floor - S.h * 0.16 + fore * S.h * 0.8 + bob * 3;
      ctx.fillStyle = '#B8332E';
      var ef = Math.floor(t * 8);
      for (var fh = 0; fh < 3; fh++) {
        var ek = SS.hexerHook(ef, fh, 125);
        var kx2 = ex + ek[0] * 1.25, ky2 = ey + ek[1] * 1.25;
        SS.line(ctx, kx2 + (fh - 1) * 6, S.y0 - 2, kx2, ky2);
        knot(kx2, ky2);
      }
      fig('hexer', ef, ex, ey, { flip: true, foot: 167, blur: 1.6, scale: 1.25, alpha: 0.85 });
    }

    // scene 0: the audience in front of the screen
    var aud = kf(P, [[0, 0], [0.85, 0], [1.3, 1]]);
    if (aud < 1) {
      ctx.save();
      if (hasFilter) ctx.filter = 'blur(1.5px)';
      ctx.fillStyle = '#07090f';
      var ay = S.y1 + 4 + aud * S.h * 0.6;
      var heads = S.narrow ? [0.12, 0.42, 0.72, 0.95] : [0.06, 0.22, 0.37, 0.55, 0.7, 0.86, 0.98];
      for (var a = 0; a < heads.length; a++) {
        var hxp = u(heads[a]), sz = 1 + ((a * 5) % 3) * 0.12;
        ctx.beginPath(); ctx.ellipse(hxp, ay - 30 * sz, 11 * sz, 13 * sz, 0, 0, Math.PI * 2); ctx.fill();
        ctx.beginPath(); ctx.ellipse(hxp, ay + 4, 30 * sz, 22 * sz, 0, Math.PI, 0); ctx.fill();
      }
      ctx.restore();
    }
    ctx.restore();

    // ---- in front of the screen: the lamp, the frame, the trunk, the fire
    // blencong: the oil lamp hanging before the screen
    if (lampOn > 0.01 || P < 3.6) {
      var lx = S.x0 + S.w * 0.5, ly = S.y0 + Math.round(S.h * 0.1);
      ctx.fillStyle = '#05060b';
      SS.line(ctx, lx, 0, lx, ly - 3);
      ctx.fillRect(lx - 6, ly - 2, 12, 3); ctx.fillRect(lx - 4, ly + 1, 8, 2); ctx.fillRect(lx + 5, ly - 4, 4, 2);
      if (lampOn > 0.01) {
        lampFire.heat = lampOn;
        ctx.drawImage(lampFire.c, lx + 4, ly - 15);
        ctx.globalCompositeOperation = 'lighter';
        var lg = ctx.createRadialGradient(lx + 7, ly - 6, 1, lx + 7, ly - 6, 26 * fl);
        lg.addColorStop(0, 'rgba(255,217,160,' + (0.5 * lampOn).toFixed(3) + ')'); lg.addColorStop(1, 'rgba(240,160,75,0)');
        ctx.fillStyle = lg; ctx.fillRect(lx - 30, ly - 40, 70, 70);
        ctx.globalCompositeOperation = 'source-over';
      } else if (P < 3.6) {
        // smoke from the wick after it goes out
        ctx.globalAlpha = Math.max(0, 1 - (P - 3.25) / 0.35) * 0.6;
        ctx.fillStyle = '#626981';
        for (var sm = 0; sm < 6; sm++) ctx.fillRect(Math.round(lx + 7 + Math.sin(t * 2 + sm) * 2), ly - 6 - sm * 4 - Math.round((t * 8) % 4), 1, 2);
        ctx.globalAlpha = 1;
      }
    }
    // frame of the screen
    ctx.fillStyle = '#140d0a';
    ctx.fillRect(S.x0 - 4, S.y0 - 8, 4, S.h + 8);
    ctx.fillRect(S.x1, S.y0 - 8, 4, S.h + 8);
    ctx.fillRect(S.x0 - 10, S.y0 - 8, S.w + 20, 4);
    ctx.fillStyle = 'rgba(122,50,26,' + (0.3 + 0.7 * Math.max(light, camp)).toFixed(3) + ')';
    ctx.fillRect(S.x0 - 10, S.y0 - 5, S.w + 20, 1);
    // the banana trunk the puppets are pushed into
    ctx.fillStyle = '#21140d'; ctx.fillRect(S.x0 - 10, S.y1, S.w + 20, 8);
    ctx.fillStyle = '#5c3a2a'; ctx.fillRect(S.x0 - 10, S.y1, S.w + 20, 1);
    ctx.fillStyle = '#140c08';
    for (var b = S.x0 - 6; b < S.x1 + 8; b += 9) ctx.fillRect(b, S.y1 + 3 + (b % 2), 4, 1);

    // camp fire on the trunk
    if (camp > 0.01) {
      campFire.heat = camp;
      ctx.fillStyle = '#1a100c';
      SS.line(ctx, campX - 9, S.y1 + 1, campX + 8, S.y1 - 3); SS.line(ctx, campX - 8, S.y1 - 3, campX + 9, S.y1 + 1);
      ctx.drawImage(campFire.c, Math.round(campX) - 7, S.y1 - 24);
      embers.draw(ctx, 0);
    }
  }

  function update(dt, t) {
    lampFire.update(dt);
    if (P > 4.8) {
      campFire.update(dt);
      emitAcc += dt * 12;
      while (emitAcc > 1) { embers.spawn(u(0.3), S.y1 - 12, 8); emitAcc -= 1; }
    }
    embers.update(dt, t);
  }

  function readScroll() {
    var r = story.getBoundingClientRect();
    var span = r.height - window.innerHeight;
    var p = span > 0 ? Math.min(1, Math.max(0, -r.top / span)) : 1;
    P = Math.min(6.999, p * 7);
    var li = Math.min(lines.length - 1, Math.floor(P));
    if (li !== shownLine) {
      shownLine = li;
      lines.forEach(function (el, i) { el.classList.toggle('is-on', i === li); });
    }
  }

  function frame(now) {
    raf = 0;
    if (!running) return;
    var dt = Math.min(0.05, (now - last) / 1000 || 0);
    last = now;
    var t = (now - t0) / 1000;
    readScroll();
    update(dt, t);
    draw(t);
    raf = window.requestAnimationFrame(frame);
  }

  function still() {
    // reduced motion: the last tableau, settled
    P = 6.95;
    lampFire.warm(20); campFire.heat = 1; campFire.warm(40);
    embers.list = [];
    var er = SS.rng(77);
    for (var i = 0; i < 14; i++) embers.list.push({ x: u(0.3) + (er() - 0.5) * 24, y: S.y1 - 16 - er() * S.h * 0.6, vx: 0, vy: 0, age: er() * 1.4, life: 2.4, ph: 0 });
    draw(1.2);
  }

  function setMode() {
    var live = !reduced.matches;
    story.classList.toggle('story--live', live);
    lines.forEach(function (el) { el.classList.remove('is-on'); });
    shownLine = -1;
    if (!img || !layout()) return;
    if (live) { readScroll(); draw((performance.now() - t0) / 1000); } else still();
    setRunning();
  }

  function setRunning() {
    var want = !!img && visible && !reduced.matches && !document.hidden && story.classList.contains('story--live');
    if (want && !running) { running = true; last = performance.now(); if (!raf) raf = window.requestAnimationFrame(frame); }
    else if (!want && running) { running = false; if (raf) { window.cancelAnimationFrame(raf); raf = 0; } }
  }

  // Images load only when the section comes near, to keep the first load light.
  function start() {
    SS.loadAll(files).then(function (loaded) {
      img = loaded;
      Object.keys(img).forEach(function (k) { sil[k] = SS.silhouette(img[k], INK); });
      ['warden', 'worm', 'eye'].forEach(function (k) { ANCH[k] = SS.anchors(img[k], SHEET[k][0], SHEET[k][1]); });
      handSprite = SS.silhouette(SS.hand({ arm: 26 }), INK);
      swordSprite = makeSword();
      t0 = performance.now();
      setMode();
      canvas.classList.add('is-ready');
      window.addEventListener('resize', function () { if (layout()) { if (reduced.matches) still(); else draw((performance.now() - t0) / 1000); } });
      if (reduced.addEventListener) reduced.addEventListener('change', setMode);
      document.addEventListener('visibilitychange', setRunning);
    }).catch(function () { canvas.classList.add('is-failed'); });
  }

  story.classList.toggle('story--live', !reduced.matches);
  if ('IntersectionObserver' in window) {
    var began = false;
    new IntersectionObserver(function (e) {
      visible = e[0].isIntersecting;
      if (visible && !began) { began = true; start(); }
      setRunning();
    }, { rootMargin: '300px 0px' }).observe(story);
  } else { visible = true; start(); }
})();
