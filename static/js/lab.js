/* DSA Lab: visualises the live data structures and animates algorithm traces from the server. */
const sleep = ms => new Promise(r => setTimeout(r, ms));
let tab = 'heap';
$('#tabs').onclick = e => {
  const b = e.target.closest('button'); if (!b) return;
  tab = b.dataset.t;
  $$('#tabs button').forEach(x => x.classList.toggle('on', x === b));
  $$('.pane').forEach(p => p.classList.toggle('on', p.id === 'p-' + tab));
  history.replaceState(null, '', '#' + tab);
  ({trie: loadTrie, hash: loadHash, sla: loadSla, linear: loadLinear, dijkstra: initDijkstra}[tab] || (() => {}))();
};

/* ======================= HEAP ======================= */
const HW = 760, SVGNS = 'http://www.w3.org/2000/svg';
let H = [], uid = 0, busy = false;
const hpos = i => { const l = Math.floor(Math.log2(i + 1)), k = i - (2 ** l - 1); return [HW * (k + .5) / 2 ** l, 30 + l * 64]; };
const CODE = [
  'void push(Item x) {', '    a.push_back(x);  int i = n - 1;', '    while (i > 0) {', '        int p = (i - 1) / 2;', '        if (a[i] > a[p]) { swap(a[i], a[p]); i = p; }', '        else break;  }  }',
  'Item popMax() {', '    Item top = a[0];  a[0] = a.back();  a.pop_back();', '    int i = 0;', '    while (2 * i + 1 < n) {', '        int c = larger child of i;', '        if (a[c] > a[i]) { swap(a[c], a[i]); i = c; }', '        else break;  }', '    return top;  }'];
$('#hCode').innerHTML = CODE.map((l, i) => `<div data-l="${i}">${esc(l)}</div>`).join('');
const hl = (el, lines) => $$(el + ' div').forEach(d => d.classList.toggle('hl', lines.includes(+d.dataset.l)));
const hlog = m => { const d = document.createElement('div'); d.innerHTML = m; $('#hLog').prepend(d); };

