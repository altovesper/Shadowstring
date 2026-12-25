// Shared pieces for the two canvas scenes (hero and prologue): image
// loading, silhouette sheets, pixel lines, a verlet rope, a small pixel
// fire and the Puppeteer's hand. Everything is drawn at the game's own
// pixel scale and scaled up with nearest-neighbour sampling.
(function () {
  'use strict';

  var cache = {};
  function load(src) {
    if (!cache[src]) {
      cache[src] = new Promise(function (ok, fail) {
        var i = new Image();
        i.onload = function () { ok(i); };
        i.onerror = function () { fail(new Error(src)); };
        i.src = src;
      });
    }
    return cache[src];
  }
  function loadAll(map) {
    var keys = Object.keys(map);
    return Promise.all(keys.map(function (k) { return load(map[k]); })).then(function (list) {
      var out = {};
      keys.forEach(function (k, i) { out[k] = list[i]; });
      return out;
    });
  }

  function canvas(w, h) {
    var c = document.createElement('canvas');
    c.width = w; c.height = h;
    return c;
  }

  // A sprite sheet with every opaque pixel replaced by one colour: the
  // shadow a puppet throws on the lit screen.
  function silhouette(img, color) {
    var c = canvas(img.width, img.height);
    var g = c.getContext('2d');
    g.drawImage(img, 0, 0);
    g.globalCompositeOperation = 'source-in';
    g.fillStyle = color;
    g.fillRect(0, 0, c.width, c.height);
    c.ox = img.ox; c.oy = img.oy;
    return c;
  }

  // Seeded random, so the first frame is the same on every load.
  function rng(seed) {
    var s = seed % 2147483647;
    if (s <= 0) s += 2147483646;
    return function () { s = (s * 16807) % 2147483647; return (s - 1) / 2147483646; };
  }

  // 1 px line stepped by hand: canvas strokes would blur on a pixel canvas.
  function line(g, x0, y0, x1, y1) {
    var n = Math.ceil(Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0)));
    for (var i = 0; i <= n; i++) {
      var k = n ? i / n : 0;
      g.fillRect(Math.round(x0 + (x1 - x0) * k), Math.round(y0 + (y1 - y0) * k), 1, 1);
    }
  }
  function polyline(g, pts) {
    for (var i = 0; i + 3 < pts.length; i += 2) line(g, pts[i], pts[i + 1], pts[i + 2], pts[i + 3]);
  }

  // Piecewise linear keyframes with smoothstep easing between keys.
  function kf(p, keys) {
    if (p <= keys[0][0]) return keys[0][1];
    for (var i = 1; i < keys.length; i++) {
      if (p <= keys[i][0]) {
        var a = keys[i - 1], b = keys[i];
        var t = (p - a[0]) / (b[0] - a[0]);
        t = t * t * (3 - 2 * t);
        return a[1] + (b[1] - a[1]) * t;
      }
    }
    return keys[keys.length - 1][1];
  }

  // Lamp flicker around 1.0, about 7 to 11 Hz and +-6 %, as in
  // docs/ART_DIRECTION.md 6.4.
  function flicker(t, ph) {
    ph = ph || 0;
    return 1 + 0.03 * Math.sin(t * 45.9 + ph) + 0.022 * Math.sin(t * 68.5 + ph * 1.7) + 0.012 * Math.sin(t * 13.1 + ph * 0.3);
  }

  // ------------------------------------------------------------- verlet rope
  // Both ends are pinned; the middle points carry momentum, so a string
  // keeps swinging after the hand that holds it moves.
  function Rope(n) {
    this.n = n;
    this.x = new Float32Array(n); this.y = new Float32Array(n);
    this.px = new Float32Array(n); this.py = new Float32Array(n);
    this.ready = false;
  }
  Rope.prototype.step = function (ax, ay, bx, by, dt, wind) {
    var n = this.n, x = this.x, y = this.y, px = this.px, py = this.py, i;
    if (!this.ready) {
      for (i = 0; i < n; i++) {
        x[i] = px[i] = ax + (bx - ax) * i / (n - 1);
        y[i] = py[i] = ay + (by - ay) * i / (n - 1);
      }
      this.ready = true;
    }
    var dd = dt * dt;
    for (i = 1; i < n - 1; i++) {
      var vx = (x[i] - px[i]) * 0.985, vy = (y[i] - py[i]) * 0.985;
      px[i] = x[i]; py[i] = y[i];
      x[i] += vx + (wind || 0) * dd;
      y[i] += vy + 60 * dd;
    }
    x[0] = ax; y[0] = ay; x[n - 1] = bx; y[n - 1] = by;
    var rest = Math.sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay)) * 1.004 / (n - 1);
    for (var it = 0; it < 8; it++) {
      for (i = 0; i < n - 1; i++) {
        var dx = x[i + 1] - x[i], dy = y[i + 1] - y[i];
        var d = Math.sqrt(dx * dx + dy * dy) || 0.0001;
        var f = (d - rest) / d;
        if (i === 0) { x[1] -= dx * f; y[1] -= dy * f; }
        else if (i + 1 === n - 1) { x[i] += dx * f; y[i] += dy * f; }
        else { x[i] += dx * f * 0.5; y[i] += dy * f * 0.5; x[i + 1] -= dx * f * 0.5; y[i + 1] -= dy * f * 0.5; }
      }
    }
  };
  Rope.prototype.draw = function (g, ox, oy, k, fx, fy) {
    // k and f project the rope from a light at (fx, fy) onto a screen
    // behind it; without them the rope is drawn where it is.
    for (var i = 0; i < this.n - 1; i++) {
      var x0 = this.x[i], y0 = this.y[i], x1 = this.x[i + 1], y1 = this.y[i + 1];
      if (k) { x0 = fx + (x0 - fx) * k; y0 = fy + (y0 - fy) * k; x1 = fx + (x1 - fx) * k; y1 = fy + (y1 - fy) * k; }
      line(g, x0 + ox, y0 + oy, x1 + ox, y1 + oy);
    }
  };

  // -------------------------------------------------------------- pixel fire
  // The classic spreading-fire automaton on a tiny buffer, coloured with the
  // ember ramp from the palette (no crimson: that colour is kept for strings).
  var STOPS = [[0, 0, 0, 0, 0], [4, 38, 17, 12, 150], [10, 122, 50, 26, 255], [20, 240, 160, 75, 255], [30, 255, 217, 160, 255], [36, 255, 244, 222, 255]];
  var RAMP = (function () {
    var out = [];
    for (var v = 0; v <= 36; v++) {
      var j = 0;
      while (j < STOPS.length - 2 && v > STOPS[j + 1][0]) j++;
      var a = STOPS[j], b = STOPS[j + 1], t = (v - a[0]) / (b[0] - a[0]);
      out.push([0, 1, 2, 3].map(function (c) { return Math.round(a[c + 1] + (b[c + 1] - a[c + 1]) * t); }));
    }
    return out;
  })();
  function Fire(w, h, seed) {
    this.w = w; this.h = h;
    this.v = new Uint8Array(w * h);
    this.c = canvas(w, h);
    this.g = this.c.getContext('2d');
    this.img = this.g.createImageData(w, h);
    this.heat = 1;
    this.r = rng(seed || 7);
    this.acc = 0;
  }
  Fire.prototype.tick = function () {
    var w = this.w, h = this.h, v = this.v, r = this.r, x, y;
    for (x = 0; x < w; x++) {
      var edge = 1 - Math.abs(x - (w - 1) / 2) / (w / 2);
      var hot = this.heat * Math.pow(Math.max(0, edge), 0.6);
      v[(h - 1) * w + x] = Math.round(36 * hot * (0.72 + 0.28 * r()));
    }
    for (y = 1; y < h; y++) {
      for (x = 0; x < w; x++) {
        var src = y * w + x, p = v[src];
        if (!p) { v[src - w] = 0; continue; }
        var k = (r() * 3) | 0;
        var dst = src - w - k + 1;
        if (dst < 0 || dst >= w * h) continue;
        var dec = (r() * 3.2) | 0;
        v[dst] = p > dec ? p - dec : 0;
      }
    }
  };
  Fire.prototype.update = function (dt) {
    this.acc += dt;
    var n = 0;
    while (this.acc > 1 / 30 && n < 3) { this.tick(); this.acc -= 1 / 30; n++; }
    if (n) this.paint();
  };
  Fire.prototype.paint = function () {
    var d = this.img.data, v = this.v;
    for (var i = 0; i < v.length; i++) {
      var c = RAMP[v[i]];
      d[i * 4] = c[0]; d[i * 4 + 1] = c[1]; d[i * 4 + 2] = c[2]; d[i * 4 + 3] = c[3];
    }
    this.g.putImageData(this.img, 0, 0);
  };
  Fire.prototype.warm = function (n) { for (var i = 0; i < n; i++) this.tick(); this.paint(); };

  // ------------------------------------------------------------ drawn flame
  // A campfire flame built column by column from nested tongues: a dark rim,
  // an ember body, a lamp-coloured heart and a white core. The shape moves in
  // steps of 1/12 s like hand-drawn sprite frames, so it stays crisp.
  var FLAME = [['#7A321A', 1.0, 1.0], ['#F0A04B', 0.86, 0.9], ['#FFD9A0', 0.56, 0.62], ['#FFF4DE', 0.3, 0.34]];
  function flame(g, cx, by, hw, hh, t, heat) {
    var tq = Math.floor(t * 12) / 12;
    cx = Math.round(cx); by = Math.round(by);
    for (var l = 0; l < FLAME.length; l++) {
      var L = FLAME[l], w = Math.round(hw * L[1]), lift = l ? 0 : 1;
      g.fillStyle = L[0];
      for (var x = -w; x <= w; x++) {
        var u = x / (w + 0.5);
        var env = Math.pow(Math.max(0, 1 - u * u), 0.9);
        var n = 0.5 * Math.sin(x * 0.95 + tq * 9.3 + l) + 0.35 * Math.sin(x * 0.41 - tq * 6.1) + 0.15 * Math.sin(tq * 17 + x * 2.3);
        var h = Math.round(hh * L[2] * heat * env * (0.72 + 0.28 * n)) + lift;
        if (h > 0) g.fillRect(cx + x, by - h, 1, h);
        // a tongue tip breaking off above the outer flame
        if (l === 1 && n > 0.62 && h > 6) g.fillRect(cx + x, by - h - 3 - Math.round(n * 2), 1, 2);
      }
    }
  }

  // ------------------------------------------------------------------ embers
  function Embers(max, seed) { this.max = max; this.list = []; this.r = rng(seed || 3); }
  Embers.prototype.spawn = function (x, y, spread) {
    var r = this.r;
    if (this.list.length >= this.max) return;
    this.list.push({ x: x + (r() - 0.5) * spread, y: y, vx: (r() - 0.5) * 6, vy: -(14 + r() * 22), age: 0, life: 1.4 + r() * 2.2, ph: r() * 6.28 });
  };
  Embers.prototype.update = function (dt, t) {
    var l = this.list;
    for (var i = l.length - 1; i >= 0; i--) {
      var e = l[i];
      e.age += dt;
      if (e.age > e.life) { l.splice(i, 1); continue; }
      e.x += (e.vx + Math.sin(t * 2.1 + e.ph) * 5) * dt;
      e.y += e.vy * dt;
      e.vy *= 0.995;
    }
  };
  Embers.prototype.draw = function (g, ox) {
    var l = this.list;
    for (var i = 0; i < l.length; i++) {
      var e = l[i], k = e.age / e.life;
      g.globalAlpha = k < 0.1 ? k * 10 : 1 - Math.max(0, k - 0.55) / 0.45;
      g.fillStyle = k < 0.25 ? '#FFD9A0' : k < 0.6 ? '#F0A04B' : '#7A321A';
      g.fillRect(Math.round(e.x + (ox || 0)), Math.round(e.y), 1, 1);
    }
    g.globalAlpha = 1;
  };

  // ----------------------------------------------------- the Puppeteer's arm
  // A long dark sleeve reaching down from above, a bare bony wrist, and a
  // hand whose four fingers close over the middle of the control bar. Parts
  // are drawn with paths, snapped to hard pixels, then shaded by part: the
  // light comes from below (fire and lamp), so undersides and fingertips
  // catch it and the back of the hand stays dark.
  // c.ox, c.oy: where the middle of the control bar sits in the sprite.
  // opts.arm: how far the sleeve reaches up above the wrist.
  function hand(opts) {
    var arm = (opts && opts.arm) || 150;
    var W = 62, H = arm + 44, X = 20, Y = arm;      // X, Y: top of the wrist
    var c = canvas(W, H), g = c.getContext('2d', { willReadFrequently: true });
    var part = new Int8Array(W * H).fill(-1);
    var SLEEVE = 7, FORE = 6, PALM = 0, THUMB = 1;
    function stamp(k, fn) {
      g.clearRect(0, 0, W, H);
      g.fillStyle = g.strokeStyle = '#fff';
      g.lineCap = 'round'; g.lineJoin = 'round';
      g.beginPath(); fn(); 
      var d = g.getImageData(0, 0, W, H).data;
      for (var i = 0; i < part.length; i++) if (d[i * 4 + 3] >= 110) part[i] = k;
    }
    function poly(pts) {
      g.moveTo(X + pts[0], Y + pts[1]);
      for (var i = 2; i < pts.length; i += 2) g.lineTo(X + pts[i], Y + pts[i + 1]);
      g.closePath(); g.fill();
    }
    function stroke(pts, w) {
      g.lineWidth = w;
      g.moveTo(X + pts[0], Y + pts[1]);
      for (var i = 2; i < pts.length; i += 2) g.lineTo(X + pts[i], Y + pts[i + 1]);
      g.stroke();
    }
    var lean = 0.17, top = -arm - 2, tx = 3 + arm * lean;
    // bare forearm, thin, leaning up and to the right into the sleeve
    stamp(FORE, function () { poly([-3, 1, 4, 1, 9, -22, 1, -22]); });
    // the sleeve, wide at the cuff with a ragged hem
    stamp(SLEEVE, function () {
      poly([-7, -11, -4, -15, -1, -10, 3, -14, 6, -9, 10, -13, 13, -10, 15, -17,
            tx + 9, top, tx - 9, top, -6, -20]);
    });
    // back of the hand, narrow at the wrist and wide across the knuckles
    stamp(PALM, function () { poly([-3, -1, 4, -1, 6, 5, 11, 10, 12, 17, 9, 19, 3, 20, -3, 20, -9, 19, -12, 17, -10, 10, -5, 4]); });
    stamp(THUMB, function () { stroke([-8, 8, -15, 14, -17, 22, -15, 29, -12, 32], 3.4); });
    // four long fingers from the knuckles, curling over the bar
    // [knuckle x, y, middle joint x, y, last joint x, y, tip x, y]
    var F = [[-8.5, 18, -10, 27, -9.5, 35, -11, 39.5], [-3, 19, -3.5, 28.5, -3, 36, -4.5, 40.5],
             [2.5, 19, 3, 28, 3.5, 35.5, 2, 40], [8, 17.5, 10, 25.5, 10.5, 32.5, 9, 36.5]];
    F.forEach(function (f, i) { stamp(2 + i, function () { stroke(f, 3.4); }); });

    // shade every pixel by its part
    var SKIN = ['#1d1724', '#271f2c', '#352a35', '#4a3a3e', '#62494a', '#7d5f58'];
    var img = g.createImageData(W, H), a = img.data;
    function at(x, y) { return x < 0 || y < 0 || x >= W || y >= H ? -1 : part[y * W + x]; }
    function put(x, y, hex) {
      var p = (y * W + x) * 4;
      a[p] = parseInt(hex.slice(1, 3), 16); a[p + 1] = parseInt(hex.slice(3, 5), 16);
      a[p + 2] = parseInt(hex.slice(5, 7), 16); a[p + 3] = 255;
    }
    for (var y = 0; y < H; y++) {
      for (var x = 0; x < W; x++) {
        var k = at(x, y);
        if (k < 0) continue;
        var ly = y - Y, below = at(x, y + 1), left = at(x - 1, y);
        if (k === SLEEVE) {
          var col = '#0e0a13';
          // folds running up the sleeve
          var fx = x - (X + (ly + 12) * -lean);
          if (ly < -16 && (((fx | 0) % 7 + 7) % 7 === 0)) col = '#19121f';
          if (left < 0 || at(x - 1, y) !== SLEEVE) col = '#5a2a1a';
          else if (at(x - 2, y) < 0) col = '#2a1820';
          if (at(x + 1, y) < 0) col = '#241a2c';
          if (ly > -20 && below !== SLEEVE) col = '#7A321A';
          else if (ly > -22 && at(x, y + 2) !== SLEEVE) col = '#3a1a14';
          put(x, y, col);
          continue;
        }
        var s = Math.max(0, Math.min(5, Math.floor((ly + 16) / 10)));
        var col2 = SKIN[s];
        // a dark seam where one finger lies against the next
        if (k >= THUMB && left >= 0 && left !== k && left !== SLEEVE && left !== FORE && !(left === PALM && k === THUMB)) col2 = '#120d16';
        if (left < 0 && ly > 6) col2 = '#5a2a1a';
        // undersides lit from below
        if (below < 0 || below === SLEEVE) col2 = ly > 34 ? '#FFD9A0' : ly > 16 && k === PALM ? '#F0A04B' : ly > 28 ? '#c0703a' : col2;
        else if ((at(x, y + 2) < 0) && ly > 33) col2 = '#9a5232';
        put(x, y, col2);
      }
    }
    // knuckles and finger joints: the bones show through
    F.forEach(function (f) {
      var kx = Math.round(X + f[0]), ky = Math.round(Y + f[1]);
      put(kx, ky - 1, '#8a7268'); put(kx, ky, '#5e4a4a');
      put(Math.round(X + f[2]), Math.round(Y + f[3]), '#8a6e64'); put(Math.round(X + f[2]), Math.round(Y + f[3]) + 1, '#271f2c');
      put(Math.round(X + f[4]), Math.round(Y + f[5]), '#9a7a6a');
    });
    // tendons from the wrist to the first and third knuckles
    [[-1, -9], [2, 2]].forEach(function (tdn) {
      for (var yy = 3; yy < 16; yy++) {
        var xx = Math.round(X + tdn[0] + (tdn[1] - tdn[0]) * (yy - 3) / 13);
        if (part[(Y + yy) * W + xx] === PALM) put(xx, Y + yy, '#3f3441');
      }
    });
    // the wrist bone
    put(X + 3, Y + 1, '#4e424a'); put(X + 4, Y + 2, '#4e424a');
    g.putImageData(img, 0, 0);
    c.ox = X - 3; c.oy = Y + 36;
    return c;
  }

  // The control bar the strings hang from: a stepped 3 px beam with an eye
  // ring at each end (the same shape as the dividers on the page).
  function bar(g, cx, cy, half, tilt, mono) {
    var dx = Math.cos(tilt) * half, dy = Math.sin(tilt) * half;
    g.fillStyle = mono || '#2b1c16';
    for (var o = -1; o <= 1; o++) line(g, cx - dx, cy - dy + o, cx + dx, cy + dy + o);
    g.fillStyle = mono || '#7A321A';
    line(g, cx - dx, cy - dy + 2, cx + dx, cy + dy + 2);
    g.fillStyle = mono || '#B8332E';
    ring(g, cx - dx, cy - dy); ring(g, cx + dx, cy + dy);
    return [cx - dx, cy - dy + 3, cx + dx, cy + dy + 3];
  }
  function ring(g, x, y) {
    x = Math.round(x); y = Math.round(y);
    g.fillRect(x - 1, y - 2, 3, 1); g.fillRect(x - 1, y + 2, 3, 1);
    g.fillRect(x - 2, y - 1, 1, 3); g.fillRect(x + 2, y - 1, 1, 3);
  }

  // The Penenung's hooks for each idle frame, copied from the game's
  // src/entities/HexerHooks.hpp (made by tools/derive_boss_hooks.py from
  // the sprite sheet), so the page ties the threads where the game does:
  // [hand, hood, back], sprite pixels from the feet pivot (132, 167),
  // facing right. hexerHook() mirrors them for a puppet facing left that
  // is drawn with its sheet x `drawX` at the feet.
  var HEXER_IDLE = [
    [[10,-34],[-8,-51],[-16,-43]], [[10,-34],[-8,-50],[-16,-42]],
    [[10,-34],[-8,-49],[-16,-41]], [[10,-34],[-8,-49],[-16,-41]],
    [[10,-34],[-8,-49],[-16,-41]], [[10,-34],[-8,-50],[-16,-42]],
    [[10,-34],[-8,-51],[-16,-43]], [[10,-34],[-8,-51],[-16,-43]]
  ];
  function hexerHook(frame, i, drawX) {
    var p = HEXER_IDLE[((frame % 8) + 8) % 8][i];
    return [drawX - 132 - p[0], p[1]];
  }

  // Where strings tie on to any other sprite, found the way
  // tools/derive_boss_hooks.py does it for the Penenung: per frame, take the
  // largest solid blob (so sparks and dust are left out), then the top of
  // its outline at the centre and at a quarter of its width either side.
  // Returns, per frame, [[x, y] left, [x, y] centre, [x, y] right] in sheet
  // pixels of that frame.
  function anchors(img, fw, frames) {
    var fh = img.height, c = canvas(fw * frames, fh), g = c.getContext('2d', { willReadFrequently: true });
    g.drawImage(img, 0, 0);
    var all = g.getImageData(0, 0, fw * frames, fh).data, out = [];
    for (var f = 0; f < frames; f++) {
      var seen = new Uint8Array(fw * fh), best = null, bestN = 0;
      var solid = function (x, y) { return all[(y * fw * frames + f * fw + x) * 4 + 3] > 128; };
      for (var y0 = 0; y0 < fh; y0++) for (var x0 = 0; x0 < fw; x0++) {
        if (seen[y0 * fw + x0] || !solid(x0, y0)) continue;
        var stack = [x0, y0], comp = [];
        seen[y0 * fw + x0] = 1;
        while (stack.length) {
          var py = stack.pop(), px = stack.pop();
          comp.push(px, py);
          for (var dy = -1; dy <= 1; dy++) for (var dx = -1; dx <= 1; dx++) {
            var nx = px + dx, ny = py + dy;
            if (nx < 0 || ny < 0 || nx >= fw || ny >= fh || seen[ny * fw + nx] || !solid(nx, ny)) continue;
            seen[ny * fw + nx] = 1; stack.push(nx, ny);
          }
        }
        if (comp.length > bestN) { bestN = comp.length; best = comp; }
      }
      if (!best) { out.push([[fw / 2, fh / 2], [fw / 2, fh / 2], [fw / 2, fh / 2]]); continue; }
      var sx = 0, mn = fw, mx = 0, i;
      for (i = 0; i < best.length; i += 2) { sx += best[i]; mn = Math.min(mn, best[i]); mx = Math.max(mx, best[i]); }
      var cx = sx / (best.length / 2), w = mx - mn;
      var top = function (x) {
        var ty = fh, tx = Math.round(x);
        for (var k = 0; k < best.length; k += 2) if (Math.abs(best[k] - x) <= 1 && best[k + 1] < ty) { ty = best[k + 1]; tx = best[k]; }
        return [tx, ty];
      };
      out.push([top(cx - w * 0.28), top(cx), top(cx + w * 0.28)]);
    }
    return out;
  }

  window.SS = {
    anchors: anchors, hexerHook: hexerHook, HEXER_IDLE: HEXER_IDLE,
    load: load, loadAll: loadAll, canvas: canvas, silhouette: silhouette, rng: rng,
    line: line, polyline: polyline, kf: kf, flicker: flicker,
    Rope: Rope, Fire: Fire, flame: flame, Embers: Embers, hand: hand, bar: bar, ring: ring
  };
})();
