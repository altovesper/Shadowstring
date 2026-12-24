// Shadowstring landing: scroll parallax, the string demo, the layer viewer,
// the credits pager and the class diagram. No dependencies except Mermaid,
// which is loaded only when the diagram comes near the viewport.
(function () {
  'use strict';

  var reduced = window.matchMedia('(prefers-reduced-motion: reduce)');

  // ---------------------------------------------------------- hero parallax
  // Scrolling walks the camera into the forest: each layer slides sideways
  // by its depth factor and sinks a little, offsets rounded to whole pixels.
  var hero = document.querySelector('.hero');
  var layers = hero ? Array.prototype.slice.call(hero.querySelectorAll('[data-depth]')) : [];
  var ticking = false;

  function applyHero() {
    ticking = false;
    var y = Math.min(window.scrollY, hero.offsetHeight);
    layers.forEach(function (el) {
      var f = parseFloat(el.getAttribute('data-depth'));
      var x = Math.round(-y * f * 0.55);
      var dy = Math.round(y * (1 - Math.min(f, 1)) * 0.35);
      if (el.classList.contains('actors')) {
        el.style.transform = 'translate3d(' + x + 'px,' + dy + 'px,0)';
      } else {
        el.style.backgroundPositionX = x + 'px';
        el.style.transform = dy ? 'translate3d(0,' + dy + 'px,0)' : '';
      }
    });
  }
  function onScroll() {
    if (reduced.matches || ticking) return;
    ticking = true;
    window.requestAnimationFrame(applyHero);
  }
  function resetHero() {
    layers.forEach(function (el) { el.style.transform = ''; el.style.backgroundPositionX = ''; });
    if (!reduced.matches) applyHero();
  }
  if (hero) {
    window.addEventListener('scroll', onScroll, { passive: true });
    if (reduced.addEventListener) reduced.addEventListener('change', resetHero);
    resetHero();
  }

  // ------------------------------------------------------------ string demo
  var demo = document.querySelector('.kelir--demo');
  var cutBtn = document.querySelector('[data-cut]');
  var status = document.querySelector('[data-status]');
  var phaseNum = document.querySelector('[data-phase-num]');
  var lines = [
    'Tiga benang. Fase 1: tombak bayang dan lingkar duri.',
    'Benang pertama putus. Fase 2: Sang Penenung menghilang lalu menebas dari belakang.',
    'Benang kedua putus. Fase 3: Mata Terbang ikut turun, tergantung benang.',
    'Benang terakhir putus. Sang Penenung jatuh, Lesat didapat.'
  ];
  if (demo && cutBtn) {
    var phase = 0;
    var busy = false;
    cutBtn.addEventListener('click', function () {
      if (busy) return;
      if (phase === 3) {
        phase = 0;
        demo.querySelectorAll('.dstring').forEach(function (s) { s.classList.remove('cut'); });
        render();
        return;
      }
      var s = demo.querySelector('.dstring[data-i="' + phase + '"]');
      phase += 1;
      // Hit-stop: hold 150 ms (18 ticks) before anything moves.
      busy = true;
      if (!reduced.matches) demo.classList.add('flash');
      window.setTimeout(function () {
        demo.classList.remove('flash');
        if (s) s.classList.add('cut');
        render();
        busy = false;
      }, reduced.matches ? 0 : 150);
    });
  }
  function render() {
    demo.setAttribute('data-phase', String(phase));
    phaseNum.textContent = String(Math.min(phase + 1, 3));
    status.textContent = lines[phase];
    cutBtn.textContent = phase === 3 ? 'Gantung lagi' : 'Tebas benang';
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

  // ---------------------------------------------------------- credits pager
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

  // ---------------------------------------------------------- class diagram
  var diagram = document.querySelector('[data-diagram]');
  var src = document.querySelector('[data-diagram-src]');
  var MERMAID = 'https://cdn.jsdelivr.net/npm/mermaid@13.0.0/dist/mermaid.esm.min.mjs';
  function drawDiagram() {
    diagram.setAttribute('data-state', 'loading');
    import(MERMAID).then(function (mod) {
      var mermaid = mod.default;
      mermaid.initialize({
        startOnLoad: false,
        securityLevel: 'strict',
        theme: 'base',
        fontFamily: '"IBM Plex Mono", Consolas, monospace',
        themeVariables: {
          background: '#10142A',
          primaryColor: '#1A2038',
          primaryTextColor: '#E6DCC6',
          primaryBorderColor: '#626981',
          secondaryColor: '#10142A',
          tertiaryColor: '#10142A',
          lineColor: '#A8A296',
          textColor: '#E6DCC6',
          mainBkg: '#1A2038',
          classText: '#E6DCC6',
          fontSize: '13px'
        },
        class: { useMaxWidth: true }
      });
      return mermaid.render('class-diagram', src.textContent);
    }).then(function (out) {
      var holder = document.createElement('div');
      holder.className = 'diagram__svg';
      holder.innerHTML = out.svg;
      diagram.appendChild(holder);
      diagram.setAttribute('data-state', 'ready');
    }).catch(function () {
      diagram.setAttribute('data-state', 'error');
    });
  }
  if (diagram && src) {
    if ('IntersectionObserver' in window) {
      var io = new IntersectionObserver(function (entries) {
        if (entries.some(function (e) { return e.isIntersecting; })) {
          io.disconnect();
          drawDiagram();
        }
      }, { rootMargin: '600px 0px' });
      io.observe(diagram);
    } else {
      drawDiagram();
    }
  }
})();