function hRender(marks = {}) {
  const svg = $('#hSvg');
  let lines = svg.querySelector('.lines');
  if (!lines) { lines = document.createElementNS(SVGNS, 'g'); lines.setAttribute('class', 'lines'); svg.prepend(lines); }
  lines.innerHTML = H.map((n, i) => { if (!i) return ''; const [x1, y1] = hpos(i), [x2, y2] = hpos((i - 1) >> 1); return `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}"/>`; }).join('');
  const alive = new Set(H.map(n => n.uid));
  $$('#hSvg g.node').forEach(g => { if (!alive.has(+g.dataset.uid)) g.remove(); });
  H.forEach((n, i) => {
    let g = svg.querySelector(`g.node[data-uid="${n.uid}"]`);
    if (!g) {
      g = document.createElementNS(SVGNS, 'g'); g.setAttribute('class', 'node'); g.dataset.uid = n.uid;
      g.innerHTML = `<circle r="21"/><text y="4.5"></text><text class="sub" y="35"></text>`;
      const [x, y] = hpos(i); g.style.transform = `translate(${x}px,${y}px)`;
      svg.appendChild(g);
    }
    const [x, y] = hpos(i);
    g.style.transform = `translate(${x}px,${y}px)`;
    g.querySelector('text').textContent = Math.round(n.v * 10) / 10;
    g.querySelector('.sub').textContent = n.label || `[${i}]`;
    g.setAttribute('class', 'node' + (i === 0 ? ' root' : '') + (marks[i] ? ' ' + marks[i] : ''));
  });
  $('#hArr').innerHTML = H.map((n, i) => `<div class="${marks[i] || ''}"><b>${Math.round(n.v * 10) / 10}</b><small>[${i}]</small></div>`).join('');
  $('#hInfo').textContent = `n = ${H.length} · height = ${H.length ? Math.floor(Math.log2(H.length)) + 1 : 0} levels · max swaps per operation = ${H.length ? Math.floor(Math.log2(H.length)) : 0}`;
}
const hDelay = () => +$('#hSpeed').value;
async function hAnimate(steps, phase) {
  for (const s of steps) {
    const [type, i, j] = s;
    if (type === 'insert') { hl('#hCode', [1]); hRender({[i]: 'new'}); hlog(`insert ${H[i].v} at index ${i}`); }
    else if (type === 'compare') {
      hl('#hCode', phase === 'push' ? [3, 4] : [10]);
      hRender({[i]: 'cmp', [j]: 'cmp'}); hlog(`compare a[${i}]=${H[i].v} with a[${j}]=${H[j].v}`);
    } else if (type === 'swap') {
      hl('#hCode', phase === 'push' ? [4] : [11]);
      [H[i], H[j]] = [H[j], H[i]];
      hRender({[i]: 'swp', [j]: 'swp'}); hlog(`<b style="color:var(--crit)">swap</b> [${i}] ↔ [${j}]`);
    } else if (type === 'move_last_to_root') { hl('#hCode', [7]); }
    await sleep(hDelay());
  }
  hl('#hCode', phase === 'push' ? [5] : [12, 13]);
  hRender();
}
async function hOp(op) {
  if (busy) return; busy = true;
  try {
    const val = +$('#hVal').value;
    const r = await api('/api/lab/heap-sandbox', {values: H.map(n => n.v), op, value: val});
    if (r.error) throw new Error(r.error);
    $('#hLog').innerHTML = '';
    if (op === 'push') {
      H.push({uid: ++uid, v: val, label: 'new'});
      hlog(`<b>push(${val})</b>`);
      await hAnimate(r.steps, 'push');
    } else {
      if (!H.length) throw new Error('The heap is empty.');
      hlog(`<b>popMax()</b> → ${r.popped}`);
      hl('#hCode', [7]);
      hRender({0: 'swp'}); await sleep(hDelay());
      const top = $(`#hSvg g.node[data-uid="${H[0].uid}"]`);
      if (top) { top.style.opacity = 0; top.style.transform += ' translateY(-30px)'; }
      await sleep(350);
      const last = H.pop();
      if (H.length) { H[0] = last; hlog(`move last element ${last.v} to the root`); hRender({0: 'new'}); await sleep(hDelay()); }
      else hRender();
      await hAnimate(r.steps.filter(s => s[0] !== 'move_last_to_root'), 'pop');
      toast(`popMax() = ${r.popped}`, 'The most urgent item is always at index 0.', 'success');
    }
    if (r.final.map(x => Math.round(x * 10)).join() !== H.map(n => Math.round(n.v * 10)).join()) console.warn('heap mismatch', r.final, H);
    hlog(`heap property holds: <b>${r.valid}</b>`);
  } catch (e) { toast("Couldn't run the operation", e.message, 'warn'); }
  busy = false;
}
async function hLoadLive() {
  const d = await api('/api/lab/heap?office=' + encodeURIComponent($('#hOffice').value));
  H = d.items.slice(0, 31).map(it => ({uid: ++uid, v: it.priority, label: it.id.replace('CP-', '#')}));
  $('#hSvg').innerHTML = ''; hRender();
  $('#hLog').innerHTML = `<div>Loaded the live ${esc(d.office)} heap: ${d.size} open tickets, heap property valid = <b>${d.valid}</b>.</div>`;
}
$('#hPush').onclick = () => hOp('push');
$('#hPop').onclick = () => hOp('pop');
$('#hLoad').onclick = hLoadLive;
$('#hOffice').onchange = hLoadLive;
$('#hRand').onclick = async () => {
  const vals = Array.from({length: 10}, () => Math.round(10 + Math.random() * 60));
  const r = await api('/api/lab/heap-sandbox', {values: vals, op: 'none'});
  H = r.start.map(v => ({uid: ++uid, v})); $('#hSvg').innerHTML = ''; hRender();
  $('#hLog').innerHTML = `<div>Built a heap from [${vals.join(', ')}] bottom-up in O(n).</div>`;
};
hLoadLive();

