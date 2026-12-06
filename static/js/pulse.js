/* CampusPulse motion layer: rising titles, landing cards, count-ups, live odometer, tab indicator, palettes. */
(() => {
  const reduce = matchMedia('(prefers-reduced-motion: reduce)').matches;
  const EASE = t => t === 1 ? 1 : 1 - Math.pow(2, -10 * t);   // expo out

  /* count a number up inside an element; keeps prefix/suffix text */
  window.countUp = function (el, to, {dec = null, dur = 1300, delay = 300, fmt} = {}) {
    if (dec === null) dec = String(to).includes('.') ? String(to).split('.')[1].length : 0;
    const show = v => el.textContent = fmt ? fmt(v) : v.toLocaleString('en-US', {minimumFractionDigits: dec, maximumFractionDigits: dec});
    const from = +(el.dataset.v || 0);
    el.dataset.v = to;
    if (reduce) return show(to);
    const t0 = performance.now() + delay;
    const step = now => {
      const k = Math.max(0, Math.min(1, (now - t0) / dur));
      show(from + (to - from) * EASE(k));
      if (k < 1) requestAnimationFrame(step);
    };
    requestAnimationFrame(step);
  };

  /* page title: each letter rises from below */
  const h1 = document.querySelector('h1.rise');
  if (h1 && !reduce) {
    let n = 0;
    const text = h1.textContent.trim();
    h1.setAttribute('aria-label', text);
    h1.innerHTML = text.split(' ').map(w => `<span class="w" aria-hidden="true">${[...w].map(c =>
      `<span class="ch" style="animation-delay:${(n++ * 0.02).toFixed(2)}s">${c.replace(/&/, '&amp;').replace(/</, '&lt;')}</span>`).join('')}</span>`).join(' ');
  }

  /* cards land in reading order */
  window.landIn = function (root = document) {
    let i = 0;
    root.querySelectorAll('.content .card, .content .hero, .content .kpi, .content .warp, .content .ocean').forEach(el => {
      if (el.dataset.landed) return;
      el.dataset.landed = 1;
      el.style.setProperty('--i', Math.min(i++, 12));
      el.classList.add('land');
    });
  };
  landIn();

  /* pastel tiles: colour KPI tiles in order, then count their numbers up */
  const TONES = ['t-sky', 't-mint', 't-lemon', 't-coral', 't-lilac', 't-sand'];
  window.tintTiles = function (root = document) {
    const groups = new Map();
    root.querySelectorAll('.kpi').forEach(k => {
      if ([...k.classList].some(c => c.startsWith('t-'))) return;
      const p = k.parentElement, n = groups.get(p) || 0;
      groups.set(p, n + 1);
      k.classList.add(TONES[n % TONES.length]);
      const v = k.querySelector('.k-v');
      const node = v && [...v.childNodes].find(x => x.nodeType === 3 && /\d/.test(x.textContent));
      if (node && !v.dataset.counted) {
        const num = parseFloat(node.textContent.replace(/,/g, ''));
        if (!isNaN(num)) {
          v.dataset.counted = 1;
          const span = document.createElement('span');
          node.replaceWith(span);
          countUp(span, num, {delay: 450});
        }
      }
    });
  };
  tintTiles();

  /* sliding indicator under the active tab */
  const tabs = document.querySelector('.tabs'), ind = tabs && tabs.querySelector('.tab-ind');
  function placeInd(a, animate = true) {
    if (!ind || !a) return;
    if (!animate) ind.style.transition = 'none';
    ind.style.left = a.offsetLeft + 'px';
    ind.style.width = a.offsetWidth + 'px';
    if (!animate) requestAnimationFrame(() => ind.style.transition = '');
  }
  if (tabs) {
    const on = tabs.querySelector('a.on');
    document.fonts.ready.then(() => placeInd(on, false));
    placeInd(on, false);
    tabs.querySelectorAll('a').forEach(a => a.addEventListener('mouseenter', () => placeInd(a)));
    tabs.addEventListener('mouseleave', () => placeInd(on));
    addEventListener('resize', () => placeInd(on, false));
    if (!on && ind) ind.style.opacity = 0;
  }

  /* live odometer: open issues on campus, from the notification poll */
  const odo = document.getElementById('liveOdo');
  function setOdo(v) {
    if (!odo) return;
    const s = String(v);
    if (odo.children.length !== s.length) {
      odo.innerHTML = [...s].map(() => `<span class="d"><span>${[...'0123456789'].map(d => `<b>${d}</b>`).join('')}</span></span>`).join('');
      odo.offsetHeight;   // start from 0 so the digits roll on first paint
    }
    [...s].forEach((ch, i) => odo.children[i].firstChild.style.transform = `translateY(${-(+ch) * 1.3}em)`);
  }
  document.addEventListener('cp:poll', e => { if (e.detail.open_now !== undefined) setOdo(e.detail.open_now); });

  /* palettes */
  const PALS = [
    {id: 'campus', label: 'Campus green', sw: ['#0e6b57', '#a8e1c8', '#f3dcb8']},
    {id: 'ocean', label: 'Ocean', sw: ['#2a6f9a', '#b4d3ef', '#b6e2e6']},
    {id: 'dusk', label: 'Dusk', sw: ['#6247cf', '#d8c9f3', '#f3cddf']},
    {id: 'mono', label: 'Black & white', sw: ['#121212', '#a6a6a1', '#ffffff']},
  ];
  const palBtn = document.getElementById('paletteBtn');
  let pop = null;
  function closePop() { pop && pop.remove(); pop = null; palBtn && palBtn.setAttribute('aria-expanded', 'false'); }
  palBtn && palBtn.addEventListener('click', e => {
    e.stopPropagation();
    if (pop) return closePop();
    const cur = document.documentElement.dataset.palette || 'campus';
    pop = document.createElement('div');
    pop.className = 'pal-pop';
    pop.innerHTML = `<h4>Colour palette</h4>` + PALS.map(p => `<button data-p="${p.id}" class="${p.id === cur ? 'on' : ''}"><span class="sw">${p.sw.map(c => `<i style="background:${c}"></i>`).join('')}</span>${p.label}</button>`).join('');
    palBtn.after(pop);
    palBtn.setAttribute('aria-expanded', 'true');
    pop.onclick = ev => {
      const b = ev.target.closest('[data-p]');
      if (!b) return;
      document.documentElement.dataset.palette = b.dataset.p;
      try { localStorage.setItem('cp-palette', b.dataset.p); } catch (err) {}
      pop.querySelectorAll('button').forEach(x => x.classList.toggle('on', x === b));
      document.dispatchEvent(new Event('cp:theme'));
    };
  });
  document.addEventListener('click', e => { if (pop && !e.target.closest('.pal-pop')) closePop(); });

  const cmdk = document.getElementById('cmdkBtn');
  cmdk && cmdk.addEventListener('click', () => window.openCmdk && window.openCmdk());

  /* notifications pop out of the dock */
  const bell = document.getElementById('bellBtn');
  bell && bell.addEventListener('click', () => bell.setAttribute('aria-expanded', !document.getElementById('bellDrop').classList.contains('hidden')));

  /* campus photo slots: <div class="photo" data-photos="a.jpg,b.jpg"> shows whichever files exist, crossfading */
  document.querySelectorAll('.photo[data-photos]').forEach(box => {
    const want = box.dataset.photos.split(',').map(s => s.trim().toLowerCase()).filter(Boolean);
    fetch('/api/campus-photos').then(r => r.ok ? r.json() : []).then(have => {
      /* "*" means every photo except the banner one */
      const files = want[0] === '*' ? have.filter(f => !/^hero\./i.test(f)) : have.filter(f => want.includes(f.toLowerCase()));
      if (!files.length) return;
      const imgs = files.map((f, i) => { const img = new Image(); img.src = '/static/img/campus/' + encodeURIComponent(f); img.alt = 'NUTECH campus'; img.className = i ? 'off' : ''; return img; });
      box.classList.add('has-photo');
      imgs.slice().reverse().forEach(img => box.prepend(img));
      let k = 0;
      if (imgs.length > 1) setInterval(() => { imgs[k].classList.add('off'); k = (k + 1) % imgs.length; imgs[k].classList.remove('off'); }, 6000);
    }).catch(() => {});
  });

  /* hero: draw the real campus behind the greeting and walk a route across it */
  document.querySelectorAll('.hero').forEach(async hero => {
    if (typeof drawCampus !== 'function' || hero.dataset.nomap !== undefined) return;
    try {
      const M = await meta();
      const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
      svg.setAttribute('class', 'campus hero-map');
      svg.setAttribute('aria-hidden', 'true');
      hero.querySelector('.deco')?.remove();
      hero.prepend(svg);
      const map = drawCampus(svg, M);
      const pairs = [['main_gate', 'library'], ['main_gate', 'cafeteria'], ['hostel_b', 'acad_a'], ['library', 'labs'], ['main_gate', 'medical']];
      let k = 0;
      const walk = async () => {
        const [a, b] = pairs[k++ % pairs.length];
        try { const r = await api(`/api/guide/route?from=${a}&to=${b}`); map.showPath(r.path); } catch (e) {}
      };
      walk(); setInterval(walk, 7000);
    } catch (e) {}
  });
})();
