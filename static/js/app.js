/* CampusPulse shared front-end helpers */
const CSRF = document.querySelector('meta[name=csrf]').content;
const $ = (s, r = document) => r.querySelector(s);
const $$ = (s, r = document) => [...r.querySelectorAll(s)];
const esc = s => String(s ?? '').replace(/[&<>"']/g, c => ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'}[c]));
const icon = (n, cls = '') => `<svg class="ic ${cls}"><use href="#i-${n}"/></svg>`;

async function api(url, body) {
  const opt = body === undefined ? {} : {method: 'POST', headers: {'Content-Type': 'application/json', 'X-CSRF-Token': CSRF}, body: JSON.stringify(body)};
  const r = await fetch(url, opt);
  let data = {};
  try { data = await r.json(); } catch (e) {}
  if (data && data._dsa && window.dsaInspect) window.dsaInspect(url, body === undefined ? 'GET' : 'POST', data._dsa);
  if (!r.ok || data.ok === false) throw new Error(data.error || `Something went wrong (error ${r.status}). Please try again.`);
  return data;
}

/* ---------- time helpers (server clock may be fast-forwarded) ---------- */
let SERVER_SKEW = 0;  // server_now - client_now, in seconds
const nowS = () => Date.now() / 1000 + SERVER_SKEW;
function ago(ts) {
  const d = nowS() - ts;
  if (d < 60) return 'just now';
  if (d < 3600) return Math.floor(d / 60) + ' min ago';
  if (d < 86400) return Math.floor(d / 3600) + ' h ago';
  return Math.floor(d / 86400) + ' d ago';
}
function dur(sec) {
  const neg = sec < 0; sec = Math.abs(sec);
  const d = Math.floor(sec / 86400), h = Math.floor(sec % 86400 / 3600), m = Math.floor(sec % 3600 / 60), s = Math.floor(sec % 60);
  const t = d ? `${d}d ${h}h` : h ? `${h}h ${String(m).padStart(2, '0')}m` : `${m}m ${String(s).padStart(2, '0')}s`;
  return neg ? `${t} overdue` : t;
}
function fmtDate(ts) {
  return new Date(ts * 1000).toLocaleString([], {day: '2-digit', month: 'short', hour: '2-digit', minute: '2-digit'});
}
function tickCountdowns() {
  $$('[data-due]').forEach(el => {
    const left = +el.dataset.due - nowS();
    el.textContent = dur(left);
    el.classList.toggle('late', left < 0);
  });
}
setInterval(tickCountdowns, 1000);

/* ---------- badges ---------- */
const SEV = {4: 'Critical', 3: 'High', 2: 'Medium', 1: 'Low'};
const sevBadge = s => `<span class="badge sev-${s}"><span class="d"></span>${SEV[s]}</span>`;
const stBadge = s => `<span class="badge st-${s.replace(' ', '')}">${s}</span>`;
const lvlBadge = l => l > 1 ? `<span class="badge ${l >= 3 ? 'lvl' : 'lvl-2'}" title="${['', '', 'Head of office', 'Faculty monitor', 'Rector'][l] || ''}">${icon(l >= 4 ? 'landmark' : 'flame', 'sm')} ${l >= 4 ? 'L4 · Rector' : 'L' + l}</span>` : '';

function ticketRow(t, opts = {}) {
  const right = opts.right ? opts.right(t)
    : `<div class="t-r"><span class="votes" title="Students who reported this">${icon('thumbs-up', 'sm')} ${t.reports}</span><span>${fmtDate(t.created_at)}</span></div>`;
  return `<a class="trow" href="/tickets/${t.id}">
    <div class="cat-ic">${icon(t.icon)}</div>
    <div style="min-width:0">
      <div class="t1"><span class="tid">${t.id}</span> ${esc(t.category_label)} ${sevBadge(t.severity)} ${stBadge(t.status)} ${lvlBadge(t.level)}</div>
      <div class="t2"><span>${icon('map-pin', 'sm')} ${esc(t.location)}</span><span>${icon('building-2', 'sm')} ${esc(t.office)}</span>
        ${t.is_open ? `<span title="Time left before the deadline">${icon('timer', 'sm')} <span class="countdown" data-due="${t.due_at}">${dur(t.due_at - nowS())}</span></span>` : ''}</div>
    </div>
    <div>${right}</div></a>`;
}

/* ---------- toasts ---------- */
function toast(title, msg = '', level = 'info') {
  const ics = {success: 'circle-check', danger: 'triangle-alert', warn: 'triangle-alert', info: 'info'};
  const el = document.createElement('div');
  el.className = `toast ${level}`;
  el.innerHTML = `${icon(ics[level] || 'info')}<div><b>${esc(title)}</b><span>${esc(msg)}</span></div>`;
  $('#toasts').appendChild(el);
  setTimeout(() => { el.style.transition = 'opacity .4s, transform .4s'; el.style.opacity = 0; el.style.transform = 'translateY(8px)'; }, 5200);
  setTimeout(() => el.remove(), 5700);
}

/* ---------- notifications (polled; delivered from the server's FIFO queue) ---------- */
let lastNotif = 0, notifInit = false;
const notifIcon = {danger: 'triangle-alert', success: 'circle-check', warn: 'flame', info: 'bell'};
async function pollNotifications() {
  try {
    const d = await api('/api/notifications?since=' + lastNotif);
    SERVER_SKEW = d.now - Date.now() / 1000;
    const chip = $('#clockChip');
    chip.classList.toggle('on', Math.abs(d.offset_hours) > 0.01);
    chip.querySelector('span').textContent = `Demo clock +${d.offset_hours} h`;
    $('#bellDot').textContent = d.unread;
    $('#bellDot').classList.toggle('hidden', !d.unread);
    $('#bellList').innerHTML = d.items.length ? d.items.map(n => `
      <a class="n ${n.read ? '' : 'unread'}" href="${n.ticket_id ? '/tickets/' + n.ticket_id : '#'}">
        <span class="lv-${n.level}">${icon(notifIcon[n.level] || 'bell')}</span>
        <div>${esc(n.message)}<small>${ago(n.created_at)}</small></div></a>`).join('') : '<div class="empty">No notifications yet</div>';
    if (notifInit) d.new.slice().reverse().forEach(n => toast(n.level === 'danger' ? 'Alert' : 'Update', n.message, n.level));
    lastNotif = Math.max(lastNotif, d.latest);
    notifInit = true;
    document.dispatchEvent(new CustomEvent('cp:poll', {detail: d}));
  } catch (e) { /* offline or logged out */ }
}
$('#bellBtn').onclick = e => { e.stopPropagation(); $('#bellDrop').classList.toggle('hidden'); };
document.addEventListener('click', e => { if (!e.target.closest('#bellDrop')) $('#bellDrop').classList.add('hidden'); });
$('#markRead').onclick = async () => { await api('/api/notifications/read', {}); pollNotifications(); };
pollNotifications();
setInterval(pollNotifications, 4000);

/* ---------- theme ---------- */
/* four themes: light, dark, emerald (light base) and ocean (dark base); the palette re-tokenises the base */
const THEMES = {light: ['light', ''], dark: ['dark', ''], emerald: ['light', 'emerald'], ocean: ['dark', 'ocean']};
function currentTheme() { try { const t = localStorage.getItem('cp-theme'); if (THEMES[t]) return t; } catch (e) {} return document.documentElement.dataset.theme === 'dark' ? 'dark' : 'light'; }
function setTheme(t) {
  if (!THEMES[t]) t = 'light';
  const d = document.documentElement;
  d.dataset.theme = THEMES[t][0];
  if (THEMES[t][1]) d.dataset.palette = THEMES[t][1]; else delete d.dataset.palette;
  try { localStorage.setItem('cp-theme', t); } catch (e) {}
  document.dispatchEvent(new CustomEvent('cp:theme', {detail: t}));
}
const cssVar = n => getComputedStyle(document.documentElement).getPropertyValue(n).trim();

/* ---------- modal ---------- */
function modal(html) {
  const bg = document.createElement('div');
  bg.className = 'modal-bg';
  bg.innerHTML = `<div class="modal">${html}</div>`;
  bg.addEventListener('click', e => { if (e.target === bg || e.target.closest('[data-close]')) bg.remove(); });
  document.body.appendChild(bg);
  return bg;
}

/* ---------- campus map renderer (shared by report, ticket, map, lab) ---------- */
let META = null;
async function meta() { if (!META) META = await api('/api/meta'); return META; }
const OFFICE_COLORS = {'Maintenance': '#F2711C', 'Electrical': '#D99A06', 'IT Services': '#3D7BE0', 'Housekeeping': '#14A383', 'Security': '#7C5CE0', 'Hostel Administration': '#D9468F'};

function nodeXY(m, id) {
  const b = m.buildings.find(x => x.id === id) || m.teams.find(x => x.id === id);
  return b ? [b.x, b.y] : [0, 0];
}

/* corner of a building footprint, for badges and labels */
function cornerXY(m, id) {
  const [x, y] = nodeXY(m, id), f = m.geo && m.geo.footprints[id];
  return f ? [x + f[0] / 2, y - f[1] / 2] : [x, y - 10];
}

/* ---------- real NUTECH base map (OpenStreetMap geometry, see src/campus_data.cpp) ---------- */
const NS_SVG = 'http://www.w3.org/2000/svg';
const ptsAttr = pts => pts.map(p => p.join(',')).join(' ');
function seeded(n) { let s = n; return () => (s = (s * 16807) % 2147483647) / 2147483647; }

/* returns an SVG string: ground, outside roads, campus, tree belts, pitches, lawns, internal roads */
function baseMapSVG(geo) {
  const W = geo.w, H = geo.h, B = geo.boundary;
  const rnd = seeded(7);
  // tree belt along the long east edge (B[1] -> B[2]) and dots of trees scattered on the lawns
  const trees = [];
  const belt = (p, q, n, off) => {
    const dx = q[0] - p[0], dy = q[1] - p[1], L = Math.hypot(dx, dy), nx = -dy / L, ny = dx / L;
    for (let i = 0; i < n; i++) {
      const t = (i + rnd() * .6) / n, o = off + rnd() * 10;
      trees.push([p[0] + dx * t + nx * o, p[1] + dy * t + ny * o, 4 + rnd() * 3.5]);
    }
  };
  belt(B[1], B[2], 70, -9); belt(B[2], B[3], 22, -7); belt(B[0], B[1], 18, 8);
  const treeSvg = trees.map(([x, y, r]) => `<circle cx="${x.toFixed(1)}" cy="${y.toFixed(1)}" r="${r.toFixed(1)}"/>`).join('');
  const pitch = geo.pitches.map(p => `<polygon class="bm-pitch" points="${ptsAttr(p.pts)}"><title>${p.name}</title></polygon>`).join('');
  const pitchLabels = geo.pitches.filter(p => p.name.length > 6).map(p => {
    const cx = p.pts.reduce((a, q) => a + q[0], 0) / p.pts.length, cy = p.pts.reduce((a, q) => a + q[1], 0) / p.pts.length;
    return `<text class="bm-plabel" x="${cx.toFixed(0)}" y="${(cy + 3).toFixed(0)}">${p.name}</text>`;
  }).join('');
  const outer = geo.outer.map(r => `<polyline class="bm-out-edge ${r.name === 'IJP Road' ? 'major' : ''}" points="${ptsAttr(r.pts)}"/>`).join('')
    + geo.outer.map(r => `<polyline class="bm-out ${r.name === 'IJP Road' ? 'major' : ''}" points="${ptsAttr(r.pts)}"/>`).join('');
  const roads = geo.roads.map(r => `<polyline class="bm-road-edge" points="${ptsAttr(r.pts)}"/>`).join('')
    + geo.roads.map(r => `<polyline class="bm-road" points="${ptsAttr(r.pts)}"/>`).join('');
  const g = geo.garden;
  const ijp = geo.outer.find(r => r.name === 'IJP Road').pts;
  const n = geo.north;
  return `
  <rect x="${-W}" y="${-H}" width="${3 * W}" height="${3 * H}" fill="var(--map-bg)"/>
  <rect x="${-W}" y="${-H}" width="${3 * W}" height="${3 * H}" fill="url(#bm-fields)"/>
  <g>${outer}</g>
  <text class="bm-roadname" transform="translate(${ijp[2][0] + 14},${H / 2 + 40}) rotate(${(Math.atan2(ijp[5][1] - ijp[0][1], ijp[5][0] - ijp[0][0]) * 180 / Math.PI).toFixed(1)})">IJP ROAD</text>
  <polygon class="bm-campus" points="${ptsAttr(B)}"/>
  <polygon class="bm-ground" points="${ptsAttr(geo.open_ground)}"/>
  <g class="bm-pitches">${pitch}</g>
  <circle class="bm-lawn" cx="${g.c[0]}" cy="${g.c[1]}" r="${g.r}"/>
  <circle class="bm-plaza" cx="${g.c[0]}" cy="${g.c[1]}" r="${g.r * .32}"/>
  <path class="bm-walk" d="M${g.c[0] - g.r} ${g.c[1]}H${g.c[0] + g.r}M${g.c[0]} ${g.c[1] - g.r}V${g.c[1] + g.r}"/>
  <g>${roads}</g>
  <g class="bm-houses">${(geo.houses || []).map(([x, y]) => `<rect x="${x - 6}" y="${y - 5}" width="12" height="10" rx="1.5"/>`).join('')}</g>
  <g class="bm-trees">${treeSvg}</g>
  ${pitchLabels}
  <text class="bm-plabel" x="${g.c[0]}" y="${g.c[1] + g.r + 11}">Central Lawn</text>
  <g transform="translate(36,32) rotate(${(Math.atan2(n[0], -n[1]) * 180 / Math.PI).toFixed(1)})" class="bm-north"><circle r="15"/><path d="M0 -11L5 4L0 1.5L-5 4Z"/><text y="-17" transform="rotate(${(-Math.atan2(n[0], -n[1]) * 180 / Math.PI).toFixed(1)} 0 -21)">N</text></g>
  <g transform="translate(70,${H - 22})" class="bm-scale"><path d="M0 0h${(100 * geo.scale).toFixed(1)}"/><path d="M0 -4v8M${(50 * geo.scale).toFixed(1)} -3v6M${(100 * geo.scale).toFixed(1)} -4v8"/><text x="${(100 * geo.scale + 8).toFixed(1)}" y="4">100 m</text></g>`;
}
const BM_DEFS = `<pattern id="bm-fields" width="14" height="14" patternUnits="userSpaceOnUse" patternTransform="rotate(32)"><path d="M0 7H14" stroke="var(--map-grid)" stroke-width="1"/></pattern>
  <filter id="glow" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="4" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>`;

/* draws the campus into an <svg> element; returns helpers to highlight paths */
function drawCampus(svg, m, opt = {}) {
  const geo = m.geo;
  svg.setAttribute('viewBox', opt.viewBox || `0 0 ${geo.w} ${geo.h}`);
  svg.innerHTML = `<defs>${BM_DEFS}</defs>${baseMapSVG(geo)}
  <g class="m-edges"></g><g class="m-path"></g><g class="m-nodes"></g><g class="m-pins"></g><g class="m-labels"></g>`;
  const gE = svg.querySelector('.m-edges'), gN = svg.querySelector('.m-nodes'), gL = svg.querySelector('.m-labels');
  const edgeEls = {};
  m.edges.forEach(e => {
    const [x1, y1] = nodeXY(m, e.u), [x2, y2] = nodeXY(m, e.v);
    const l = document.createElementNS(NS_SVG, 'line');
    Object.entries({x1, y1, x2, y2, class: 'm-edge'}).forEach(([k, v]) => l.setAttribute(k, v));
    gE.appendChild(l);
    edgeEls[e.u + '|' + e.v] = edgeEls[e.v + '|' + e.u] = l;
    if (opt.weights) {
      const t = document.createElementNS(NS_SVG, 'text');
      t.setAttribute('x', (x1 + x2) / 2); t.setAttribute('y', (y1 + y2) / 2 + 3);
      t.setAttribute('class', 'm-w'); t.textContent = e.w;
      gL.appendChild(t);
    }
  });
  const nodeEls = {};
  m.buildings.forEach(b => {
    const [w, h] = geo.footprints[b.id];
    const g = document.createElementNS(NS_SVG, 'g');
    g.setAttribute('class', 'm-b' + (b.critical ? ' crit' : '') + (b.id === 'residences' ? ' zone' : ''));
    g.dataset.id = b.id;
    g.innerHTML = `<rect x="${b.x - w / 2}" y="${b.y - h / 2}" width="${w}" height="${h}" rx="3"/>
      <text x="${b.x}" y="${b.y + h / 2 + 12}">${esc(b.name)}</text><title>${esc(b.name)}</title>`;
    gN.appendChild(g);
    nodeEls[b.id] = g;
  });
  m.teams.forEach(t => {
    const g = document.createElementNS(NS_SVG, 'g');
    g.setAttribute('class', 'm-t');
    g.dataset.id = t.id;
    g.style.setProperty('--oc', OFFICE_COLORS[t.office]);
    g.innerHTML = `<rect x="${t.x - 6}" y="${t.y - 6}" width="12" height="12" rx="3" transform="rotate(45 ${t.x} ${t.y})"/>
      <text x="${t.x}" y="${t.y + 19}">${esc(t.name)}</text><title>${esc(t.name)} (${esc(t.office)})</title>`;
    gN.appendChild(g);
    nodeEls[t.id] = g;
  });
  if (opt.onClick) gN.addEventListener('click', e => { const g = e.target.closest('g[data-id]'); if (g) opt.onClick(g.dataset.id); });

  function showPath(path, animate = true) {
    const gp = svg.querySelector('.m-path');
    gp.innerHTML = '';
    if (!path || path.length < 2) return;
    const pts = path.map(id => nodeXY(m, id).join(',')).join(' ');
    const pl = document.createElementNS(NS_SVG, 'polyline');
    pl.setAttribute('points', pts);
    pl.setAttribute('class', 'm-route');
    gp.appendChild(pl);
    if (animate) {
      const len = pl.getTotalLength();
      pl.style.strokeDasharray = len; pl.style.strokeDashoffset = len;
      pl.getBoundingClientRect();
      pl.style.transition = 'stroke-dashoffset 1.1s ease-in-out';
      pl.style.strokeDashoffset = 0;
      setTimeout(() => { pl.style.strokeDasharray = ''; pl.classList.add('flow'); }, 1150);
    } else pl.classList.add('flow');
    Object.values(nodeEls).forEach(n => n.classList.remove('src', 'dst', 'onpath'));
    path.forEach(id => nodeEls[id] && nodeEls[id].classList.add('onpath'));
    nodeEls[path[0]] && nodeEls[path[0]].classList.add('src');
    nodeEls[path[path.length - 1]] && nodeEls[path[path.length - 1]].classList.add('dst');
  }
  return {svg, nodeEls, edgeEls, showPath};
}

/* ---------- Ctrl+K command palette: jump to any page, place or ticket ---------- */
(() => {
  let box = null, items = [], on = 0, places = null;
  async function open() {
    if (box) return;
    if (!places) { try { places = (await meta()).buildings; } catch (e) { places = []; } }
    box = document.createElement('div');
    box.className = 'cmdk-bg';
    box.innerHTML = `<div class="cmdk"><div class="cmdk-in">${icon('search')}<input placeholder="Search pages, places or tickets, e.g. CP-1042" autocomplete="off"><span class="kbd">Esc</span></div><div class="cmdk-list"></div>
      <div class="cmdk-foot"><span><span class="kbd">↑</span><span class="kbd">↓</span> move</span><span><span class="kbd">Enter</span> open</span></div></div>`;
    document.body.appendChild(box);
    const inp = box.querySelector('input');
    inp.oninput = () => render(inp.value);
    inp.onkeydown = e => {
      if (e.key === 'ArrowDown' || e.key === 'ArrowUp') { e.preventDefault(); on = (on + (e.key === 'ArrowDown' ? 1 : -1) + items.length) % items.length; paint(); }
      else if (e.key === 'Enter' && items[on]) location.href = items[on].href;
      else if (e.key === 'Escape') close();
    };
    box.onclick = e => { const a = e.target.closest('[data-i]'); if (a) location.href = items[+a.dataset.i].href; else if (e.target === box) close(); };
    render(''); inp.focus();
  }
  function close() { box && box.remove(); box = null; }
  function render(q) {
    q = q.trim().toLowerCase();
    const pages = $$('.nav.tabs a').map(a => ({ic: a.dataset.icon || 'arrow-up-right', label: a.textContent.trim(), sub: 'Page', href: a.getAttribute('href')}));
    const pl = places.map(b => ({ic: 'map-pin', label: b.name, sub: 'View on campus guide', href: '/guide?place=' + b.id}));
    const dir = places.map(b => ({ic: 'navigation', label: 'Directions to ' + b.name, sub: 'From the Main Gate', href: '/guide?from=main_gate&to=' + b.id}));
    const m = q.match(/^c[cp]-?(\d{3,5})$/);
    const tk = m ? [{ic: 'list-checks', label: 'Open ticket CP-' + m[1], sub: 'Ticket', href: '/tickets/CP-' + m[1]}] : [];
    const all = [...tk, ...pages, ...pl, ...(q ? dir : [])];
    items = (q ? all.filter(x => x.label.toLowerCase().includes(q)) : all).slice(0, 9);
    if (q && !m) items.push({ic: 'search', label: `Search tickets for “${q}”`, sub: 'Full-text search', href: '/tickets?q=' + encodeURIComponent(q)});
    on = 0; paint();
  }
  function paint() {
    box.querySelector('.cmdk-list').innerHTML = items.map((x, i) =>
      `<div data-i="${i}" class="${i === on ? 'on' : ''}">${icon(x.ic, 'sm')}<span>${esc(x.label)}</span><small>${esc(x.sub)}</small></div>`).join('') || '<div class="muted" style="padding:14px">No results</div>';
  }
  document.addEventListener('keydown', e => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); box ? close() : open(); }
  });
  const ts = $('.top-search');
  if (ts) { ts.insertAdjacentHTML('beforeend', '<span class="kbd cmdk-hint">Ctrl K</span>'); ts.querySelector('.cmdk-hint').onclick = open; }
  window.openCmdk = open;
})();