/* ======================= DIJKSTRA ======================= */
const DCODE = ['dist.fill(INF);  dist[src] = 0;', 'pq.push({0, src});                // our MinHeap', 'while (!pq.empty()) {', '    auto [d, u] = pq.pop();', '    if (settled[u]) continue;', '    settled[u] = true;',
  '    for (auto [v, w] : adj[u])', '        if (d + w < dist[v]) {', '            dist[v] = d + w;  prev[v] = u;', '            pq.push({dist[v], v});  }  }', 'return nearest team;  path from prev[]'];
$('#dCode').innerHTML = DCODE.map((l, i) => `<div data-l="${i}">${esc(l)}</div>`).join('');
let D = {M: null, map: null, r: null, i: 0, dist: {}, settled: new Set(), playing: false, dl: {}};
async function initDijkstra() {
  if (D.M) return;
  D.M = await meta();
  $('#dB').innerHTML = D.M.buildings.map(b => `<option value="${b.id}" ${b.id === 'hostel_b' ? 'selected' : ''}>${esc(b.name)}</option>`).join('');
  await dLoad();
}
const nm = id => (D.M.buildings.find(x => x.id === id) || D.M.teams.find(x => x.id === id)).name;
async function dLoad() {
  D.playing = false;
  D.r = await api(`/api/route?building=${$('#dB').value}&office=${encodeURIComponent($('#dO').value)}`);
  D.map = drawCampus($('#dMap'), D.M, {weights: true, flat: true});
  D.M.teams.forEach(t => D.map.nodeEls[t.id].classList.toggle('dim', t.office !== D.r.office));
  D.i = 0; D.dist = {}; D.settled = new Set(); D.dl = {};
  [...D.M.buildings, ...D.M.teams].forEach(n => D.dist[n.id] = Infinity);
  D.dist[D.r.source] = 0;
  D.map.nodeEls[D.r.source].classList.add('src');
  dLabel(D.r.source);
  hl('#dCode', [0, 1]);
  dTable();
  $('#dMsg').innerHTML = `Source <b>${esc(nm(D.r.source))}</b>. Goal: nearest <b>${esc(D.r.office)}</b> team (${D.r.candidates.length} candidates). ${D.r.steps.length} steps recorded.`;
}
function dLabel(n) {
  const [x0, y0] = nodeXY(D.M, n), f = D.M.geo.footprints[n], x = x0, y = f ? y0 - f[1] / 2 + 18 : y0 + 2;
  if (!D.dl[n]) { const t = document.createElementNS(SVGNS, 'text'); t.setAttribute('class', 'm-dist'); t.setAttribute('x', x); t.setAttribute('y', y - 24); $('#dMap .m-labels').appendChild(t); D.dl[n] = t; }
  D.dl[n].textContent = D.dist[n] + ' m';
}
function dTable(cur, upd) {
  const rows = Object.keys(D.dist).sort((a, b) => D.dist[a] - D.dist[b]);
  const teams = new Set(D.r.candidates.map(c => c.node));
  $('#dTab').innerHTML = '<tr><td><b>node</b></td><td style="text-align:right"><b>dist</b></td></tr>' + rows.map(n => `<tr class="${n === cur ? 'cur' : D.settled.has(n) ? 'set' : ''} ${n === upd ? 'upd' : ''}">
    <td>${D.settled.has(n) ? '✓ ' : ''}${esc(nm(n))}${teams.has(n) ? ' <span class="badge st-Assigned">team</span>' : ''}</td><td style="text-align:right">${D.dist[n] === Infinity ? '∞' : D.dist[n]}</td></tr>`).join('');
}
function dStep() {
  const r = D.r;
  if (D.i >= r.steps.length) {
    hl('#dCode', [10]);
    D.map.showPath(r.path);
    $('#dMsg').innerHTML = `<b>Done.</b> Nearest team: <b>${esc(nm(r.target))}</b> at <b>${r.distance} m</b> via ${r.path.map(n => esc(nm(n))).join(' → ')}.<br><span class="muted">${r.candidates.map(c => `${esc(nm(c.node))} ${c.dist} m`).join(' · ')}</span>`;
    D.playing = false; $('#dPlay').innerHTML = icon('play', 'sm') + ' Play';
    return false;
  }
  const s = r.steps[D.i++];
  $$('#dMap .m-b.current, #dMap .m-t.current').forEach(n => n.classList.replace('current', 'visited'));
  $$('#dMap .m-edge.relax').forEach(e => e.classList.replace('relax', 'tree'));
  if (s.type === 'visit') {
    D.settled.add(s.node);
    D.map.nodeEls[s.node].classList.add('current');
    hl('#dCode', [3, 4, 5]);
    $('#dMsg').innerHTML = `pop <b>${esc(nm(s.node))}</b> (d = ${s.dist} m) from the min-heap and settle it.`;
    dTable(s.node);
  } else {
    D.dist[s.to] = s.dist;
    const e = D.map.edgeEls[s.from + '|' + s.to]; e && e.classList.add('relax');
    dLabel(s.to);
    hl('#dCode', [6, 7, 8, 9]);
    $('#dMsg').innerHTML = `relax edge ${esc(nm(s.from))} → <b>${esc(nm(s.to))}</b>: new shortest distance <b>${s.dist} m</b>, push to heap.`;
    dTable(s.from, s.to);
  }
  return true;
}
$('#dStep').onclick = () => { D.playing = false; dStep(); };
$('#dPlay').onclick = async () => {
  if (D.playing) { D.playing = false; $('#dPlay').innerHTML = icon('play', 'sm') + ' Play'; return; }
  if (D.i >= D.r.steps.length) await dLoad();
  D.playing = true; $('#dPlay').innerHTML = 'Pause';
  while (D.playing && dStep()) await sleep(+$('#dSpeed').value);
};
$('#dReset').onclick = dLoad;
$('#dB').onchange = dLoad; $('#dO').onchange = dLoad;

