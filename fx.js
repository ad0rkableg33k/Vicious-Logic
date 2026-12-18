/* Vicious Logic: sparks + sound wave. Looks are in fx.css, behavior is here.
   Turns itself off for "reduce motion". */
(function () {
  'use strict';
  var reduce = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  var hero = document.querySelector('.hero');
  var logo = document.querySelector('.logo');
  var RED = '255,42,58';

  /* shared heartbeat: 0..1, spikes every 1.4s then fades. Wave and sparks both ride it. */
  function beatAt(ms) { return Math.exp(-((ms % 1400) / 1400) * 4); }

  function makeCanvas(className) {
    var c = document.createElement('canvas');
    c.setAttribute('aria-hidden', 'true');
    c.className = className;  // all styling lives in fx.css
    return c;
  }

  /* ---------- sound wave behind the logo ---------- */
  var wave, wctx, wW = 0, wH = 0, wDpr = 1, waveVisible = true;
  if (hero && logo) {
    wave = makeCanvas('fx-wave');
    wctx = wave.getContext('2d');
    hero.insertBefore(wave, hero.firstChild);
    var layoutWave = function () {
      var r = hero.getBoundingClientRect();
      wDpr = Math.min(window.devicePixelRatio || 1, 2);
      wW = document.documentElement.clientWidth;
      wH = logo.offsetHeight || 300;
      wave.style.left = (-r.left) + 'px';
      wave.style.top = logo.offsetTop + 'px';
      wave.style.width = wW + 'px';
      wave.style.height = wH + 'px';
      wave.width = Math.round(wW * wDpr);
      wave.height = Math.round(wH * wDpr);
      if (reduce) drawWave(0);
    };
    window.addEventListener('resize', layoutWave);
    logo.addEventListener('load', layoutWave);
    layoutWave();
    if ('IntersectionObserver' in window) {
      new IntersectionObserver(function (e) { waveVisible = e[0].isIntersecting; }).observe(hero);
    }
  }

  function drawWave(ms) {
    if (!wctx) return;
    var beat = reduce ? 0.55 : beatAt(ms), t = ms / 1000;
    wctx.setTransform(wDpr, 0, 0, wDpr, 0, 0);
    wctx.clearRect(0, 0, wW, wH);
    var cy = wH * 0.47, maxAmp = wH * 0.30 * (0.3 + 0.7 * beat);
    var layers = [
      { color: RED, alpha: 0.85, width: 2.2, blur: 14, speed: 3.1, k: 0.018 },
      { color: '216,218,222', alpha: 0.28, width: 1, blur: 0, speed: -2.2, k: 0.027 }
    ];
    wctx.lineJoin = 'round';
    layers.forEach(function (L) {
      wctx.beginPath();
      for (var x = 0; x <= wW; x += 3) {
        var u = x / wW;
        var env = Math.pow(Math.sin(Math.PI * u), 1.6);          // fades to flat at both screen edges
        var y = cy + maxAmp * env * (
          Math.sin(x * L.k + t * L.speed) * 0.55 +
          Math.sin(x * L.k * 2.3 - t * L.speed * 1.4) * 0.3 +
          Math.sin(x * L.k * 5.1 + t * L.speed * 2.1) * 0.15);
        if (x === 0) wctx.moveTo(x, y); else wctx.lineTo(x, y);
      }
      wctx.strokeStyle = 'rgba(' + L.color + ',' + L.alpha + ')';
      wctx.lineWidth = L.width;
      wctx.shadowColor = 'rgba(' + RED + ',.9)';
      wctx.shadowBlur = L.blur;
      wctx.stroke();
    });
    wctx.shadowBlur = 0;
  }

  /* ---------- reduced motion: still logo, still wave, no sparks ---------- */
  if (reduce) {
    if (logo) logo.src = 'assets/logo.png';
    return;
  }

  /* ---------- floating sparks ---------- */
  var sparks = makeCanvas('fx-sparks');
  var sctx = sparks.getContext('2d');
  document.body.appendChild(sparks);
  var sW = 0, sH = 0, sDpr = 1, P = [];
  var COUNT = window.innerWidth < 600 ? 28 : 55;
  var PALETTE = ['255,106,42', '255,106,42', '255,106,42', RED, RED, '255,200,140'];

  function spawn(p, anywhere) {
    p.x = Math.random() * sW;
    p.y = anywhere ? Math.random() * sH : sH + 10;
    p.vy = -(18 + Math.random() * 55);
    p.vx = (Math.random() - 0.5) * 14;
    p.r = 0.6 + Math.random() * 1.7;
    p.a = 0.35 + Math.random() * 0.5;
    p.ph = Math.random() * 6.28;
    p.tw = 2 + Math.random() * 5;
    p.sw = 6 + Math.random() * 18;
    p.c = PALETTE[(Math.random() * PALETTE.length) | 0];
    return p;
  }
  function sizeSparks() {
    sDpr = Math.min(window.devicePixelRatio || 1, 1.5);
    sW = window.innerWidth; sH = window.innerHeight;
    sparks.width = Math.round(sW * sDpr); sparks.height = Math.round(sH * sDpr);
  }
  sizeSparks();
  for (var i = 0; i < COUNT; i++) P.push(spawn({}, true));
  var rt; window.addEventListener('resize', function () { clearTimeout(rt); rt = setTimeout(sizeSparks, 150); });

  var last = performance.now();
  function frame(now) {
    var dt = Math.min((now - last) / 1000, 0.05); last = now;
    var beat = beatAt(now), t = now / 1000;

    sctx.setTransform(sDpr, 0, 0, sDpr, 0, 0);
    sctx.clearRect(0, 0, sW, sH);
    for (var i = 0; i < P.length; i++) {
      var p = P[i];
      p.y += p.vy * dt * (1 + beat * 0.8);
      p.x += (p.vx + Math.sin(t * 0.9 + p.ph) * p.sw) * dt;
      if (p.y < -10 || p.x < -20 || p.x > sW + 20) spawn(p, false);
      var a = p.a * (0.55 + 0.45 * Math.sin(t * p.tw + p.ph)) * (0.7 + 0.6 * beat);
      sctx.fillStyle = 'rgba(' + p.c + ',' + (a * 0.14) + ')';
      sctx.beginPath(); sctx.arc(p.x, p.y, p.r * 3.2, 0, 6.2832); sctx.fill();   // soft glow
      sctx.fillStyle = 'rgba(' + p.c + ',' + a + ')';
      sctx.beginPath(); sctx.arc(p.x, p.y, p.r, 0, 6.2832); sctx.fill();         // hot core
    }
    if (waveVisible) drawWave(now);
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
})();
