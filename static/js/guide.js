/* Campus Guide: interactive NUTECH map with search, place cards and walking directions.
   Directions come from /api/guide/route, which runs our Dijkstra on the walkway graph. */
(() => {
  const SVGNS = 'http://www.w3.org/2000/svg';
  const WALK_M_PER_MIN = 80;                       // average walking speed
  const POPULAR = ['library', 'cafeteria', 'admin', 'medical', 'mosque', 'labs', 'exam', 'sports'];
  const G = {data: null, byId: {}, tag: null, sel: null, route: null, vb: null, full: null, anim: null, walker: null};
  const svg = $('#gmap');

  const el = (tag, attrs = {}, html = '') => {
    const n = document.createElementNS(SVGNS, tag);
    for (const [k, v] of Object.entries(attrs)) n.setAttribute(k, v);
    if (html) n.innerHTML = html;
    return n;
  };
  const place = id => G.byId[id];
  const tagOf = id => G.data.tags[place(id).tag];
  const nodeXYg = id => { const p = G.byId[id] || G.data.points.find(t => t.id === id); return [p.x, p.y]; };
  const nodeName = id => (G.byId[id] || G.data.points.find(t => t.id === id)).name;
  const mins = m => Math.max(1, Math.round(m / WALK_M_PER_MIN));

  /* ---------------- camera (SVG viewBox) ---------------- */
  function setVB(v) { G.vb = v; svg.setAttribute('viewBox', `${v.x} ${v.y} ${v.w} ${v.h}`); }
  const aspect = () => { const r = svg.getBoundingClientRect(); return r.width > 10 && r.height > 10 ? r.width / r.height : 2; };
  function fullView() {
    const W = G.data.geo.w, H = G.data.geo.h, R = aspect();
    return R > W / H ? {x: (W - H * R) / 2, y: 0, w: H * R, h: H} : {x: 0, y: (H - W / R) / 2, w: W, h: W / R};
  }
  function clampVB(v) {
    const F = G.full, w = Math.min(F.w * 1.05, Math.max(F.w / 7, v.w)), h = w / aspect();
    const cx = Math.min(F.x + F.w, Math.max(F.x, v.x + v.w / 2)), cy = Math.min(F.y + F.h, Math.max(F.y, v.y + v.h / 2));
    return {x: cx - w / 2, y: cy - h / 2, w, h};
  }
  function flyTo(target, ms = 650) {
    cancelAnimationFrame(G.anim);
    const a = {...G.vb}, b = clampVB(target), t0 = performance.now();
    const ease = t => t < .5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2;
    const step = now => {
      const t = Math.min(1, (now - t0) / ms), e = ease(t);
      setVB({x: a.x + (b.x - a.x) * e, y: a.y + (b.y - a.y) * e, w: a.w + (b.w - a.w) * e, h: a.h + (b.h - a.h) * e});
      if (t < 1) G.anim = requestAnimationFrame(step);
    };
    G.anim = requestAnimationFrame(step);
  }
  function fitBox(x0, y0, x1, y1, pad = 70) {
    const R = aspect(), w0 = x1 - x0 + pad * 2, h0 = y1 - y0 + pad * 2;
    const w = Math.max(w0, h0 * R, 460);
    return {x: (x0 + x1) / 2 - w / 2, y: (y0 + y1) / 2 - w / R / 2, w, h: w / R};
  }
  function focusPlace(id) {
    const p = place(id), R = aspect(), w = 520;
    flyTo({x: p.x - w / 2, y: p.y - w / R / 2, w, h: w / R});
  }
  function zoom(f, cx, cy) {
    const v = G.vb; cx ??= v.x + v.w / 2; cy ??= v.y + v.h / 2;
    const w = v.w * f, h = v.h * f;
    flyTo({x: cx - (cx - v.x) * f, y: cy - (cy - v.y) * f, w, h}, 260);
  }
  function svgPoint(evt) {
    const r = svg.getBoundingClientRect(), v = G.vb;
    const s = Math.max(v.w / r.width, v.h / r.height);          // preserveAspectRatio meet
    const ox = (r.width - v.w / s) / 2, oy = (r.height - v.h / s) / 2;
    return [v.x + (evt.clientX - r.left - ox) * s, v.y + (evt.clientY - r.top - oy) * s, s];
  }
  function bindCamera() {
    svg.addEventListener('wheel', e => {
      e.preventDefault();
      const [x, y] = svgPoint(e);
      const f = e.deltaY > 0 ? 1.18 : 1 / 1.18, v = G.vb;
      cancelAnimationFrame(G.anim);
      setVB(clampVB({x: x - (x - v.x) * f, y: y - (y - v.y) * f, w: v.w * f, h: v.h * f}));
    }, {passive: false});
    let drag = null;
    svg.addEventListener('pointerdown', e => {
      if (e.button !== 0) return;
      drag = {x: e.clientX, y: e.clientY, vb: {...G.vb}, s: svgPoint(e)[2], moved: false};
    });
    window.addEventListener('pointermove', e => {
      if (!drag) return;
      const dx = e.clientX - drag.x, dy = e.clientY - drag.y;
      if (!drag.moved && Math.hypot(dx, dy) < 4) return;
      if (!drag.moved) { drag.moved = true; svg.classList.add('dragging'); svg.setPointerCapture?.(e.pointerId); }
      cancelAnimationFrame(G.anim);
      setVB(clampVB({...drag.vb, x: drag.vb.x - dx * drag.s, y: drag.vb.y - dy * drag.s}));
    });
    window.addEventListener('pointerup', () => {
      if (drag && drag.moved) svg.dataset.justDragged = '1', setTimeout(() => delete svg.dataset.justDragged, 30);
      drag = null; svg.classList.remove('dragging');
    });
    $('#zIn').onclick = () => zoom(1 / 1.45);
    $('#zOut').onclick = () => zoom(1.45);
    $('#zFit').onclick = () => flyTo(G.full);
  }

  /* ---------------- drawing ---------------- */
  function draw() {
    const d = G.data, geo = d.geo;
    G.full = fullView();
    setVB({...G.full});
    window.addEventListener('resize', () => { const c = G.vb, R = aspect(); G.full = fullView(); setVB(clampVB({x: c.x, y: c.y + c.h / 2 - c.w / R / 2, w: c.w, h: c.w / R})); });
    svg.innerHTML = `<defs>${BM_DEFS}
      <filter id="gshadow" x="-20%" y="-20%" width="140%" height="160%"><feDropShadow dx="0" dy="2" stdDeviation="2" flood-opacity=".18"/></filter></defs>
      ${baseMapSVG(geo)}
      <g id="lyEdges"></g><g id="lyDist" class="hidden"></g><g id="lyRoute"></g><g id="lyBld"></g>
      <g id="lyPts" class="hidden"></g><g id="lyIssues"></g><g id="lyMarks"></g><g id="lyWalker"></g>`;

    const gE = $('#lyEdges'), gD = $('#lyDist');
    d.edges.forEach(e => {
      const [x1, y1] = nodeXYg(e.u), [x2, y2] = nodeXYg(e.v);
      gE.appendChild(el('line', {x1, y1, x2, y2, class: 'gwalk'}));
      gD.appendChild(el('text', {x: (x1 + x2) / 2, y: (y1 + y2) / 2 + 3, class: 'gdist'}, `${e.w} m`));
    });

    const gB = $('#lyBld');
    d.places.forEach(p => {
      const [w, h] = geo.footprints[p.id], t = d.tags[p.tag];
      const g = el('g', {class: 'bld' + (p.id === 'residences' ? ' zone' : ''), 'data-id': p.id, tabindex: 0, role: 'button', 'aria-label': p.name});
      g.style.setProperty('--tc', t.color);
      const big = Math.min(w, h) >= 24;
      g.innerHTML = `
        <rect class="ring" x="${p.x - w / 2 - 6}" y="${p.y - h / 2 - 6}" width="${w + 12}" height="${h + 12}" rx="8"/>
        <rect class="body" x="${p.x - w / 2}" y="${p.y - h / 2}" width="${w}" height="${h}" rx="4" filter="url(#gshadow)"/>
        <rect class="roof" x="${p.x - w / 2 + 3}" y="${p.y - h / 2 + 3}" width="${w - 6}" height="${Math.max(3, h * .28)}" rx="2"/>
        ${big ? `<use href="#i-${t.icon}" x="${p.x - 7}" y="${p.y - 5}" width="14" height="14" class="bico"/>` : ''}
        <text class="blab" x="${p.x}" y="${p.y + h / 2 + 12}">${esc(p.name)}</text>
        <title>${esc(p.name)} · ${esc(t.label)}</title>`;
      gB.appendChild(g);
    });
    gB.addEventListener('click', e => {
      if (svg.dataset.justDragged) return;
      const g = e.target.closest('.bld'); if (g) select(g.dataset.id, true);
    });
    gB.addEventListener('keydown', e => { if (e.key === 'Enter') { const g = e.target.closest('.bld'); if (g) select(g.dataset.id, true); } });

    const gP = $('#lyPts');
    d.points.forEach(t => {
      const g = el('g', {class: 'spt'});
      g.style.setProperty('--oc', OFFICE_COLORS[t.office]);
      g.innerHTML = `<rect x="${t.x - 5.5}" y="${t.y - 5.5}" width="11" height="11" rx="2.5" transform="rotate(45 ${t.x} ${t.y})" fill="var(--oc)"/>
        <text x="${t.x}" y="${t.y + 17}" fill="var(--oc)">${esc(t.name)}</text><title>${esc(t.name)} · ${esc(t.office)}</title>`;
      gP.appendChild(g);
    });
    drawIssues();
  }

  function drawIssues() {
    const g = $('#lyIssues'); g.innerHTML = '';
    G.data.places.filter(p => p.issues).forEach(p => {
      const [w, h] = G.data.geo.footprints[p.id];
      const x = p.x + w / 2, y = p.y - h / 2, col = p.critical ? '#E5484D' : '#F2711C';
      const b = el('g', {class: 'gpin'});
      b.innerHTML = `${p.critical ? `<circle class="halo" cx="${x}" cy="${y}" r="9" fill="${col}"/>` : ''}
        <circle cx="${x}" cy="${y}" r="8.5" fill="${col}" stroke="var(--map-halo)" stroke-width="2.5"/>
        <text x="${x}" y="${y + 3.5}">${p.issues}</text><title>${p.issues} open issue${p.issues === 1 ? '' : 's'}</title>`;
      g.appendChild(b);
    });
  }

  /* ---------------- tags, layers ---------------- */
  function buildTags() {
    const box = $('#gTags');
    const used = new Set(G.data.places.map(p => p.tag));
    box.innerHTML = `<button class="tagchip on" data-t="" style="background:var(--brand)">All places</button>` +
      Object.entries(G.data.tags).filter(([k]) => used.has(k)).map(([k, t]) =>
        `<button class="tagchip" data-t="${k}" style="--tc:${t.color}"><i style="background:${t.color}"></i>${esc(t.label)}</button>`).join('');
    box.onclick = e => {
      const b = e.target.closest('.tagchip'); if (!b) return;
      G.tag = b.dataset.t || null;
      $$('.tagchip', box).forEach(c => { const on = c === b; c.classList.toggle('on', on); c.style.background = on ? (c.dataset.t ? G.data.tags[c.dataset.t].color : 'var(--brand)') : ''; });
      applyTag();
    };
  }
  function applyTag() {
    const ids = [];
    $$('#lyBld .bld').forEach(g => {
      const hit = !G.tag || place(g.dataset.id).tag === G.tag;
      g.classList.toggle('dim', !hit);
      if (hit && G.tag) ids.push(g.dataset.id);
    });
    if (ids.length) {
      const fp = G.data.geo.footprints;
      const xs = ids.flatMap(i => [place(i).x - fp[i][0] / 2, place(i).x + fp[i][0] / 2]);
      const ys = ids.flatMap(i => [place(i).y - fp[i][1] / 2, place(i).y + fp[i][1] / 2]);
      flyTo(fitBox(Math.min(...xs), Math.min(...ys), Math.max(...xs), Math.max(...ys), 90));
    }
  }
  function bindLayers() {
    $('#lIssues').onchange = e => $('#lyIssues').classList.toggle('hidden', !e.target.checked);
    $('#lPoints').onchange = e => $('#lyPts').classList.toggle('hidden', !e.target.checked);
    $('#lDist').onchange = e => $('#lyDist').classList.toggle('hidden', !e.target.checked);
  }

  /* ---------------- place card ---------------- */
  function select(id, fly) {
    G.sel = id;
    $$('#lyBld .bld').forEach(g => g.classList.toggle('sel', g.dataset.id === id));
    if (fly) focusPlace(id);
    const p = place(id), t = tagOf(id);
    const issues = p.issues ? `<a class="pill-link warn" href="/tickets?q=${encodeURIComponent(p.name)}">${icon('triangle-alert', 'sm')} ${p.issues} open issue${p.issues > 1 ? 's' : ''} here</a>`
      : `<span class="pill-link ok">${icon('circle-check', 'sm')} No open issues</span>`;
    $('#gPlace').innerHTML = `
      <div class="place-h" style="background:linear-gradient(135deg, ${t.color}, color-mix(in srgb, ${t.color} 55%, #0B1F1A))">
        <svg class="place-art" viewBox="0 0 200 84" preserveAspectRatio="none"><path d="M0 70 Q50 40 100 60 T200 50 V84 H0Z" fill="rgba(255,255,255,.10)"/><path d="M0 78 Q60 58 120 72 T200 66 V84 H0Z" fill="rgba(255,255,255,.08)"/></svg>
        <span class="tagname">${icon(t.icon, 'sm')} ${esc(t.label)}</span>
        <button class="iconbtn close" id="gClose" title="Close">${icon('x', 'sm')}</button>
        <div class="pi" style="background:${t.color}">${icon(t.icon)}</div>
      </div>
      <div class="card-b" style="padding-top:30px">
        <div class="row between" style="align-items:flex-start;gap:10px">
          <div><h3 style="font-size:17px;letter-spacing:-.01em">${esc(p.name)}</h3>
            <div class="muted" style="font-size:12.5px;margin-top:3px;display:flex;gap:6px;align-items:center">${icon('clock', 'sm')} ${esc(p.hours)}</div></div>
          ${p.critical ? '<span class="badge crit" title="Issues here get higher priority">Critical place</span>' : ''}
        </div>
        <p style="margin:12px 0 0;font-size:13.5px;color:var(--text-2);line-height:1.55">${esc(p.desc)}</p>
        <div class="amen">${p.amenities.map(a => `<span>${esc(a)}</span>`).join('')}</div>
        <div style="margin-top:14px">${issues}</div>
        <div class="spots"><div class="lbl">Rooms and spots</div>${p.spots.map(s => `<span>${icon('map-pin', 'sm')} ${esc(s)}</span>`).join('')}</div>
        <div class="row" style="gap:8px;margin-top:16px">
          <button class="btn primary" id="gHere" style="flex:1;justify-content:center">${icon('navigation', 'sm')} Get directions</button>
          ${G.data.can_report ? `<a class="btn" href="/report?building=${p.id}" style="flex:1;justify-content:center">${icon('plus', 'sm')} Report an issue</a>` : ''}
        </div>
      </div>`;
    $('#gPlace').classList.add('fade-in');
    $('#gClose').onclick = () => { G.sel = null; $$('#lyBld .bld').forEach(g => g.classList.remove('sel')); renderPopular(); };
    $('#gHere').onclick = () => { $('#gTo').value = id; if ($('#gFrom').value === id) $('#gFrom').value = id === 'main_gate' ? 'library' : 'main_gate'; go(); };
  }
  function renderPopular() {
    $('#gPlace').innerHTML = `<div class="card-b">
      <div style="font-weight:700;margin-bottom:10px">Popular places</div>
      <div class="popular" id="gPopular">${POPULAR.filter(place).map(id => { const t = tagOf(id); return `<button data-id="${id}"><i style="background:${t.color}"></i>${esc(place(id).name)}</button>`; }).join('')}</div>
      <div class="note" style="margin-top:14px">Select a building on the map to see its opening hours and facilities, or choose a destination above for walking directions. Scroll to zoom, drag to move.</div></div>`;
    $('#gPopular').onclick = e => { const b = e.target.closest('button[data-id]'); if (b) select(b.dataset.id, true); };
  }

  /* ---------------- search: our Trie (rooms/spots) + place names ---------------- */
  let acTimer = null, acItems = [], acOn = -1;
  function bindSearch() {
    const q = $('#gq'), box = $('#gres');
    q.addEventListener('input', () => { clearTimeout(acTimer); acTimer = setTimeout(runSearch, 120); });
    q.addEventListener('focus', () => { if (q.value.trim()) runSearch(); });
    q.addEventListener('keydown', e => {
      if (box.classList.contains('hidden')) return;
      if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
        e.preventDefault();
        acOn = (acOn + (e.key === 'ArrowDown' ? 1 : -1) + acItems.length) % acItems.length;
        $$('div', box).forEach((d, i) => d.classList.toggle('on', i === acOn));
      } else if (e.key === 'Enter') { e.preventDefault(); pick(Math.max(0, acOn)); }
      else if (e.key === 'Escape') box.classList.add('hidden');
    });
    box.addEventListener('mousedown', e => { const d = e.target.closest('[data-i]'); if (d) { e.preventDefault(); pick(+d.dataset.i); } });
    document.addEventListener('click', e => { if (!e.target.closest('.gsearch')) box.classList.add('hidden'); });
    document.addEventListener('keydown', e => {
      if (e.key === '/' && document.activeElement.tagName !== 'INPUT' && document.activeElement.tagName !== 'SELECT') { e.preventDefault(); q.focus(); }
    });
  }
  async function runSearch() {
    const term = $('#gq').value.trim().toLowerCase(), box = $('#gres');
    if (!term) { box.classList.add('hidden'); return; }
    const words = term.split(/\s+/);
    const hay = p => [p.name, G.data.tags[p.tag].label, ...p.amenities].join(' ').toLowerCase();
    const places = G.data.places.filter(p => words.every(w => hay(p).includes(w))).slice(0, 5).map(p => ({kind: 'place', id: p.id, label: p.name, sub: G.data.tags[p.tag].label}));
    let spots = [];
    try {
      const r = await api('/api/autocomplete?q=' + encodeURIComponent(term));
      spots = r.results.map(x => ({kind: 'spot', id: x.building, spot: x.spot, label: x.label, sub: 'Room / spot'}));
    } catch (e) {}
    const seen = new Set();
    acItems = [...places, ...spots].filter(x => { const k = x.label; if (seen.has(k)) return false; seen.add(k); return true; }).slice(0, 8);
    acOn = -1;
    box.innerHTML = acItems.length ? acItems.map((x, i) => {
      const t = tagOf(x.id);
      return `<div data-i="${i}"><span class="dot" style="background:${t.color}"></span><span style="flex:1">${esc(x.label)}</span><small class="muted">${x.sub}</small></div>`;
    }).join('') + `<div class="gres-foot">${icon('binary', 'sm')} Room search uses our Trie, O(length of query)</div>`
      : `<div class="gres-empty">No results for “${esc(term)}”.</div>`;
    box.classList.remove('hidden');
  }
  function pick(i) {
    const x = acItems[i]; if (!x) return;
    $('#gres').classList.add('hidden');
    $('#gq').value = x.label;
    select(x.id, true);
    $('#gTo').value = x.id;
  }

  /* ---------------- directions ---------------- */
  function fillSelects() {
    const opts = [...G.data.places].sort((a, b) => a.name.localeCompare(b.name)).map(p => `<option value="${p.id}">${esc(p.name)}</option>`).join('');
    $('#gFrom').innerHTML = opts; $('#gTo').innerHTML = opts;
    $('#gFrom').value = 'main_gate'; $('#gTo').value = 'library';
    $('#gSwap').onclick = () => { const a = $('#gFrom').value; $('#gFrom').value = $('#gTo').value; $('#gTo').value = a; if (G.route) go(); };
    $('#gGo').onclick = go;
    $('#gReplay').onclick = () => G.route && animateRoute(G.route);
  }
  function turnOf(a, b, c) {
    const v1 = [b[0] - a[0], b[1] - a[1]], v2 = [c[0] - b[0], c[1] - b[1]];
    const ang = Math.atan2(v1[0] * v2[1] - v1[1] * v2[0], v1[0] * v2[0] + v1[1] * v2[1]) * 180 / Math.PI;  // + = clockwise = right (y down)
    const A = Math.abs(ang);
    if (A < 25) return {txt: 'Continue straight', ic: 'arrow-up'};
    const side = ang > 0 ? 'right' : 'left';
    if (A < 60) return {txt: `Bear ${side}`, ic: `corner-up-${side}`};
    if (A > 150) return {txt: 'Turn around', ic: 'undo-2'};
    return {txt: `Turn ${side}`, ic: `corner-up-${side}`};
  }
  function edgeW(u, v) { const e = G.data.edges.find(e => (e.u === u && e.v === v) || (e.u === v && e.v === u)); return e ? e.w : 0; }
  async function go() {
    const a = $('#gFrom').value, b = $('#gTo').value;
    if (a === b) return toast('Choose another destination', 'The start and destination are the same.', 'warn');
    let r;
    try { r = await api(`/api/guide/route?from=${a}&to=${b}`); } catch (e) { return toast("Couldn't find a route", e.message, 'error'); }
    G.route = r;
    const pts = r.path.map(nodeXYg);
    const legs = r.path.slice(1).map((n, i) => edgeW(r.path[i], n));
    const steps = [{ic: 'circle-dot', txt: `Start at <b>${esc(nodeName(r.path[0]))}</b>`, sub: `Head towards ${esc(nodeName(r.path[1]))}`, d: legs[0]}];
    for (let i = 1; i < r.path.length - 1; i++) {
      const tr = turnOf(pts[i - 1], pts[i], pts[i + 1]);
      steps.push({ic: tr.ic, txt: `${tr.txt} at <b>${esc(nodeName(r.path[i]))}</b>`, sub: `then walk ${legs[i]} m`, d: legs[i]});
    }
    steps.push({ic: 'flag', txt: `Arrive at <b>${esc(nodeName(b))}</b>`, sub: place(b).hours, d: 0});
    G.route.steps = steps; G.route.pts = pts; G.route.legs = legs;
    $('#gSum').innerHTML = `<div class="summary fade-in">
      <div><b>${r.distance}<span style="font-size:12px;font-weight:600"> m</span></b><small>Walking distance</small></div>
      <div><b>${mins(r.distance)}<span style="font-size:12px;font-weight:600"> min</span></b><small>On foot</small></div>
      <div><b>${new Date(Date.now() + Math.ceil(r.distance / 80) * 60000).toLocaleTimeString([], {hour: '2-digit', minute: '2-digit'})}</b><small>Arrival</small></div></div>
      <div class="algo-note dsa-only">${icon('cpu', 'sm')} Dijkstra with our min-heap settled ${r.settled} of ${G.data.places.length + G.data.points.length} places in ${r.ms} ms</div>`;
    $('#gSteps').innerHTML = steps.map((s, i) => `<li data-i="${i}"><span class="si">${icon(s.ic, 'sm')}</span><div>${s.txt}<br><small>${esc(s.sub || '')}</small></div><small>${s.d ? s.d + ' m' : ''}</small></li>`).join('');
    $('#gAlerts').innerHTML = r.alerts.length ? `<div class="lbl" style="margin-top:12px">Issues on this route</div>` + r.alerts.map(x =>
      `<a class="alert-row" href="/tickets/${x.id}">${icon('triangle-alert', 'sm')}<div><b>${esc(x.msg)}</b><br><span class="muted">${esc(x.name)} · ${esc(x.spot)} · ${x.id}</span></div></a>`).join('')
      : `<div class="ok-row">${icon('circle-check', 'sm')} No hazards reported on this route.</div>`;
    $('#gStepsCard').classList.remove('hidden');
    $$('#lyBld .bld').forEach(g => g.classList.toggle('sel', g.dataset.id === b));
    const xs = pts.map(p => p[0]), ys = pts.map(p => p[1]);
    flyTo(fitBox(Math.min(...xs), Math.min(...ys), Math.max(...xs), Math.max(...ys), 80), 700);
    setTimeout(() => animateRoute(G.route), 380);
  }
  function animateRoute(r) {
    cancelAnimationFrame(G.walker);
    const gR = $('#lyRoute'), gM = $('#lyMarks'), gW = $('#lyWalker');
    const d = r.pts.map((p, i) => (i ? 'L' : 'M') + p[0] + ' ' + p[1]).join(' ');
    gR.innerHTML = `<path class="groute-glow" d="${d}"/><path class="groute" d="${d}"/><path class="groute-dash" d="${d}"/>`;
    const [sx, sy] = r.pts[0], [ex, ey] = r.pts[r.pts.length - 1];
    gM.innerHTML = `<g class="you"><circle class="pulse-c" cx="${sx}" cy="${sy}" r="11" fill="#3D7BE0" opacity=".35"/><circle cx="${sx}" cy="${sy}" r="6.5" fill="#3D7BE0" stroke="#fff" stroke-width="2.5"/></g>
      <g class="dest" transform="translate(${ex},${ey})"><path d="M0 0 C-2 -6 -11 -11 -11 -20 A11 11 0 1 1 11 -20 C11 -11 2 -6 0 0Z" fill="#E5484D" stroke="#fff" stroke-width="2"/><circle cy="-20" r="4.2" fill="#fff"/></g>`;
    const main = gR.querySelector('.groute'), L = main.getTotalLength();
    [main, gR.querySelector('.groute-glow')].forEach(p => { p.style.strokeDasharray = L; p.style.strokeDashoffset = L; });
    gR.querySelector('.groute-dash').style.opacity = 0;
    gW.innerHTML = `<circle class="walker-halo" r="13" fill="#3D7BE0" opacity=".25"/><circle class="walker" r="7" fill="#fff" stroke="#3D7BE0" stroke-width="3.5"/>`;
    const cum = [0]; r.pts.slice(1).forEach((p, i) => cum.push(cum[i] + Math.hypot(p[0] - r.pts[i][0], p[1] - r.pts[i][1])));
    const dur = Math.min(5200, Math.max(1800, L * 6)), t0 = performance.now();
    const items = $$('#gSteps li');
    const tick = now => {
      const t = Math.min(1, (now - t0) / dur), e = t < .5 ? 2 * t * t : 1 - Math.pow(-2 * t + 2, 2) / 2, at = L * e;
      [main, gR.querySelector('.groute-glow')].forEach(p => p.style.strokeDashoffset = L - at);
      const pt = main.getPointAtLength(at);
      gW.setAttribute('transform', `translate(${pt.x},${pt.y})`);
      let k = cum.findIndex(c => c > at + .01); if (k < 0) k = cum.length; k = Math.max(0, k - 1);
      if (t >= 1) k = items.length - 1;
      items.forEach((li, i) => { li.classList.toggle('on', i === k); li.classList.toggle('done', i < k); });
      if (t < 1) G.walker = requestAnimationFrame(tick);
      else { main.style.strokeDasharray = ''; gR.querySelector('.groute-dash').style.opacity = ''; gW.innerHTML = ''; }
    };
    G.walker = requestAnimationFrame(tick);
  }

  /* ---------------- start ---------------- */
  (async () => {
    G.data = await api('/api/guide');
    G.data.places.forEach(p => G.byId[p.id] = p);
    draw(); buildTags(); bindLayers(); bindCamera(); bindSearch(); fillSelects(); renderPopular();
    const q = new URLSearchParams(location.search);
    if (q.get('to') && place(q.get('to'))) { $('#gTo').value = q.get('to'); if (q.get('from') && place(q.get('from'))) $('#gFrom').value = q.get('from'); go(); }
    else if (q.get('place') && place(q.get('place'))) select(q.get('place'), true);
    else setTimeout(() => flyTo(fitBox(560, 70, 1000, 470, 20), 1100), 500);   // glide into the main academic area
  })();
})();
