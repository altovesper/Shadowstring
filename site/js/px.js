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

  // ----------------------------------------------------- the Puppeteer's hand
  // Drawn once with paths, then every pixel is snapped to fully opaque or
  // empty, so the shape has hard pixel edges like the sprites around it.
  // Origin of the returned sprite: the bottom of the handle at (16, 66).
  function hand() {
    var c = canvas(32, 68), g = c.getContext('2d', { willReadFrequently: true });
    g.fillStyle = '#100c18';
    g.beginPath(); g.moveTo(6, 0); g.lineTo(27, 0); g.lineTo(25, 41); g.lineTo(7, 43); g.closePath(); g.fill();
    var grad = g.createLinearGradient(0, 36, 0, 58);
    grad.addColorStop(0, '#3e3848'); grad.addColorStop(0.55, '#8b8190'); grad.addColorStop(1, '#cdbfae');
    g.fillStyle = grad;
    g.beginPath();
    if (g.roundRect) g.roundRect(5, 38, 22, 19, 5); else g.rect(5, 38, 22, 19);
    g.fill();
    g.beginPath(); g.ellipse(6, 47, 3.6, 6.4, -0.25, 0, Math.PI * 2); g.fill();
    var d = g.getImageData(0, 0, 32, 68), a = d.data, i;
    for (i = 3; i < a.length; i += 4) a[i] = a[i] >= 110 ? 255 : 0;
    g.putImageData(d, 0, 0);
    // finger creases and a lit underside (the light comes from below)
    g.fillStyle = '#4a4352';
    for (var f = 0; f < 3; f++) g.fillRect(11 + f * 5, 48, 1, 8);
    g.fillStyle = '#2a2433'; g.fillRect(8, 39, 18, 1);
    var e = g.getImageData(0, 0, 32, 68), b = e.data;
    var lit = [];
    for (var y = 0; y < 67; y++) {
      for (var x = 0; x < 32; x++) {
        var p = (y * 32 + x) * 4;
        if (!b[p + 3]) continue;
        if (!b[p + 32 * 4 + 3]) lit.push(x, y, y > 40 ? '#F0A04B' : '#7A321A');
        else if (x > 0 && !b[p - 4 + 3] && y > 30) lit.push(x, y, '#7A321A');
      }
    }
    for (i = 0; i < lit.length; i += 3) { g.fillStyle = lit[i + 2]; g.fillRect(lit[i], lit[i + 1], 1, 1); }
    // the handle of the control bar, held in the fist
    g.fillStyle = '#2b1c16'; g.fillRect(14, 54, 4, 14);
    g.fillStyle = '#7A321A'; g.fillRect(14, 54, 1, 14);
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

  window.SS = {
    load: load, loadAll: loadAll, canvas: canvas, silhouette: silhouette, rng: rng,
    line: line, polyline: polyline, kf: kf, flicker: flicker,
    Rope: Rope, Fire: Fire, Embers: Embers, hand: hand, bar: bar, ring: ring
  };
})();
