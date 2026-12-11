/* DSA mode: makes the course's data structures visible while the app is used.
   - The "DSA" switch in the top bar turns the mode on and off (on by default, remembered per browser).
   - The DSA Inspector (bottom left) lists every data-structure operation the C++ server ran for the
     last actions: which structure, which operation, its time complexity and why. The server attaches
     this trace to each API answer (field "_dsa"), and to each page (window.DSA_PAGE). */
(function () {
  const root = document.documentElement;
  const COLOR = {
    'HashMap': '#3D7BE0', 'MaxHeap': '#D9363E', 'MinHeap': '#E8731A', 'MinHeap (top-k)': '#E8731A', 'Dijkstra': '#0F9F7A',
    'Trie': '#7C5CE0', 'Stack': '#C2417F', 'Queue': '#0E8A5F', 'Doubly linked list': '#A87A2A', 'Merge sort': '#55657A', 'Binary search': '#0A8BAA'
  };
  const FILE = {
    'HashMap': 'dsa/hashmap.hpp', 'MaxHeap': 'dsa/heap.hpp', 'MinHeap': 'dsa/heap.hpp', 'MinHeap (top-k)': 'dsa/sorting.hpp', 'Dijkstra': 'dsa/graph.hpp',
    'Trie': 'dsa/trie.hpp', 'Stack': 'dsa/linear.hpp', 'Queue': 'dsa/linear.hpp', 'Doubly linked list': 'dsa/linear.hpp', 'Merge sort': 'dsa/sorting.hpp', 'Binary search': 'dsa/sorting.hpp'
  };
  window.DSA_COLOR = COLOR;
  const color = ds => COLOR[ds] || '#6B7A73';
  const on = () => root.dataset.dsa === 'on';
  const POLL = /^\/api\/(notifications|alarms|dashboard|oversight|staff\/queue|dsa\/stats)/;
  const NICE = {
    '/api/report': 'You submitted a report', '/api/staff/next': 'Take the next ticket', '/api/staff/undo': 'Undo the last change',
    '/api/autocomplete': 'Location search as you type', '/api/guide/route': 'Walking directions', '/api/tickets': 'Search and filter tickets',
    '/api/dashboard': 'Dashboard refresh', '/api/oversight': 'Oversight refresh', '/api/staff/queue': 'Work queue refresh',
    '/api/notifications': 'Notifications', '/api/alarms': '24-hour alarm check', '/api/remind': 'Send a reminder', '/api/time-warp': 'Demo clock moved forward'
  };
  const label = (url, method) => {
    const path = url.split('?')[0];
    if (NICE[path]) return NICE[path];
    const m = path.match(/^\/api\/tickets\/([^/]+)\/(\w+)/);
    if (m) return ({status: 'Status change', escalate: 'Escalate', reassign: 'Reassign', confirm: 'Confirm the fix', reopen: 'Reopen', metoo: '“Me too” report'}[m[2]] || m[2]) + ' · ' + m[1];
    if (/^\/api\/tickets\//.test(path)) return 'Open ticket';
    return (method === 'POST' ? 'Action ' : 'Load ') + path;
  };

  /* ---------- top-bar switch ---------- */
  const top = document.getElementById('dsaTop');
  const menuToggle = document.getElementById('dsaToggle');
  const sync = () => {
    top && top.setAttribute('aria-pressed', on());
    dock.classList.toggle('hidden', !on());
  };
  top && top.addEventListener('click', e => {
    e.stopPropagation();
    if (menuToggle) menuToggle.click();
    else { if (on()) delete root.dataset.dsa; else root.dataset.dsa = 'on'; try { localStorage.setItem('cp-dsa', on() ? 'on' : 'off'); } catch (err) {} document.dispatchEvent(new Event('cp:dsa')); }
    toast(on() ? 'DSA mode on' : 'DSA mode off', on() ? 'Each part of the page now shows the data structure behind it, and the DSA Inspector logs every operation.' : 'Data-structure labels hidden.', 'info');
  });

  /* ---------- the inspector ---------- */
  const dock = document.createElement('div');
  dock.className = 'dsa-dock';
  dock.innerHTML = `
    <button class="dsa-fab" id="dsaFab" type="button" aria-expanded="false" aria-controls="dsaPanel">${icon('cpu', 'sm')}<b>DSA Inspector</b><span class="n" id="dsaN">0</span></button>
    <section class="dsa-panel hidden" id="dsaPanel" aria-label="DSA Inspector">
      <header><div><b>DSA Inspector</b><small>What the C++ server's data structures just did</small></div>
        <a class="btn sm ghost" href="/dsa">${icon('binary', 'sm')} DSA Map</a>
        <button class="iconbtn" id="dsaClose" type="button" aria-label="Close">${icon('x', 'sm')}</button></header>
      <div class="dsa-legend" id="dsaLegend"></div>
      <div class="dsa-log" id="dsaLog"></div>
      <footer>Shown for every action. Each line is one real operation, recorded by <code>src/dsa/trace.hpp</code> while the request ran.</footer>
    </section>`;
  document.body.appendChild(dock);
  const panel = dock.querySelector('#dsaPanel'), fab = dock.querySelector('#dsaFab'), log = dock.querySelector('#dsaLog');
  const events = [];
  let total = 0;
  const setOpen = v => {
    panel.classList.toggle('hidden', !v); fab.setAttribute('aria-expanded', v);
    try { sessionStorage.setItem('cp-dsa-open', v ? '1' : '0'); } catch (e) {}
  };
  fab.onclick = () => setOpen(panel.classList.contains('hidden'));
  dock.querySelector('#dsaClose').onclick = () => setOpen(false);

  function render() {
    const used = {};
    events.forEach(ev => ev.ops.forEach(o => used[o.ds] = (used[o.ds] || 0) + 1));
    dock.querySelector('#dsaLegend').innerHTML = Object.keys(used).map(ds => `<span style="--c:${color(ds)}"><i></i>${esc(ds)} <b>${used[ds]}</b></span>`).join('');
    log.innerHTML = events.length ? events.map(ev => `
      <div class="dsa-ev ${ev.fresh ? 'fresh' : ''}">
        <div class="ev-h"><span class="m ${ev.method.toLowerCase()}">${ev.method === 'PAGE' ? 'PAGE' : ev.method}</span><b>${esc(ev.title)}</b>${ev.times > 1 ? `<span class="x">×${ev.times}</span>` : ''}<span class="t">${ev.at.toLocaleTimeString([], {hour: '2-digit', minute: '2-digit', second: '2-digit'})}</span></div>
        <ol>${ev.ops.map(o => `<li style="--c:${color(o.ds)}">
          <span class="ds" title="${esc(FILE[o.ds] ? 'src/' + FILE[o.ds] : '')}">${esc(o.ds)}</span>
          <code class="op">${esc(o.op)}</code><span class="big">${esc(o.cost)}</span>
          ${o.note ? `<small>${esc(o.note)}</small>` : ''}</li>`).join('')}</ol>
      </div>`).join('') : '<div class="dsa-empty">Do something in the app (report, search, change a status) and the operations appear here.</div>';
    dock.querySelector('#dsaN').textContent = total;
    events.forEach(ev => ev.fresh = false);
  }

  window.dsaInspect = function (url, method, ops, title) {
    if (!ops || !ops.length) return;
    const path = url.split('?')[0], sig = path + JSON.stringify(ops.map(o => o.op));
    const poll = POLL.test(path) && method === 'GET';
    const last = events[0];
    if (last && last.sig === sig) { last.times++; last.at = new Date(); }
    else {
      events.unshift({sig, method, title: title || label(url, method), ops, at: new Date(), times: 1, fresh: true});
      if (events.length > 14) events.pop();
      total += ops.length;
    }
    // a click or form the user made: open the panel and pulse the button so the audience sees it
    if (!poll && on()) {
      fab.classList.remove('pulse'); void fab.offsetWidth; fab.classList.add('pulse');
      if (method === 'POST') setOpen(true);
    }
    render();
  };

  if (Array.isArray(window.DSA_PAGE) && window.DSA_PAGE.length)
    window.dsaInspect(location.pathname, 'PAGE', window.DSA_PAGE, 'This page: ' + (document.querySelector('.phead h1') || {}).textContent);
  else render();
  try { if (sessionStorage.getItem('cp-dsa-open') === '1') setOpen(true); } catch (e) {}
  sync();
})();
