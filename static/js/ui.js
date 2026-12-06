/* CampusPulse interface layer: motion (Motion 11, vendored in /static/vendor), header menus, theme,
   the "Show data structures" switch, counters, skeletons, toasts, modals, copy buttons, segmented filters.
   Every animation is skipped when the visitor prefers reduced motion. */
(() => {
  const root = document.documentElement;
  let M = window.Motion || null;
  /* Motion 11 controls are thenable; give them a .finished promise like the Web Animations API */
  if (M) {
    const raw = M.animate;
    M = Object.assign({}, M, {animate: (...a) => {
      const c = raw(...a);
      if (c && !c.finished) { try { c.finished = new Promise(r => c.then(r, r)); } catch (e) { return Object.assign(Object.create(c), {finished: Promise.resolve()}); } }
      return c;
    }});
  }
  const still = matchMedia('(prefers-reduced-motion: reduce)');
  const moving = () => !!M && !still.matches;
  const EASE = [0.2, 0.7, 0.2, 1];
  const OUT = [0.4, 0, 1, 1];
  const anim = (el, kf, opt = {}) => moving() && el ? M.animate(el, kf, {duration: 0.32, ease: EASE, ...opt}) : null;
  window.cpAnimate = anim;
  if (!moving()) root.classList.remove('js-motion');

  /* ---------- page entrance: sections fade up in a short stagger; content below the fold reveals on scroll ---------- */
  const content = document.querySelector('main.content');
  function reveal() {
    if (!content) return;
    const blocks = [];
    [...content.children].forEach(el => {
      if (el.classList.contains('foot')) return;
      const kids = el.matches('.grid, .strip, .stack, .split') ? [...el.children] : [];
      if (kids.length > 1) { kids.forEach(k => { k.style.opacity = 0; blocks.push(k); }); el.style.opacity = 1; }
      else blocks.push(el);
    });
    if (!moving()) { blocks.forEach(b => b.style.opacity = ''); root.classList.remove('js-motion'); return; }
    const vh = innerHeight;
    const now = blocks.filter(b => b.getBoundingClientRect().top < vh);
    const later = blocks.filter(b => !now.includes(b));
    M.animate(now, {opacity: [0, 1], y: [8, 0]}, {duration: 0.42, ease: EASE, delay: M.stagger(0.045)})
      .finished.then(() => now.forEach(b => b.style.transform = ''));
    later.forEach(b => M.inView(b, () => { anim(b, {opacity: [0, 1], y: [12, 0]}, {duration: 0.5}); }, {margin: '0px 0px -40px 0px'}));
    setTimeout(() => blocks.forEach(b => { if (getComputedStyle(b).opacity === '0' && b.getBoundingClientRect().top < innerHeight) b.style.opacity = 1; }), 1500);
  }
  reveal();
  window.addEventListener('pageshow', e => { if (e.persisted && content) { content.style.opacity = ''; content.style.transform = ''; } });

  /* leaving: a quick fade before following an internal link */
  document.addEventListener('click', e => {
    const a = e.target.closest('a[href]');
    if (!a || !moving() || e.defaultPrevented || e.button || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
    if (a.target || a.hasAttribute('download') || e.target.closest('button, [data-metoo], [data-nofade]')) return;
    const href = a.getAttribute('href');
    if (!href || href[0] === '#' || /^(mailto|tel|javascript):/i.test(href)) return;
    const url = new URL(a.href, location.href);
    if (url.origin !== location.origin || url.pathname.startsWith('/api/') || /\.(csv|pdf|png|jpg)$/i.test(url.pathname)) return;
    if (url.pathname === location.pathname && url.search === location.search && url.hash) return;
    e.preventDefault();
    const go = () => { location.href = a.href; };
    const target = content || document.body;
    const x = M.animate(target, {opacity: 0, y: -4}, {duration: 0.14, ease: OUT});
    x.finished.then(go, go);
    setTimeout(go, 260);
  });

  /* ---------- navigation: sliding underline under the current page, soft hover plate ---------- */
  const tabs = document.querySelector('.nav.tabs');
  if (tabs) {
    const ind = document.createElement('span'); ind.className = 'nav-ind';
    const hov = document.createElement('span'); hov.className = 'nav-hover';
    tabs.append(hov, ind);
    const cur = () => tabs.querySelector('a.on');
    const place = (a, instant) => {
      if (!a) { ind.style.opacity = 0; return; }
      const kf = {x: a.offsetLeft + 10, width: Math.max(a.offsetWidth - 20, 12) + 'px'};
      ind.style.opacity = 1;
      if (instant || !moving()) { ind.style.transform = `translateX(${kf.x}px)`; ind.style.width = kf.width; }
      else M.animate(ind, kf, {type: 'spring', stiffness: 520, damping: 42});
    };
    place(cur(), true);
    if (cur()) cur().scrollIntoView({block: 'nearest', inline: 'nearest'});
    addEventListener('resize', () => place(cur(), true));
    if (document.fonts) document.fonts.ready.then(() => place(cur(), true));
    tabs.querySelectorAll('a').forEach(a => {
      a.addEventListener('mouseenter', () => {
        const kf = {x: a.offsetLeft + 2, width: a.offsetWidth - 4 + 'px'};
        if (!moving()) return;
        if (getComputedStyle(hov).opacity === '0') { hov.style.transform = `translateX(${kf.x}px)`; hov.style.width = kf.width; M.animate(hov, {opacity: 1}, {duration: 0.15}); }
        else M.animate(hov, {...kf, opacity: 1}, {duration: 0.22, ease: EASE});
      });
      a.addEventListener('click', () => { tabs.querySelectorAll('a.on').forEach(x => x.classList.remove('on')); a.classList.add('on'); place(a); });
    });
    tabs.addEventListener('mouseleave', () => anim(hov, {opacity: 0}, {duration: 0.18}));
  }

  /* ---------- theme switcher: Light, Dark, Emerald, Ocean Blue (saved in localStorage "cp-theme") ---------- */
  const ORDER = ['light', 'dark', 'emerald', 'ocean'];
  const tb = document.getElementById('themeBtn'), tMenu = document.getElementById('themeMenu');
  const syncTheme = () => {
    const cur = typeof currentTheme === 'function' ? currentTheme() : 'light';
    document.querySelectorAll('[data-theme-pick]').forEach(b => b.setAttribute('aria-checked', b.dataset.themePick === cur));
  };
  syncTheme();
  document.addEventListener('cp:theme', syncTheme);
  const pickTheme = t => {
    if (typeof setTheme !== 'function') return;
    root.classList.add('theme-anim');
    setTheme(t);
    setTimeout(() => root.classList.remove('theme-anim'), 360);
    anim(tb && tb.querySelector('.ic'), {rotate: [-50, 0], scale: [0.75, 1]}, {duration: 0.4});
  };
  if (tb && tMenu) {
    tb.onclick = e => {
      e.stopPropagation();
      tMenu.classList.toggle('hidden');
      document.getElementById('meMenu') && document.getElementById('meMenu').classList.add('hidden');
      document.getElementById('bellDrop') && document.getElementById('bellDrop').classList.add('hidden');
    };
    tMenu.addEventListener('click', e => {
      const b = e.target.closest('[data-theme-pick]');
      if (!b) return;
      e.stopPropagation();
      pickTheme(b.dataset.themePick);
      setTimeout(() => tMenu.classList.add('hidden'), 140);
    });
    document.addEventListener('click', e => { if (!e.target.closest('#themeMenu')) tMenu.classList.add('hidden'); });
  }
  document.addEventListener('keydown', e => {
    if (e.key === 'Escape' && tMenu) tMenu.classList.add('hidden');
    if (e.key.toLowerCase() !== 't' || e.ctrlKey || e.metaKey || e.altKey || e.target.closest('input, textarea, select, [contenteditable]')) return;
    const cur = typeof currentTheme === 'function' ? currentTheme() : 'light';
    pickTheme(ORDER[(ORDER.indexOf(cur) + 1) % ORDER.length]);
    toast('Theme: ' + {light: 'Light', dark: 'Dark', emerald: 'Emerald', ocean: 'Ocean Blue'}[currentTheme()], 'Press T again to switch.', 'info');
  });

  /* ---------- dropdowns (notifications, account): open and close with a short scale + fade ---------- */
  function watchDrop(el, btn) {
    if (!el) return;
    let open = !el.classList.contains('hidden'), busy = false;
    new MutationObserver(() => {
      if (busy) return;
      const hidden = el.classList.contains('hidden');
      if (!hidden && !open) {
        open = true; btn && btn.setAttribute('aria-expanded', 'true');
        anim(el, {opacity: [0, 1], scale: [0.97, 1], y: [-4, 0]}, {duration: 0.18});
        const rows = el.querySelectorAll('.n, .mi');
        if (moving() && rows.length) M.animate(rows, {opacity: [0, 1], x: [-3, 0]}, {duration: 0.2, delay: M.stagger(0.018, {startDelay: 0.04})});
      } else if (hidden && open) {
        open = false; btn && btn.setAttribute('aria-expanded', 'false');
        if (!moving()) return;
        busy = true; el.classList.remove('hidden');
        const done = () => { el.classList.add('hidden'); el.style.opacity = ''; el.style.transform = ''; Promise.resolve().then(() => busy = false); };
        M.animate(el, {opacity: 0, scale: 0.98, y: -2}, {duration: 0.12, ease: OUT}).finished.then(done, done);
      }
    }).observe(el, {attributes: true, attributeFilter: ['class']});
  }
  const meBtn = document.getElementById('meBtn'), meMenu = document.getElementById('meMenu');
  const bellBtn = document.getElementById('bellBtn'), bellDrop = document.getElementById('bellDrop');
  watchDrop(meMenu, meBtn); watchDrop(bellDrop, bellBtn); watchDrop(tMenu, tb);
  if (meBtn) {
    meBtn.addEventListener('click', e => { e.stopPropagation(); meMenu.classList.toggle('hidden'); bellDrop && bellDrop.classList.add('hidden'); tMenu && tMenu.classList.add('hidden'); });
    document.addEventListener('click', e => { if (!e.target.closest('#meMenu')) meMenu.classList.add('hidden'); });
  }
  bellBtn && bellBtn.addEventListener('click', () => { meMenu && meMenu.classList.add('hidden'); tMenu && tMenu.classList.add('hidden'); });
  document.addEventListener('keydown', e => { if (e.key === 'Escape') { meMenu && meMenu.classList.add('hidden'); bellDrop && bellDrop.classList.add('hidden'); } });

  /* ---------- live numbers from the notification poll ---------- */
  let lastUnread = null;
  document.addEventListener('cp:poll', e => {
    const d = e.detail || {}, el = document.getElementById('liveOpen');
    if (el && Number.isFinite(d.open_now) && String(d.open_now) !== el.textContent) window.countUp(el, d.open_now, {dur: 0.5});
    if (Number.isFinite(d.unread)) {
      const dot = document.getElementById('bellDot');
      if (lastUnread !== null && d.unread > lastUnread) {
        anim(dot, {scale: [0.4, 1.15, 1]}, {duration: 0.4});
        anim(bellBtn && bellBtn.querySelector('.ic'), {rotate: [0, 14, -10, 6, 0]}, {duration: 0.6, ease: 'easeOut'});
      }
      lastUnread = d.unread;
    }
  });

  /* ---------- counters ---------- */
  window.countUp = function (el, to, {dec = null, fmt, dur = 0.8, from} = {}) {
    if (!el) return;
    to = Number(to);
    if (dec === null) dec = String(to).includes('.') ? String(to).split('.')[1].length : 0;
    const show = v => el.textContent = fmt ? fmt(v) : Number(v).toLocaleString('en-US', {minimumFractionDigits: dec, maximumFractionDigits: dec});
    const start = from ?? (el.dataset.v !== undefined ? +el.dataset.v : 0);
    el.dataset.v = to;
    if (!moving() || !Number.isFinite(to) || start === to) { show(to); return; }
    M.animate(start, to, {duration: dur, ease: [0.16, 1, 0.3, 1], onUpdate: v => show(dec ? v : Math.round(v))});
  };
  document.querySelectorAll('[data-count]').forEach(el => {
    const to = Number(el.dataset.count);
    if (!Number.isFinite(to)) return;
    el.dataset.v = 0;
    if (moving()) M.inView(el, () => { window.countUp(el, to); }); else el.textContent = to.toLocaleString('en-US');
  });

  /* ---------- skeleton rows for lists that load after the page ---------- */
  window.skel = (el, n = 4) => {
    if (!el) return;
    el.innerHTML = Array.from({length: n}, () => '<div class="skel-row" aria-hidden="true"><span class="skel"></span><span class="l"><span class="skel"></span><span class="skel"></span></span><span class="skel"></span></div>').join('');
  };
  /* fade freshly rendered rows in (used after async loads and re-sorts) */
  window.rowsIn = (el, sel = ':scope > *') => {
    if (!el || !moving()) return;
    const rows = [...el.querySelectorAll(sel)].slice(0, 14);
    if (rows.length) M.animate(rows, {opacity: [0, 1], y: [4, 0]}, {duration: 0.26, ease: EASE, delay: M.stagger(0.025)});
  };

  /* ---------- toasts ---------- */
  const tIcons = {success: 'circle-check', danger: 'triangle-alert', warn: 'triangle-alert', info: 'info'};
  window.toast = function (title, msg = '', level = 'info') {
    const box = document.getElementById('toasts');
    if (!box) return;
    const el = document.createElement('div');
    el.className = `toast ${level}`;
    el.setAttribute('role', level === 'danger' ? 'alert' : 'status');
    el.innerHTML = `${icon(tIcons[level] || 'info')}<div><b>${esc(title)}</b><span>${esc(msg)}</span></div><button class="t-x" aria-label="Dismiss">${icon('x', 'sm')}</button>`;
    box.appendChild(el);
    while (box.children.length > 4) box.firstElementChild.remove();
    anim(el, {opacity: [0, 1], y: [12, 0], scale: [0.98, 1]}, {duration: 0.28});
    let gone = false;
    const close = () => {
      if (gone) return; gone = true;
      const rm = () => el.remove();
      const a = anim(el, {opacity: 0, x: 16}, {duration: 0.2, ease: OUT});
      a ? a.finished.then(rm, rm) : rm();
    };
    el.querySelector('.t-x').onclick = close;
    let timer = setTimeout(close, 5200);
    el.onmouseenter = () => clearTimeout(timer);
    el.onmouseleave = () => { timer = setTimeout(close, 2400); };
    return el;
  };

  /* ---------- modal: backdrop fades, dialog rises; Esc and backdrop close it ---------- */
  window.modal = function (html) {
    const bg = document.createElement('div');
    bg.className = 'modal-bg';
    bg.innerHTML = `<div class="modal" role="dialog" aria-modal="true">${html}</div>`;
    const remove = bg.remove.bind(bg);
    let closing = false;
    const close = () => {
      if (closing) return; closing = true;
      document.removeEventListener('keydown', onKey);
      if (!moving()) return remove();
      M.animate(bg.firstElementChild, {opacity: 0, y: 6, scale: 0.985}, {duration: 0.14, ease: OUT});
      M.animate(bg, {opacity: 0}, {duration: 0.18}).finished.then(remove, remove);
    };
    const onKey = e => { if (e.key === 'Escape') close(); };
    bg.addEventListener('click', e => { if (e.target === bg || e.target.closest('[data-close]')) close(); });
    document.addEventListener('keydown', onKey);
    document.body.appendChild(bg);
    anim(bg, {opacity: [0, 1]}, {duration: 0.18});
    anim(bg.firstElementChild, {opacity: [0, 1], y: [10, 0], scale: [0.985, 1]}, {duration: 0.26});
    const f = bg.querySelector('input, textarea, select, button:not([data-close])');
    f && setTimeout(() => f.focus(), 30);
    bg.close = close;
    return bg;
  };

  /* ---------- copy to clipboard: <button data-copy="CP-1042"> ---------- */
  document.addEventListener('click', async e => {
    const b = e.target.closest('[data-copy]');
    if (!b) return;
    e.preventDefault();
    const text = b.dataset.copy;
    try { await navigator.clipboard.writeText(text); }
    catch (err) { const t = document.createElement('textarea'); t.value = text; document.body.appendChild(t); t.select(); try { document.execCommand('copy'); } catch (x) {} t.remove(); }
    const tip = b.dataset.tip;
    b.dataset.tip = 'Copied'; b.classList.add('copied');
    const use = b.querySelector('use'), was = use && use.getAttribute('href');
    use && use.setAttribute('href', '#i-check');
    anim(b, {scale: [0.92, 1]}, {duration: 0.25});
    setTimeout(() => { b.classList.remove('copied'); if (tip) b.dataset.tip = tip; else delete b.dataset.tip; use && use.setAttribute('href', was); }, 1400);
  });

  /* ---------- vote buttons: a small bump on press ---------- */
  document.addEventListener('click', e => {
    const v = e.target.closest('[data-metoo], .vote:not(.on)');
    if (v) anim(v, {scale: [0.9, 1.06, 1]}, {duration: 0.32});
  }, true);

  /* ---------- segmented filters: <div class="seg js"> with a sliding plate ---------- */
  window.segInit = function (seg, onPick) {
    if (!seg) return;
    seg.classList.add('js');
    const plate = document.createElement('span'); plate.className = 'seg-ind'; seg.prepend(plate);
    const put = (b, instant) => {
      if (!b) return;
      const kf = {x: b.offsetLeft - 3, width: b.offsetWidth + 'px'};
      if (instant || !moving()) { plate.style.transform = `translateX(${kf.x}px)`; plate.style.width = kf.width; plate.style.left = '3px'; }
      else M.animate(plate, kf, {type: 'spring', stiffness: 560, damping: 44});
    };
    plate.style.left = '3px';
    let last = seg.querySelector('button.on');
    put(last, true);
    if (document.fonts) document.fonts.ready.then(() => put(seg.querySelector('button.on'), true));
    addEventListener('resize', () => put(seg.querySelector('button.on'), true));
    seg.addEventListener('click', e => {
      const b = e.target.closest('button');
      if (!b || b === last) return;
      last = b;
      seg.querySelectorAll('button').forEach(x => { x.classList.toggle('on', x === b); x.setAttribute('aria-pressed', x === b); });
      put(b);
      onPick && onPick(b.dataset.v, b);
    });
    return {refresh: () => { last = seg.querySelector('button.on'); plate.style.opacity = last ? 1 : 0; put(last, true); }};
  };

  /* ---------- "Show data structures": reveals the DSA notes on every page (for the course demo) ---------- */
  const dsa = document.getElementById('dsaToggle');
  const syncDsa = () => dsa && dsa.setAttribute('aria-checked', root.dataset.dsa === 'on');
  syncDsa();
  dsa && dsa.addEventListener('click', e => {
    e.stopPropagation();
    if (root.dataset.dsa === 'on') delete root.dataset.dsa; else root.dataset.dsa = 'on';
    try { localStorage.setItem('cp-dsa', root.dataset.dsa === 'on' ? 'on' : 'off'); } catch (err) {}
    syncDsa();
    document.dispatchEvent(new Event('cp:dsa'));
    if (root.dataset.dsa === 'on' && moving()) {
      const shown = [...document.querySelectorAll('.content .dsa-chip, .content .dsa-only')].filter(x => x.offsetParent);
      if (shown.length) M.animate(shown, {opacity: [0, 1], y: [3, 0]}, {duration: 0.25, delay: M.stagger(0.01)});
    }
  });

  /* ---------- campus photo slots: <div class="photo" data-photos="hero.jpg"> shows the files that exist ---------- */
  document.querySelectorAll('.photo[data-photos]').forEach(box => {
    const want = box.dataset.photos.split(',').map(s => s.trim().toLowerCase()).filter(Boolean);
    fetch('/api/campus-photos').then(r => r.ok ? r.json() : []).then(have => {
      const files = want[0] === '*' ? have.filter(f => !/^hero\./i.test(f)) : have.filter(f => want.includes(f.toLowerCase()));
      if (!files.length) return;
      const imgs = files.map((f, i) => { const img = new Image(); img.src = '/static/img/campus/' + encodeURIComponent(f); img.alt = 'NUTECH campus'; img.className = i ? 'off' : ''; return img; });
      box.classList.add('has-photo');
      imgs.slice().reverse().forEach(img => box.prepend(img));
      let k = 0;
      if (imgs.length > 1) setInterval(() => { imgs[k].classList.add('off'); k = (k + 1) % imgs.length; imgs[k].classList.remove('off'); }, 6000);
    }).catch(() => {});
  });

  const cmdk = document.getElementById('cmdkBtn');
  cmdk && cmdk.addEventListener('click', () => window.openCmdk && window.openCmdk());
})();
