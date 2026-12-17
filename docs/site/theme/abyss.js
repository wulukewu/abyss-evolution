/*
 * Abyss: Evolution site script (loaded by docs/site/theme/header.html on every page).
 *
 * - Download buttons: detect the visitor's operating system, point the main button at the
 *   matching package of the latest GitHub release and mark that platform card as recommended.
 *   Release details (version, date, sizes) come from the public GitHub API; if that request
 *   fails, the static links (releases/latest/download/<file>) still work.
 *   Append ?os=windows|macos|linux|mobile|other to a page URL to preview another platform.
 * - Home hero: a small Boids school drawn on a canvas that follows the pointer.
 * - Scroll reveals, count-up numbers and benchmark bars.
 *
 * Everything degrades to static content without JavaScript, and motion stops when the
 * visitor asks for reduced motion.
 */
(function () {
  'use strict';

  var REPO = 'wulukewu/abyss-evolution';
  var LATEST = 'https://github.com/' + REPO + '/releases/latest';
  var PLATFORMS = {
    windows: { name: 'Windows', file: 'abyss-windows-x64.zip', detail: 'x64' },
    macos: { name: 'macOS', file: 'abyss-macos-universal2.zip', detail: 'Intel and Apple Silicon' },
    linux: { name: 'Linux', file: 'abyss-linux-x86_64.tar.gz', detail: 'x86_64' }
  };
  var reduceMotion = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  function $(selector, root) { return (root || document).querySelector(selector); }
  function $all(selector, root) { return Array.prototype.slice.call((root || document).querySelectorAll(selector)); }
  function directLink(key) { return LATEST + '/download/' + PLATFORMS[key].file; }

  /* ------------------------------------------------------------ OS detection */

  function detectOs() {
    var forced = /[?&]os=(windows|macos|linux|mobile|other)\b/.exec(location.search);
    if (forced) return forced[1];
    var ua = (navigator.userAgent || '').toLowerCase();
    var uaData = navigator.userAgentData;
    var platform = ((uaData && uaData.platform) || navigator.platform || '').toLowerCase();
    if ((uaData && uaData.mobile) || /iphone|ipad|ipod|android/.test(ua)) return 'mobile';
    if (/mac/.test(platform) && navigator.maxTouchPoints > 1) return 'mobile'; /* iPadOS reports a Mac */
    if (/win/.test(platform) || /windows/.test(ua)) return 'windows';
    if (/mac/.test(platform) || /mac os x/.test(ua)) return 'macos';
    if (/cros/.test(ua)) return 'other';
    if (/linux|x11/.test(platform + ' ' + ua)) {
      /* Only an x86_64 Linux package is published. */
      return /aarch64|arm/.test(platform + ' ' + ua) ? 'other' : 'linux';
    }
    return 'other';
  }

  /* ---------------------------------------------------------- Release data */

  function formatSize(bytes) {
    return bytes >= 1048576 ? Math.round(bytes / 1048576) + ' MB' : Math.max(1, Math.round(bytes / 1024)) + ' KB';
  }

  function formatDate(iso) {
    var date = new Date(iso);
    if (isNaN(date.getTime())) return '';
    try {
      return date.toLocaleDateString('en-US', { year: 'numeric', month: 'short', day: 'numeric' });
    } catch (e) {
      return iso.slice(0, 10);
    }
  }

  function loadRelease(callback) {
    var key = 'ae-release-v1';
    try {
      var cached = JSON.parse(sessionStorage.getItem(key) || 'null');
      if (cached && Date.now() - cached.at < 30 * 60 * 1000) { callback(cached.data); return; }
    } catch (e) { /* storage disabled: fetch instead */ }
    if (!window.fetch) return;
    fetch('https://api.github.com/repos/' + REPO + '/releases/latest', { headers: { Accept: 'application/vnd.github+json' } })
      .then(function (response) { if (!response.ok) throw new Error(response.status); return response.json(); })
      .then(function (json) {
        var data = { tag: json.tag_name, date: json.published_at, url: json.html_url, assets: {} };
        (json.assets || []).forEach(function (asset) {
          data.assets[asset.name] = { size: asset.size, url: asset.browser_download_url };
        });
        try { sessionStorage.setItem(key, JSON.stringify({ at: Date.now(), data: data })); } catch (e) { /* ignore */ }
        callback(data);
      })
      .catch(function () { /* keep the static links */ });
  }

  /* ----------------------------------------------------------- Downloads */

  function initDownloads() {
    var hasMain = $('[data-ae-dl-main]');
    var cards = $all('[data-ae-platform]');
    if (!hasMain && !cards.length) return;

    var os = detectOs();
    var known = PLATFORMS[os];
    document.documentElement.setAttribute('data-ae-os', os);

    cards.forEach(function (card) {
      var key = card.getAttribute('data-ae-platform');
      if (key === os) card.classList.add('ae-recommended');
    });
    /* Put the visitor's platform first in each card grid. */
    $all('.ae-platforms').forEach(function (grid) {
      var mine = $('[data-ae-platform="' + os + '"]', grid);
      if (mine && grid.firstElementChild !== mine) grid.insertBefore(mine, grid.firstElementChild);
    });

    $all('[data-ae-dl-main]').forEach(function (button) {
      var label = $('[data-ae-dl-label]', button);
      var meta = $('[data-ae-dl-meta]', button);
      button.setAttribute('data-os', os);
      if (known) {
        button.href = directLink(os);
        if (label) label.textContent = 'Download for ' + known.name;
        if (meta) meta.textContent = known.detail + ' · latest release';
      } else if (os === 'mobile') {
        button.href = '#download';
        if (label) label.textContent = 'Get it on your computer';
        if (meta) meta.textContent = 'Windows · macOS · Linux';
      }
    });

    $all('[data-ae-dl-alt]').forEach(function (line) {
      var others = Object.keys(PLATFORMS).filter(function (key) { return key !== os; });
      var lead = known ? 'Also for ' : (os === 'mobile' ? 'A desktop game for ' : 'Available for ');
      line.textContent = lead;
      others.forEach(function (key, index) {
        var link = document.createElement('a');
        link.href = directLink(key);
        link.textContent = PLATFORMS[key].name;
        line.appendChild(link);
        line.appendChild(document.createTextNode(index < others.length - 1 ? ' · ' : ''));
      });
      line.appendChild(document.createTextNode(' · '));
      var all = document.createElement('a');
      all.href = LATEST;
      all.textContent = 'all releases';
      line.appendChild(all);
    });

    loadRelease(function (release) {
      $all('[data-ae-release-tag]').forEach(function (el) { el.textContent = release.tag; });
      $all('[data-ae-release-date]').forEach(function (el) { el.textContent = formatDate(release.date); });
      $all('[data-ae-release-link]').forEach(function (el) { el.href = release.url; });
      $all('[data-ae-release]').forEach(function (el) { el.classList.add('ae-loaded'); });
      cards.forEach(function (card) {
        var asset = release.assets[PLATFORMS[card.getAttribute('data-ae-platform')].file];
        var size = $('[data-ae-size]', card);
        if (asset && size) size.textContent = formatSize(asset.size);
      });
      $all('[data-ae-dl-main]').forEach(function (button) {
        var meta = $('[data-ae-dl-meta]', button);
        var asset = known && release.assets[known.file];
        if (meta && asset) meta.textContent = release.tag + ' · ' + known.detail + ' · ' + formatSize(asset.size);
      });
    });
  }

  /* ------------------------------------------------- Reveal on scroll ---- */

  function countUp(el) {
    var target = parseFloat(el.getAttribute('data-ae-count'));
    var prefix = el.getAttribute('data-ae-prefix') || '';
    var show = function (value) { el.textContent = prefix + Math.round(value).toLocaleString('en-US'); };
    if (reduceMotion || !window.requestAnimationFrame) { show(target); return; }
    var start = null;
    var duration = 1300;
    function frame(now) {
      if (start === null) start = now;
      var t = Math.min(1, (now - start) / duration);
      show(target * (1 - Math.pow(1 - t, 3)));
      if (t < 1) requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
  }

  function reveal(el) {
    if (el.classList.contains('ae-in')) return;
    el.classList.add('ae-in');
    $all('[data-ae-count]', el).forEach(countUp);
  }

  function initReveal() {
    var pending = $all('.ae-reveal');
    if (!pending.length) return;
    if (reduceMotion || !window.requestAnimationFrame) { pending.forEach(reveal); return; }
    /* Reveal everything whose top has come within 88% of the viewport, including blocks a
       fast scroll or an anchor jump skipped over (an IntersectionObserver would miss those). */
    var queued = false;
    function check() {
      queued = false;
      var limit = window.innerHeight * 0.88;
      pending = pending.filter(function (el) {
        if (el.getBoundingClientRect().top < limit) { reveal(el); return false; }
        return true;
      });
      if (!pending.length) {
        document.removeEventListener('scroll', schedule, true);
        window.removeEventListener('resize', schedule);
      }
    }
    function schedule() { if (!queued) { queued = true; requestAnimationFrame(check); } }
    /* Doxygen scrolls #doc-content rather than the window; a capturing listener sees both. */
    document.addEventListener('scroll', schedule, true);
    window.addEventListener('resize', schedule);
    schedule();
  }

  /* -------------------------------------------------- Hero school ------- */

  function initSchool() {
    var canvas = $('canvas.ae-school');
    if (!canvas || !canvas.getContext) return;
    var hero = canvas.parentNode;
    var ctx = canvas.getContext('2d');
    var width = 0, height = 0, ratio = 1;
    var fish = [], plankton = [];
    var pointer = null, pointerSeen = -1e9;
    var time = 0, running = false, visible = true, last = 0;

    function rand(min, max) { return min + Math.random() * (max - min); }

    function resize() {
      var rect = canvas.getBoundingClientRect();
      ratio = Math.min(2, window.devicePixelRatio || 1);
      width = Math.max(1, rect.width);
      height = Math.max(1, rect.height);
      canvas.width = Math.round(width * ratio);
      canvas.height = Math.round(height * ratio);
      ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
      var count = width < 700 ? 18 : 40;
      while (fish.length < count) {
        var a = rand(0, Math.PI * 2);
        fish.push({ x: width * rand(0.55, 0.85), y: height * rand(0.3, 0.7), vx: Math.cos(a), vy: Math.sin(a),
                    size: rand(0.8, 1.2), phase: rand(0, 6.28), depth: rand(0.55, 1) });
      }
      fish.length = count;
      var motes = Math.round(width * height / 14000);
      while (plankton.length < motes) plankton.push(newMote(true));
      plankton.length = motes;
    }

    function newMote(anywhere) {
      return { x: rand(0, width), y: anywhere ? rand(0, height) : height + 6, r: rand(0.6, 2.1),
               speed: rand(0.08, 0.32), twinkle: rand(0, 6.28), gold: Math.random() < 0.35 };
    }

    function target() {
      if (pointer && time - pointerSeen < 2.5) return pointer;
      /* Wander along a slow figure-eight on the open water to the right of the title. */
      return { x: width * (0.68 + 0.2 * Math.sin(time * 0.23)), y: height * (0.5 + 0.28 * Math.sin(time * 0.37 + 1)) };
    }

    function step(dt) {
      var goal = target();
      var maxSpeed = 2.6, i, j;
      for (i = 0; i < fish.length; ++i) {
        var f = fish[i];
        var sepX = 0, sepY = 0, aliX = 0, aliY = 0, cohX = 0, cohY = 0, n = 0;
        for (j = 0; j < fish.length; ++j) {
          if (i === j) continue;
          var o = fish[j];
          var dx = o.x - f.x, dy = o.y - f.y, d2 = dx * dx + dy * dy;
          if (d2 > 8100) continue; /* 90 px neighbourhood */
          var d = Math.sqrt(d2) || 0.001;
          if (d < 26) { sepX -= dx / d * (26 - d); sepY -= dy / d * (26 - d); }
          aliX += o.vx; aliY += o.vy; cohX += o.x; cohY += o.y; ++n;
        }
        var ax = sepX * 0.05, ay = sepY * 0.05;
        if (n) {
          ax += (aliX / n - f.vx) * 0.05 + (cohX / n - f.x) * 0.003;
          ay += (aliY / n - f.vy) * 0.05 + (cohY / n - f.y) * 0.003;
        }
        var gx = goal.x - f.x, gy = goal.y - f.y, gd = Math.sqrt(gx * gx + gy * gy) || 1;
        var pull = Math.min(1, gd / 120) * 0.09;
        ax += gx / gd * pull; ay += gy / gd * pull;
        /* Keep away from the edges. */
        if (f.x < 30) ax += 0.12; else if (f.x > width - 30) ax -= 0.12;
        if (f.y < 30) ay += 0.12; else if (f.y > height - 30) ay -= 0.12;
        f.vx += ax * dt; f.vy += ay * dt;
        var speed = Math.sqrt(f.vx * f.vx + f.vy * f.vy) || 0.001;
        var limit = maxSpeed * (0.85 + 0.15 * f.size);
        if (speed > limit) { f.vx *= limit / speed; f.vy *= limit / speed; }
        if (speed < 0.6) { f.vx *= 0.6 / speed; f.vy *= 0.6 / speed; }
        f.x += f.vx * dt; f.y += f.vy * dt;
      }
      for (i = 0; i < plankton.length; ++i) {
        var m = plankton[i];
        m.y -= m.speed * dt;
        m.x += Math.sin(time * 0.6 + m.twinkle) * 0.08 * dt;
        var eaten = false;
        for (j = 0; j < fish.length && !eaten; ++j) {
          var ex = fish[j].x - m.x, ey = fish[j].y - m.y;
          eaten = ex * ex + ey * ey < 64;
        }
        if (eaten || m.y < -6) plankton[i] = newMote(false);
      }
    }

    function drawFish(f) {
      var angle = Math.atan2(f.vy, f.vx);
      var s = 9 * f.size;
      var wag = Math.sin(time * 9 + f.phase) * 0.35;
      ctx.save();
      ctx.translate(f.x, f.y);
      ctx.rotate(angle);
      /* On narrow screens the school swims behind the text, so keep it fainter there. */
      ctx.globalAlpha = (0.55 + 0.45 * f.depth) * (width < 700 ? 0.5 : 1);
      ctx.fillStyle = '#3FC79F';
      /* Tail */
      ctx.save();
      ctx.translate(-s * 1.05, 0);
      ctx.rotate(wag);
      ctx.beginPath();
      ctx.moveTo(0.2 * s, 0);
      ctx.lineTo(-0.9 * s, -0.65 * s);
      ctx.lineTo(-0.7 * s, 0);
      ctx.lineTo(-0.9 * s, 0.65 * s);
      ctx.closePath();
      ctx.fill();
      ctx.restore();
      /* Body */
      ctx.beginPath();
      ctx.moveTo(1.35 * s, 0);
      ctx.quadraticCurveTo(0.6 * s, -0.78 * s, -1.1 * s, -0.12 * s);
      ctx.lineTo(-1.1 * s, 0.12 * s);
      ctx.quadraticCurveTo(0.6 * s, 0.78 * s, 1.35 * s, 0);
      ctx.fillStyle = '#80E8C4';
      ctx.fill();
      /* Eye */
      ctx.fillStyle = '#06211A';
      ctx.beginPath();
      ctx.arc(0.75 * s, -0.15 * s, 0.16 * s, 0, Math.PI * 2);
      ctx.fill();
      ctx.restore();
    }

    function draw() {
      ctx.clearRect(0, 0, width, height);
      var i;
      for (i = 0; i < plankton.length; ++i) {
        var m = plankton[i];
        ctx.globalAlpha = 0.35 + 0.35 * Math.sin(time * 2 + m.twinkle);
        ctx.fillStyle = m.gold ? '#E8C480' : '#9FD8E0';
        ctx.beginPath();
        ctx.arc(m.x, m.y, m.r, 0, Math.PI * 2);
        ctx.fill();
      }
      ctx.globalAlpha = 1;
      ctx.shadowColor = 'rgba(128, 232, 196, 0.45)';
      ctx.shadowBlur = 10;
      for (i = 0; i < fish.length; ++i) drawFish(fish[i]);
      ctx.shadowBlur = 0;
      ctx.globalAlpha = 1;
    }

    function frame(now) {
      if (!running) return;
      var dt = last ? Math.min(3, (now - last) / 16.667) : 1;
      last = now;
      time += dt / 60;
      step(dt);
      draw();
      requestAnimationFrame(frame);
    }

    function update() {
      var should = visible && !document.hidden && !reduceMotion;
      if (should && !running) { running = true; last = 0; requestAnimationFrame(frame); }
      if (!should) running = false;
    }

    function onPointer(event) {
      var rect = canvas.getBoundingClientRect();
      pointer = { x: event.clientX - rect.left, y: event.clientY - rect.top };
      pointerSeen = time;
    }

    resize();
    if (reduceMotion) {
      /* One still frame of a settled school. */
      for (var k = 0; k < 240; ++k) { time += 1 / 60; step(1); }
      draw();
      return;
    }
    hero.addEventListener('pointermove', onPointer);
    hero.addEventListener('pointerdown', onPointer);
    if ('ResizeObserver' in window) new ResizeObserver(function () { resize(); }).observe(canvas);
    else window.addEventListener('resize', resize);
    document.addEventListener('visibilitychange', update);
    if ('IntersectionObserver' in window) {
      new IntersectionObserver(function (entries) { visible = entries[0].isIntersecting; update(); }).observe(canvas);
    }
    update();
  }

  function init() {
    initDownloads();
    initReveal();
    initSchool();
  }

  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', init);
  else init();
})();