/* ======================= TRIE ======================= */
async function loadTrie() {
  const q = $('#tQ').value;
  const d = await api('/api/lab/trie?depth=6&q=' + encodeURIComponent(q));
  $('#tPath').innerHTML = `<span class="tag">root</span>` + d.path.map(c => `<span>›</span><span class="tag" style="background:var(--brand-soft);color:var(--brand)">${esc(c === ' ' ? '␣' : c)}</span>`).join('') +
    `<span class="muted" style="font-size:12px;margin-left:8px">${d.path.length} steps · ${d.nodes} nodes in trie · ${d.matched ? 'prefix found' : '<b style="color:var(--crit)">no such prefix</b>'}</span>`;
  // build a display tree: chain for the typed path, then the subtree below it
  const root = {ch: '•', kind: 'root', children: []};
  let cur = root;
  d.path.forEach(c => { const n = {ch: c, kind: 'path', children: []}; cur.children = [n]; cur = n; });
  const conv = arr => arr.map(x => ({ch: x.ch, kind: 'sub', end: x.end, more: x.more, children: conv(x.children)}));
  cur.children = conv(d.subtree);
  if (cur !== root) cur.kind = 'last';
  let leaf = 0, maxDepth = 0;
  const lay = (n, depth) => { n.y = 30 + depth * 46; maxDepth = Math.max(maxDepth, depth);
    if (!n.children.length) { n.x = 30 + leaf++ * 34; return; }
    n.children.forEach(c => lay(c, depth + 1)); n.x = (n.children[0].x + n.children[n.children.length - 1].x) / 2; };
  lay(root, 0);
  const W = Math.max(420, 60 + leaf * 34), Hh = 60 + maxDepth * 46;
  let edges = '', nodes = '';
  const walk = n => n.children.forEach(c => { edges += `<line x1="${n.x}" y1="${n.y}" x2="${c.x}" y2="${c.y}" stroke="${c.kind === 'path' || c.kind === 'last' ? 'var(--brand-2)' : 'var(--border-2)'}" stroke-width="${c.kind === 'sub' ? 1.5 : 3}"/>`; walk(c); });
  walk(root);
  const draw = n => {
    const fill = n.kind === 'root' ? 'var(--side)' : n.kind === 'sub' ? 'var(--surface)' : 'var(--brand)';
    const tc = n.kind === 'sub' ? 'var(--text)' : '#fff';
    nodes += `<g><circle cx="${n.x}" cy="${n.y}" r="13" fill="${fill}" stroke="${n.end ? 'var(--ok)' : 'var(--border-2)'}" stroke-width="${n.end ? 3 : 1.5}"/>
      <text x="${n.x}" y="${n.y + 4}" fill="${tc}">${esc(n.ch === ' ' ? '␣' : n.ch)}</text>${n.more ? `<text x="${n.x}" y="${n.y + 27}" fill="var(--faint)" style="font-size:9px">+${n.more}</text>` : ''}</g>`;
    n.children.forEach(draw);
  };
  draw(root);
  $('#tSvg').setAttribute('viewBox', `0 0 ${W} ${Hh}`);
  $('#tSvg').style.maxWidth = W + 'px'; $('#tSvg').style.display = 'block'; $('#tSvg').style.margin = '8px auto 0';
  $('#tSvg').innerHTML = edges + nodes;
  $('#tRes').innerHTML = d.results.length ? d.results.map(r => `<div style="padding:6px 0;border-bottom:1px solid var(--border)">${icon('map', 'sm')} ${esc(r)}</div>`).join('') : '<div class="muted">No matches.</div>';
}
let tt; $('#tQ').oninput = () => { clearTimeout(tt); tt = setTimeout(loadTrie, 150); };

