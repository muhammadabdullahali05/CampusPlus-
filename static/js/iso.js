/* Isometric campus map: the real NUTECH layout (src/campus_data.cpp) drawn as an illustrated 3D campus.
   Buildings are extruded footprints with window bands, labelled with callouts; roads, lawns, trees and
   parking sit on a tilted ground plane. Same interface as the flat map (nodeEls, edgeEls, showPath),
   so routing, clicks and ticket pins keep working. Pass {flat: true} to drawCampus for the plan view. */
(() => {
  const flatDraw = drawCampus, flatNode = nodeXY, flatCorner = cornerXY;
  const A = -20 * Math.PI / 180, K = 0.62, CA = Math.cos(A), SA = Math.sin(A);
  const P = ([x, y]) => [x * CA - y * SA, (x * SA + y * CA) * K];
  const f1 = v => Math.round(v * 10) / 10;
  const pts = arr => arr.map(p => f1(p[0]) + ',' + f1(p[1])).join(' ');
  const up = ([x, y], h) => [x, y - h];
  const lerp = (p, q, t) => [p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t];
  const hash = s => [...s].reduce((a, c) => (a * 31 + c.charCodeAt(0)) >>> 0, 7);
  const NAMES_SHORT = {residences: 'Faculty Residences'};

  /* building heights (px on screen): taller for teaching blocks and hostels */
  const HEIGHT = {acad_a: 40, acad_b: 36, admin: 32, exam: 26, labs: 32, library: 30, auditorium: 28, hostel_a: 38, hostel_b: 38,
    cafeteria: 18, medical: 20, mosque: 20, sports: 24, main_gate: 12, parking: 0, residences: 0};

  function geomOf(m, id) {
    const b = m.buildings.find(x => x.id === id);
    if (!b) return null;
    const [w, h] = m.geo.footprints[id];
    const g = [[b.x - w / 2, b.y - h / 2], [b.x + w / 2, b.y - h / 2], [b.x + w / 2, b.y + h / 2], [b.x - w / 2, b.y + h / 2]].map(P);
    const c = P([b.x, b.y]);
    return {b, g, c, H: HEIGHT[id] ?? 20};
  }

  nodeXY = function (m, id) { return m._iso ? P(flatNode(m, id)) : flatNode(m, id); };
  cornerXY = function (m, id) {
    if (!m._iso) return flatCorner(m, id);
    const G = geomOf(m, id);
    if (m._co && m._co[id]) return m._co[id];
    if (G) { const top = Math.min(...G.g.map(p => p[1])) - G.H; return [Math.max(...G.g.map(p => p[0])) - 6, top + 4]; }
    const [x, y] = P(flatNode(m, id));
    return [x, y - 16];
  };

  function circlePoly(c, r, n = 40) { return Array.from({length: n}, (_, i) => P([c[0] + r * Math.cos(i / n * 2 * Math.PI), c[1] + r * Math.sin(i / n * 2 * Math.PI)])); }
  function tree([x, y], s) {
    return `<g class="iso-tree"><ellipse cx="${f1(x + 2)}" cy="${f1(y + 1)}" rx="${f1(s * .9)}" ry="${f1(s * .4)}" class="sh"/>` +
      `<path d="M${f1(x)} ${f1(y)}v${f1(-s * 1.1)}" class="tr"/><ellipse cx="${f1(x)}" cy="${f1(y - s * 1.7)}" rx="${f1(s * .85)}" ry="${f1(s * 1.05)}" class="cn"/>` +
      `<ellipse cx="${f1(x - s * .25)}" cy="${f1(y - s * 2)}" rx="${f1(s * .35)}" ry="${f1(s * .42)}" class="hl"/></g>`;
  }
  function arrows(poly, every) {
    let out = '';
    for (let i = 0; i < poly.length - 1; i++) {
      const p = poly[i], q = poly[i + 1], L = Math.hypot(q[0] - p[0], q[1] - p[1]);
      if (L < every * .7) continue;
      const ang = Math.atan2(q[1] - p[1], q[0] - p[0]) * 180 / Math.PI;
      for (let t = .5 / Math.ceil(L / every); t < 1; t += 1 / Math.ceil(L / every)) {
        const [x, y] = lerp(p, q, t);
        out += `<g class="iso-arrow" transform="translate(${f1(x)},${f1(y)}) rotate(${f1(ang)})"><path d="M-9 -2.6h14l-3.5 -2.6M9 2.6h-14l3.5 2.6"/></g>`;
      }
    }
    return out;
  }

  function baseIso(m) {
    const geo = m.geo, W = geo.w, H = geo.h, B = geo.boundary;
    let s = `<polygon class="iso-bg" points="${pts([[-W, -H], [2 * W, -H], [2 * W, 2 * H], [-W, 2 * H]].map(P))}"/>`;
    // the plinth: campus ground with a visible edge, like a model on a table
    const Bp = B.map(P);
    s += `<polygon class="iso-plinth" points="${pts(Bp.map(p => up(p, -7)))}"/>`;
    const outer = geo.outer.map(r => r.pts.map(P));
    s += outer.map((r, i) => `<polyline class="iso-road-out ${geo.outer[i].name === 'IJP Road' ? 'major' : ''}" points="${pts(r)}"/>`).join('');
    s += outer.map((r, i) => `<polyline class="iso-lane ${geo.outer[i].name === 'IJP Road' ? 'major' : ''}" points="${pts(r)}"/>`).join('');
    s += outer.map(r => arrows(r, 160)).join('');
    s += `<polygon class="iso-campus" points="${pts(Bp)}"/>`;
    s += `<polygon class="iso-ground" points="${pts(geo.open_ground.map(P))}"/>`;
    s += geo.pitches.map(p => `<polygon class="iso-pitch" points="${pts(p.pts.map(P))}"><title>${esc(p.name)}</title></polygon>`).join('');
    const g = geo.garden;
    s += `<polygon class="iso-lawn" points="${pts(circlePoly(g.c, g.r))}"/>`;
    s += `<polygon class="iso-plaza" points="${pts(circlePoly(g.c, g.r * .3, 28))}"/>`;
    s += `<path class="iso-walk" d="M${pts([P([g.c[0] - g.r, g.c[1]]), P([g.c[0] + g.r, g.c[1]])])}M${pts([P([g.c[0], g.c[1] - g.r]), P([g.c[0], g.c[1] + g.r])])}"/>`;
    const roads = geo.roads.map(r => r.pts.map(P));
    s += roads.map(r => `<polyline class="iso-road-edge" points="${pts(r)}"/>`).join('');
    s += roads.map(r => `<polyline class="iso-road" points="${pts(r)}"/>`).join('');
    s += roads.map(r => arrows(r, 130)).join('');
    // faculty houses: small pitched-roof cottages
    s += `<g class="iso-houses">${(geo.houses || []).map(([x, y]) => {
      const c = [[x - 5, y - 4], [x + 5, y - 4], [x + 5, y + 4], [x - 5, y + 4]].map(P), h = 6;
      return `<polygon class="w1" points="${pts([c[3], c[2], up(c[2], h), up(c[3], h)])}"/><polygon class="w2" points="${pts([c[0], c[3], up(c[3], h), up(c[0], h)])}"/><polygon class="rf" points="${pts(c.map(p => up(p, h)))}"/>`;
    }).join('')}</g>`;
    // trees: belts along the boundary and a cluster on the central lawn
    const rnd = seeded(11), T = [];
    const belt = (p, q, n, off) => {
      const dx = q[0] - p[0], dy = q[1] - p[1], L = Math.hypot(dx, dy), nx = -dy / L, ny = dx / L;
      for (let i = 0; i < n; i++) { const t = (i + rnd() * .5) / n, o = off + rnd() * 8; T.push([p[0] + dx * t + nx * o, p[1] + dy * t + ny * o, 4.2 + rnd() * 2]); }
    };
    belt(B[1], B[2], 46, -10); belt(B[2], B[3], 16, -8); belt(B[0], B[1], 14, 9);
    for (let i = 0; i < 9; i++) { const a = i / 9 * 2 * Math.PI + .3, r = g.r * (.55 + rnd() * .3); T.push([g.c[0] + r * Math.cos(a), g.c[1] + r * Math.sin(a), 4.8 + rnd() * 1.5]); }
    T.sort((a, b) => P(a)[1] - P(b)[1]);
    s += `<g class="iso-trees">${T.map(t => tree(P(t), t[2])).join('')}</g>`;
    const ijp = outer[geo.outer.findIndex(r => r.name === 'IJP Road')];
    if (ijp) {
      const a = ijp[1], b = ijp[ijp.length - 2], mid = lerp(a, b, .5);
      let ang = Math.atan2(b[1] - a[1], b[0] - a[0]) * 180 / Math.PI; if (ang > 90) ang -= 180; if (ang < -90) ang += 180;
      s += `<text class="iso-roadname" transform="translate(${f1(mid[0] + 22)},${f1(mid[1] + 6)}) rotate(${f1(ang)})">IJP Road</text>`;
    }
    const gc = P(g.c);
    s += `<text class="iso-plabel" x="${f1(gc[0])}" y="${f1(gc[1] + g.r * K + 14)}">Central Lawn</text>`;
    return s;
  }

  function buildingSVG(G, id) {
    const {g, H} = G;
    if (!H) {
      if (id === 'parking') {
        const lines = [];
        for (let i = 1; i < 7; i++) lines.push(`<path class="iso-stripe" d="M${pts([lerp(g[0], g[1], i / 7), lerp(lerp(g[0], g[1], i / 7), lerp(g[3], g[2], i / 7), .42)])}"/>`);
        return `<polygon class="iso-lot" points="${pts(g)}"/>${lines.join('')}`;
      }
      return `<polygon class="iso-zone iso-top" points="${pts(g)}"/>`;
    }
    const cen = [g.reduce((a, p) => a + p[0], 0) / 4, g.reduce((a, p) => a + p[1], 0) / 4];
    const tone = hash(id) % 3 === 0 ? 'brown' : 'sand';
    let walls = '', wins = '';
    for (let i = 0; i < 4; i++) {
      const p = g[i], q = g[(i + 1) % 4], mid = lerp(p, q, .5);
      let nx = q[1] - p[1], ny = -(q[0] - p[0]);
      if (nx * (mid[0] - cen[0]) + ny * (mid[1] - cen[1]) < 0) { nx = -nx; ny = -ny; }
      if (ny <= 0) continue;
      const side = nx < 0 ? 'l' : 'r';
      walls += `<polygon class="iso-wall ${side}" points="${pts([p, q, up(q, H), up(p, H)])}"/>`;
      const L = Math.hypot(q[0] - p[0], q[1] - p[1]);
      if (L < 10) continue;
      for (let y = 5; y + 4 <= H - 3; y += 8) {
        wins += `<path class="iso-win ${side}" d="M${pts([up(lerp(p, q, .08), y + 2), up(lerp(p, q, .92), y + 2)])}"/>`;
      }
      if (id === 'main_gate' || id === 'mosque') continue;
    }
    let extra = '';
    if (id === 'mosque') {
      const t = up(cen, H);
      extra = `<ellipse class="iso-dome" cx="${f1(t[0])}" cy="${f1(t[1] - 3)}" rx="7" ry="6.5"/><path class="iso-minar" d="M${f1(g[1][0] - 3)} ${f1(g[1][1] - H)}v-14"/>`;
    }
    return `<g class="iso-bld ${tone}">${walls}${wins}<polygon class="iso-top" points="${pts(g.map(p => up(p, H)))}"/>${extra}</g>`;
  }

  /* label callouts: white boxes with a pointer; pushed upwards until they no longer overlap, with a leader line */
  function placeCallouts(list, store) {
    const placed = [];
    list.sort((a, b) => b.y - a.y);
    return list.map(c => {
      const w = c.name.length * 6.9 + 16, h = 20;
      let lift = 0;
      const hit = () => placed.some(p => Math.abs(p.x - c.x) < (p.w + w) / 2 + 3 && Math.abs((p.y - p.lift) - (c.y - lift)) < h + 3);
      while (hit() && lift < 160) lift += 4;
      placed.push({x: c.x, y: c.y, w, lift});
      if (c.id) store[c.id] = [c.x + w / 2 - 2, c.y - lift - h - 5];
      const lead = lift ? `<path class="lead" d="M0 0v${-lift - 1}"/>` : '';
      return `<g class="iso-co ${c.cls || ''}" transform="translate(${f1(c.x)},${f1(c.y)})">${lead}<g transform="translate(0,${-lift})"><path d="M${f1(-w / 2)} ${-h - 6}h${f1(w)}v${h}h${f1(-w / 2 + 5)}l-5 6l-5 -6h${f1(-w / 2 + 5)}z"/>` +
        `<text x="0" y="${-h / 2 - 5}">${esc(c.name)}</text></g></g>`;
    }).join('');
  }

  drawCampus = function (svg, m, opt = {}) {
    if (opt.flat) { m._iso = false; svg.classList.remove('iso'); return flatDraw(svg, m, opt); }
    m._iso = true;
    const geo = m.geo;
    svg.classList.add('iso');
    // fit the view to the campus plinth plus room for roofs and labels
    const Bp = geo.boundary.map(P), xs = Bp.map(p => p[0]), ys = Bp.map(p => p[1]);
    const vb = [Math.min(...xs) - 20, Math.min(...ys) - 80, Math.max(...xs) - Math.min(...xs) + 56, Math.max(...ys) - Math.min(...ys) + 100];
    svg.setAttribute('viewBox', opt.viewBox || vb.map(f1).join(' '));
    svg.innerHTML = `<defs>${BM_DEFS}</defs>${baseIso(m)}
      <g class="m-edges"></g><g class="m-nodes"></g><g class="m-path"></g><g class="iso-callouts"></g><g class="m-pins"></g><g class="m-labels"></g>`;
    const gE = svg.querySelector('.m-edges'), gN = svg.querySelector('.m-nodes'), gL = svg.querySelector('.m-labels'), gC = svg.querySelector('.iso-callouts');
    const edgeEls = {};
    m.edges.forEach(e => {
      const [x1, y1] = nodeXY(m, e.u), [x2, y2] = nodeXY(m, e.v);
      const l = document.createElementNS(NS_SVG, 'line');
      Object.entries({x1: f1(x1), y1: f1(y1), x2: f1(x2), y2: f1(y2), class: 'm-edge'}).forEach(([k, v]) => l.setAttribute(k, v));
      gE.appendChild(l);
      edgeEls[e.u + '|' + e.v] = edgeEls[e.v + '|' + e.u] = l;
      if (opt.weights) {
        const t = document.createElementNS(NS_SVG, 'text');
        t.setAttribute('x', f1((x1 + x2) / 2)); t.setAttribute('y', f1((y1 + y2) / 2 + 3));
        t.setAttribute('class', 'm-w'); t.textContent = e.w;
        gL.appendChild(t);
      }
    });
    // painter's order: things further back (smaller screen y) first
    const items = [];
    m.buildings.forEach(b => { const G = geomOf(m, b.id); items.push({kind: 'b', id: b.id, G, z: Math.max(...G.g.map(p => p[1]))}); });
    m.teams.forEach(t => { const p = P([t.x, t.y]); items.push({kind: 't', t, p, z: p[1]}); });
    items.sort((a, b) => a.z - b.z);
    const nodeEls = {};
    const co = [];
    let extras = '';
    items.forEach(it => {
      const g = document.createElementNS(NS_SVG, 'g');
      if (it.kind === 'b') {
        const b = it.G.b;
        g.setAttribute('class', 'm-b' + (b.critical ? ' crit' : '') + (b.id === 'residences' ? ' zone' : ''));
        g.dataset.id = b.id;
        g.innerHTML = buildingSVG(it.G, b.id) + `<title>${esc(b.name)}</title>`;
        const topY = Math.min(...it.G.g.map(p => p[1])) - it.G.H, cx = it.G.c[0];
        if (b.id !== 'parking') co.push({id: b.id, x: cx, y: it.G.H ? topY - 2 : it.G.c[1] - 4, name: NAMES_SHORT[b.id] || b.name});
        if (b.id === 'parking') extras += `<g class="iso-p" transform="translate(${f1(it.G.c[0] + 26)},${f1(it.G.c[1] - 10)})"><path d="M0 9c-6-7-9-10-9-14a9 9 0 0 1 18 0c0 4-3 7-9 14z"/><text y="-2">P</text></g>`;
      } else {
        const {t, p} = it;
        g.setAttribute('class', 'm-t');
        g.dataset.id = t.id;
        g.style.setProperty('--oc', OFFICE_COLORS[t.office]);
        g.innerHTML = `<path class="pole" d="M${f1(p[0])} ${f1(p[1])}v-11"/><rect x="${f1(p[0] - 5)}" y="${f1(p[1] - 21)}" width="10" height="10" rx="2.5" transform="rotate(45 ${f1(p[0])} ${f1(p[1] - 16)})"/>
          <text x="${f1(p[0])}" y="${f1(p[1] - 26)}">${esc(t.name)}</text><title>${esc(t.name)} (${esc(t.office)})</title>`;
      }
      gN.appendChild(g);
      nodeEls[it.kind === 'b' ? it.id : it.t.id] = g;
    });
    m._co = {};
    gC.innerHTML = placeCallouts(co, m._co) + extras;
    if (opt.onClick) gN.addEventListener('click', e => { const g = e.target.closest('g[data-id]'); if (g) opt.onClick(g.dataset.id); });

    function showPath(path, animate = true) {
      const gp = svg.querySelector('.m-path');
      gp.innerHTML = '';
      if (!path || path.length < 2) return;
      const pl = document.createElementNS(NS_SVG, 'polyline');
      pl.setAttribute('points', path.map(id => nodeXY(m, id).map(f1).join(',')).join(' '));
      pl.setAttribute('class', 'm-route');
      gp.appendChild(pl);
      if (animate && !matchMedia('(prefers-reduced-motion: reduce)').matches) {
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
  };
})();
