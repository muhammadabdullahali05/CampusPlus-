/* CampusPulse page chrome: header menus, theme icon, open-issue count, the "Show data structures" switch, campus photos. */
(() => {
  const root = document.documentElement;

  /* numbers: set the value (kept as a function so dashboards can call it) */
  window.countUp = function (el, to, {dec = null, fmt} = {}) {
    if (dec === null) dec = String(to).includes('.') ? String(to).split('.')[1].length : 0;
    el.dataset.v = to;
    el.textContent = fmt ? fmt(to) : Number(to).toLocaleString('en-US', {minimumFractionDigits: dec, maximumFractionDigits: dec});
  };

  /* theme button shows the theme you would switch to */
  const themeUse = document.querySelector('#themeBtn use');
  const syncTheme = () => themeUse && themeUse.setAttribute('href', root.dataset.theme === 'light' ? '#i-moon' : '#i-sun');
  syncTheme();
  document.addEventListener('cp:theme', syncTheme);

  /* open issues on campus, refreshed with each notification poll */
  document.addEventListener('cp:poll', e => {
    const n = e.detail && e.detail.open_now, el = document.getElementById('liveOpen');
    if (el && Number.isFinite(n)) el.textContent = n;
  });

  /* account menu */
  const meBtn = document.getElementById('meBtn'), meMenu = document.getElementById('meMenu');
  if (meBtn) {
    meBtn.addEventListener('click', e => {
      e.stopPropagation();
      const open = meMenu.classList.toggle('hidden') === false;
      meBtn.setAttribute('aria-expanded', open);
      document.getElementById('bellDrop').classList.add('hidden');
    });
    document.addEventListener('click', e => {
      if (!e.target.closest('#meMenu')) { meMenu.classList.add('hidden'); meBtn.setAttribute('aria-expanded', false); }
    });
  }
  const bell = document.getElementById('bellBtn');
  bell && bell.addEventListener('click', () => {
    meMenu && meMenu.classList.add('hidden');
    bell.setAttribute('aria-expanded', !document.getElementById('bellDrop').classList.contains('hidden'));
  });

  /* "Show data structures": reveals the DSA notes on every page (for the course demo) */
  const dsa = document.getElementById('dsaToggle');
  const syncDsa = () => dsa && dsa.setAttribute('aria-checked', root.dataset.dsa === 'on');
  syncDsa();
  dsa && dsa.addEventListener('click', e => {
    e.stopPropagation();
    if (root.dataset.dsa === 'on') delete root.dataset.dsa; else root.dataset.dsa = 'on';
    try { localStorage.setItem('cp-dsa', root.dataset.dsa === 'on' ? 'on' : 'off'); } catch (err) {}
    syncDsa();
    document.dispatchEvent(new Event('cp:dsa'));
  });

  /* campus photo slots: <div class="photo" data-photos="hero.jpg"> shows the files that exist */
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