/* ======================= HASH MAP ======================= */
async function loadHash() {
  const d = await api('/api/lab/hash?key=' + encodeURIComponent($('#hsKey').value));
  $('#hsMeta').textContent = `${d.size} tickets · capacity ${d.capacity} · load factor ${d.load} · resized ${d.resizes}×`;
  $('#hsCap').textContent = `bucket ${d.capacity - 1}`;
  const mx = Math.max(1, ...d.buckets);
  $('#hsBuckets').innerHTML = d.buckets.map((n, i) => `<i style="height:${n / mx * 100}%" class="${d.probe && d.probe.bucket === i ? 'hit' : ''}" title="bucket ${i}: ${n}"></i>`).join('');
  const tot = d.buckets.length;
  $('#hsHist').innerHTML = d.histogram.map(([len, c]) => `<div class="row" style="gap:10px;font-size:12.5px;margin:5px 0"><span style="width:90px">${len} item${len === 1 ? '' : 's'}</span>
    <div style="flex:1;height:10px;background:var(--surface-3);border-radius:0 5px 5px 0"><div style="height:100%;width:${c / tot * 100}%;background:var(--brand-2);border-radius:0 5px 5px 0"></div></div><b style="width:60px;text-align:right">${c}</b></div>`).join('') +
    `<div class="note" style="margin-top:10px">Most buckets hold 0 or 1 ticket, so a lookup needs about one comparison on average: O(1).</div>`;
  const p = d.probe;
  if (p) $('#hsProbe').innerHTML = `<div class="code" style="padding:10px 0"><div>key      = "${esc(p.key)}"</div><div>hash     = ${p.hash}</div><div>bucket   = hash mod ${p.capacity} = <b style="color:#F5A524">${p.bucket}</b></div><div>compares = ${p.comparisons}  →  ${p.found ? '<span style="color:#2DD4A7">FOUND</span>' : '<span style="color:#E5484D">NOT FOUND</span>'}</div></div>
    <div class="chain"><span style="border-style:dashed">bucket[${p.bucket}]</span>${p.chain_keys.length ? p.chain_keys.map(k => `<em>→</em><span class="${k === p.key ? 'found' : ''}">${esc(k)}</span>`).join('') : '<em>→ null</em>'}<em>→ null</em></div>`;
}
$('#hsGo').onclick = loadHash;
$('#hsKey').onkeydown = e => { if (e.key === 'Enter') loadHash(); };

