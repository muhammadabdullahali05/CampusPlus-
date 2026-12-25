/* Admin portal: the 24-hour alarm.
   An office's issue that is still unresolved 24 hours after it was reported raises an alarm.
   Office staff see a flashing bar on every page with a siren sound until they acknowledge it;
   acknowledging silences it for an hour, and the bar stays until the issue is resolved.
   The faculty monitor and the Rector see a quiet campus-wide version. */
(function () {
  const bar = document.getElementById('alarmBar');
  if (!bar || !window.ME) return;
  const STAFF = ME.role === 'staff';
  const store = (k, v) => { try { if (v === undefined) return localStorage.getItem(k); localStorage.setItem(k, v); } catch (e) { return null; } };
  let muted = store('cp-alarm-mute') === '1', audio = null, lastRing = 0, sig = '';
  const hrs = v => { const r = Math.round(v); return v >= 48 ? `${Math.floor(r / 24)} d ${r % 24} h` : `${r} h`; };

  // a short two-tone siren made with the Web Audio API (no sound file needed)
  function ring() {
    try {
      audio = audio || new (window.AudioContext || window.webkitAudioContext)();
      if (audio.state === 'suspended') audio.resume();
      const t0 = audio.currentTime + 0.02;
      for (let i = 0; i < 6; i++) {
        const o = audio.createOscillator(), g = audio.createGain(), t = t0 + i * 0.26;
        o.type = 'triangle'; o.frequency.setValueAtTime(i % 2 ? 660 : 880, t);
        g.gain.setValueAtTime(0.0001, t); g.gain.exponentialRampToValueAtTime(0.18, t + 0.02); g.gain.exponentialRampToValueAtTime(0.0001, t + 0.23);
        o.connect(g).connect(audio.destination); o.start(t); o.stop(t + 0.25);
      }
    } catch (e) { /* audio not available */ }
  }
  // browsers only allow sound after the user has clicked or typed on the page
  const unlock = () => { try { audio = audio || new (window.AudioContext || window.webkitAudioContext)(); if (audio.state === 'suspended') audio.resume(); } catch (e) {} };
  document.addEventListener('pointerdown', unlock, {once: true});
  document.addEventListener('keydown', unlock, {once: true});

  function render(d) {
    const A = d.alarms, live = A.filter(a => !a.acked);
    const side = document.getElementById('sideAlarm');
    if (side) { side.textContent = A.length; side.classList.toggle('hidden', !A.length); }
    document.getElementById('bellBtn') && document.getElementById('bellBtn').classList.toggle('ringing', STAFF && live.length > 0);
    if (!A.length) { bar.classList.add('hidden'); sig = ''; return; }
    const state = !STAFF ? 'info' : live.length ? 'ringing' : 'quiet';
    const o = A[0], where = STAFF ? ME.office : 'across campus';
    const title = STAFF
      ? (live.length ? `24-hour alarm · ${A.length} unresolved issue${A.length > 1 ? 's' : ''}` : `Alarm acknowledged · ${A.length} still unresolved`)
      : `${A.length} issue${A.length > 1 ? 's' : ''} unresolved for over 24 hours ${where}`;
    const sub = STAFF
      ? (live.length ? `Open for more than 24 hours. Oldest: ${o.id} ${o.category_label}, ${o.location}, waiting ${hrs(o.age_h)}.` : `The alarm will sound again in an hour unless these issues are resolved.`)
      : `Oldest: ${o.id} at ${o.office}, waiting ${hrs(o.age_h)}. The office alarm repeats until it's resolved.`;
    const key = [state, A.map(a => a.id + a.acked).join(), muted].join('|');
    if (key !== sig) {
      sig = key;
      bar.className = 'alarm-bar ' + state;
      bar.innerHTML = `<div class="ab-ic">${icon(STAFF ? 'siren' : 'alarm-clock')}</div>
        <div class="ab-t"><b>${esc(title)}</b><span>${esc(sub)}</span></div>
        <div class="ab-list">${A.slice(0, 4).map(a => `<a href="/tickets/${a.id}" title="${esc(a.category_label + ' · ' + a.location)}"><b>${a.id}</b> · ${hrs(a.age_h)}</a>`).join('')}${A.length > 4 ? `<a href="${STAFF ? '/staff' : '/rector'}">+${A.length - 4} more</a>` : ''}</div>
        <div class="ab-act">
          ${STAFF ? `<button class="iconbtn" id="abMute" type="button" data-tip="${muted ? 'Turn alarm sound on' : 'Mute alarm sound'}" aria-label="${muted ? 'Turn alarm sound on' : 'Mute alarm sound'}">${icon(muted ? 'volume-x' : 'volume-2')}</button>` : ''}
          ${STAFF && live.length ? `<button class="btn sm ack" id="abAck" type="button">${icon('check', 'sm')} Acknowledge</button>` : ''}
          ${!STAFF ? `<a class="btn sm" href="${ME.role === 'rector' ? '/rector' : '/oversight'}">View overdue issues</a>` : ''}
        </div>`;
      const ack = document.getElementById('abAck'), mute = document.getElementById('abMute');
      if (ack) ack.onclick = async () => {
        try { const r = await api('/api/alarms/ack', {}); toast('Alarm acknowledged', `${r.acknowledged} issue${r.acknowledged === 1 ? '' : 's'} acknowledged. The alarm will sound again in 1 hour if still unresolved.`, 'warn'); load(); }
        catch (e) { toast("Couldn't acknowledge the alarm", e.message, 'danger'); }
      };
      if (mute) mute.onclick = () => { muted = !muted; store('cp-alarm-mute', muted ? '1' : '0'); sig = ''; load(); if (!muted) ring(); };
      bar.classList.remove('hidden');
    }
    if (state === 'ringing' && !muted && Date.now() - lastRing > 45000) { lastRing = Date.now(); ring(); }
  }
  async function load() { try { render(await api('/api/alarms')); } catch (e) { /* logged out or offline */ } }
  load();
  setInterval(load, 10000);
})();