/* ======================= SLA ======================= */
async function loadSla() {
  const d = await api('/api/lab/deadlines');
  $('#slaTab').innerHTML = `<thead><tr><th>#</th><th>Ticket</th><th>Problem</th><th>Severity</th><th>Level</th><th>Next check in</th></tr></thead><tbody>` +
    d.next.map((x, i) => `<tr class="click" onclick="location='/tickets/${x.id}'"><td class="mono faint">${i}</td><td><span class="tid">${x.id}</span></td><td>${esc(x.label)}</td>
    <td>${sevBadge({Critical: 4, High: 3, Medium: 2, Low: 1}[x.severity])}</td><td>${x.level > 1 ? lvlBadge(x.level) : '<span class="tag">L1</span>'}</td>
    <td><span class="countdown" data-due="${x.deadline}">${dur(x.deadline - nowS())}</span></td></tr>`).join('') + '</tbody>';
  $('#slaMeta').innerHTML = `<div class="grid g2" style="gap:10px"><div class="card kpi" style="box-shadow:none"><div class="k-l">Entries in heap</div><div class="k-v">${d.size}</div></div>
    <div class="card kpi" style="box-shadow:none"><div class="k-l">Stale (lazy-deleted)</div><div class="k-v">${d.stale}</div></div></div>
    <div class="muted" style="font-size:12px;margin:10px 0 6px">First array slots (hours from now). Index 0 is always the nearest deadline:</div>
    <div class="arr2">${d.array.map((x, i) => `<div class="${i === 0 ? 'swp' : ''}"><b>${x.d}</b><small>[${i}]</small></div>`).join('')}</div>
    <div class="muted" style="font-size:12px;margin-top:10px">Resolved tickets are not searched for and removed (that would be O(n)); they are skipped when they reach the top.</div>`;
}

/* ======================= QUEUE & STACK ======================= */
async function loadLinear() {
  const d = await api('/api/lab/linear');
  const st = d.queue_state, slots = [];
  for (let i = 0; i < st.capacity; i++) {
    const off = (i - st.head + st.capacity) % st.capacity, full = off < st.size, item = full ? d.queue[off] : null;
    slots.push(`<div class="${full ? 'full' : ''}">${i === st.head ? '<span class="h">head</span>' : i === st.tail ? '<span class="h" style="color:var(--info)">tail</span>' : ''}${item ? esc(item.ticket || 'msg') : i}</div>`);
  }
  $('#qRing').innerHTML = slots.join('');
  $('#qMeta').textContent = `capacity ${st.capacity} · size ${st.size} · head index ${st.head} · tail index ${st.tail}`;
  $('#stacks').innerHTML = d.stacks.length ? d.stacks.map(s => `<div style="margin-bottom:14px"><b>${esc(s.user)}</b> <span class="muted">· ${esc(s.office)} · ${s.items.length} item${s.items.length === 1 ? '' : 's'}</span>
    <div style="margin-top:6px">${s.items.map((it, i) => `<div class="undo-item" style="display:flex;justify-content:space-between;font-size:12.5px;padding:7px 10px;border-radius:9px;border:1px solid ${i ? 'var(--border)' : 'var(--med)'};background:${i ? 'var(--surface-2)' : 'var(--med-soft)'};margin-bottom:4px">
      <span>${i ? '' : '<b>top → </b>'}<span class="tid">${it.id}</span> previous status: <b>${esc(it.status)}</b></span></div>`).join('')}</div></div>`).join('')
    : '<div class="muted">No staff changes yet. Sign in as office staff and update a ticket to push it onto a stack.</div>';
}

/* ======================= BENCHMARK ======================= */
let bCharts = [];
$('#bGo').onclick = async () => {
  $('#bGo').disabled = true; $('#bGo').innerHTML = 'Running…';
  try {
    const d = await api('/api/lab/benchmark', {});
    const x = (a, b) => `<b style="color:var(--ok)">${(b / Math.max(a, 0.001)).toFixed(0)}×</b>`;
    $('#bTab').innerHTML = `<thead><tr><th>n</th><th>Max-heap (ms)</th><th>Unsorted list (ms)</th><th>Speed-up</th><th>HashMap (ms)</th><th>Linear search (ms)</th><th>Speed-up</th><th>Trie (ms)</th><th>Scan (ms)</th><th>Speed-up</th></tr></thead><tbody>` +
      d.rows.map(r => `<tr><td><b>${r.n.toLocaleString()}</b></td><td>${r.heap}</td><td>${r.list}</td><td>${x(r.heap, r.list)}</td><td>${r.hash}</td><td>${r.linear}</td><td>${x(r.hash, r.linear)}</td><td>${r.trie}</td><td>${r.scan}</td><td>${x(r.trie, r.scan)}</td></tr>`).join('') + '</tbody>' +
      `<tr><td colspan="10" class="muted" style="text-align:left;font-size:12px">Priority queue: n tickets waiting, then 500 rounds of one new report + serve the most urgent. HashMap: 2,000 ticket-ID lookups. Trie: 300 prefix queries over n place names. All structures are our own C++ code.</td></tr>`;
    bCharts.forEach(c => c.destroy()); bCharts = [];
    const pairs = [['Priority queue', 'heap', 'list', 'Max-heap', 'Unsorted list'], ['Lookup by ID', 'hash', 'linear', 'HashMap', 'Linear search'], ['Autocomplete', 'trie', 'scan', 'Trie', 'Linear scan']];
    $('#bCharts').innerHTML = pairs.map((p, i) => `<div class="card" style="box-shadow:none"><div class="card-h"><h3>${p[0]}</h3><span class="sub">ms, log scale</span></div><div class="card-b" style="height:230px"><canvas id="bc${i}"></canvas></div></div>`).join('');
    pairs.forEach((p, i) => bCharts.push(new Chart($('#bc' + i), {type: 'bar',
      data: {labels: d.rows.map(r => 'n=' + r.n.toLocaleString()), datasets: [
        {label: p[3], data: d.rows.map(r => r[p[1]]), backgroundColor: '#00b894', borderRadius: 4},
        {label: p[4], data: d.rows.map(r => r[p[2]]), backgroundColor: '#f47230', borderRadius: 4}]},
      options: {maintainAspectRatio: false, plugins: {legend: {position: 'bottom', labels: {boxWidth: 10, color: cssVar('--text-2')}}},
        scales: {y: {type: 'logarithmic', ticks: {color: cssVar('--muted')}, grid: {color: cssVar('--chart-grid')}}, x: {ticks: {color: cssVar('--muted')}, grid: {display: false}}}}})));
  } catch (e) { toast("Couldn't run the benchmark", e.message, 'danger'); }
  $('#bGo').disabled = false; $('#bGo').innerHTML = icon('play', 'sm') + ' Run again';
};

/* live refresh for the panes that show changing state */
setInterval(() => { if (tab === 'sla') loadSla(); if (tab === 'linear') loadLinear(); }, 3000);
const start = location.hash.slice(1);
if (start && $(`#tabs [data-t="${start}"]`)) $(`#tabs [data-t="${start}"]`).click();
window.addEventListener('hashchange', () => { const t = location.hash.slice(1); const b = $(`#tabs [data-t="${t}"]`); if (b && t !== tab) b.click(); });
