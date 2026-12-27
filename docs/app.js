/* Dual-Engine Interactive Storage Lab (Bitcask + Mini-LSM + Bloom Filter) + Real CSV Explorer */
(function () {
  const keyInput = document.getElementById('keyInput');
  const valInput = document.getElementById('valInput');
  const traceBanner = document.getElementById('traceBanner');
  const logTape = document.getElementById('logTape');
  const hashIndex = document.getElementById('hashIndex');
  const memtableView = document.getElementById('memtableView');
  const sstView = document.getElementById('sstView');
  const bcStats = document.getElementById('bcStats');
  const lsmStats = document.getElementById('lsmStats');

  let log = [];          // Bitcask records: {id, key, val, flag, crc, corrupt}
  let bcIdx = {};        // key -> record id
  let nextRecId = 1;

  let mem = {};          // Mini-LSM sorted memtable: key -> string | null (tombstone)
  let ssts = [];         // Immutable SSTables: {id, entries: [[k,v|null]...], bits: bool[32]}
  let nextSstId = 1;
  let bloomSkips = 0;

  const fakeCrc = (s) => {
    let h = 0x811c9dc5;
    for (let i = 0; i < s.length; i++) {
      h ^= s.charCodeAt(i);
      h = Math.imul(h, 0x01000193) >>> 0;
    }
    return h.toString(16).toUpperCase().padStart(8, '0');
  };

  const bloomHashes = (key) => {
    let h1 = 0, h2 = 5381;
    for (let i = 0; i < key.length; i++) {
      h1 = (Math.imul(h1, 31) + key.charCodeAt(i)) >>> 0;
      h2 = (Math.imul(h2, 33) ^ key.charCodeAt(i)) >>> 0;
    }
    return [h1 % 32, h2 % 32, (h1 + h2) % 32];
  };

  const makeBloom = (entries) => {
    const bits = Array(32).fill(false);
    for (const [k] of entries) for (const b of bloomHashes(k)) bits[b] = true;
    return bits;
  };

  const flushMemtable = () => {
    const keys = Object.keys(mem).sort();
    if (keys.length === 0) return false;
    const entries = keys.map((k) => [k, mem[k]]);
    ssts.push({ id: nextSstId++, entries, bits: makeBloom(entries) });
    mem = {};
    return true;
  };

  const doPut = (k, v) => {
    const id = nextRecId++;
    const crc = fakeCrc(`${k}=${v}`);
    log.push({ id, key: k, val: v, flag: 'PUT', crc, corrupt: false });
    bcIdx[k] = id;
    mem[k] = v;
    let flushed = false;
    if (Object.keys(mem).length >= 4) flushed = flushMemtable();
    traceBanner.innerHTML = `PUT(<code>${k}</code>, <code>${v}</code>) → Bitcask appended record #${id} (CRC <code>${crc}</code>) · LSM wrote WAL + Memtable${flushed ? ' → <strong>Flushed SSTable!</strong>' : ''}`;
  };

  const doDel = (k) => {
    if (!(k in bcIdx) && !(k in mem) && !ssts.some((s) => s.entries.some(([sk]) => sk === k))) {
      traceBanner.innerHTML = `DELETE(<code>${k}</code>) → key not present.`;
      return;
    }
    const id = nextRecId++;
    log.push({ id, key: k, val: '', flag: 'DEL', crc: fakeCrc(`DEL:${k}`), corrupt: false });
    delete bcIdx[k];
    mem[k] = null;
    if (Object.keys(mem).length >= 4) flushMemtable();
    traceBanner.innerHTML = `DELETE(<code>${k}</code>) → appended TOMBSTONE record #${id} (Bitcask + LSM Memtable).`;
  };

  const doGet = (k) => {
    const bcHit = k in bcIdx;
    let lsmTrace = '';
    if (k in mem) {
      lsmTrace = mem[k] === null ? 'TOMBSTONE in Memtable' : `HIT in Memtable (<code>${mem[k]}</code>)`;
    } else {
      let found = false;
      let skipped = 0;
      for (let i = ssts.length - 1; i >= 0; i--) {
        const sst = ssts[i];
        const probes = bloomHashes(k);
        if (!probes.every((b) => sst.bits[b])) {
          skipped++; bloomSkips++;
          continue;
        }
        const entry = sst.entries.find(([sk]) => sk === k);
        if (entry) {
          lsmTrace = entry[1] === null ? `TOMBSTONE in SST#${sst.id}` : `HIT in SST#${sst.id} (<code>${entry[1]}</code>, ${skipped} Bloom skip${skipped === 1 ? '' : 's'})`;
          found = true;
          break;
        }
      }
      if (!found) lsmTrace = `MISS (${skipped} SSTable${skipped === 1 ? '' : 's'} skipped by Bloom filter)`;
    }
    traceBanner.innerHTML = `GET(<code>${k}</code>) → Bitcask: <strong>${bcHit ? `O(1) seek #${bcIdx[k]}` : 'MISS'}</strong> · LSM: <strong>${lsmTrace}</strong>`;
  };

  const doCompact = () => {
    const beforeLog = log.length;
    const liveKeys = Object.keys(bcIdx).sort();
    log = liveKeys.map((k) => {
      const old = log.find((r) => r.id === bcIdx[k]);
      return { ...old };
    });
    const reclaimed = beforeLog - log.length;

    flushMemtable();
    const merged = {};
    for (const s of ssts) for (const [k, v] of s.entries) merged[k] = v;
    const liveEntries = Object.keys(merged).sort().filter((k) => merged[k] !== null).map((k) => [k, merged[k]]);
    ssts = liveEntries.length ? [{ id: nextSstId++, entries: liveEntries, bits: makeBloom(liveEntries) }] : [];
    traceBanner.innerHTML = `COMPACT/FLUSH → Bitcask reclaimed <strong>${reclaimed}</strong> stale/tombstone record(s) · LSM merged SSTables into ${ssts.length} sorted SSTable.`;
  };

  const render = () => {
    const liveCount = Object.keys(bcIdx).length;
    const staleCount = log.filter((r) => !r.corrupt && (r.flag === 'DEL' || bcIdx[r.key] !== r.id)).length;
    bcStats.textContent = `${liveCount} live · ${staleCount} stale · ${log.length} recs`;
    lsmStats.textContent = `${Object.keys(mem).length} mem · ${ssts.length} SST · ${bloomSkips} skips`;

    logTape.innerHTML = log.length === 0
      ? `<div class="rec" style="color:var(--muted)">(empty log file)</div>`
      : log.map((r) => {
          if (r.corrupt) return `<div class="rec corrupt"><span>[??] CORRUPT PARTIAL TAIL (bad magic/CRC)</span><span>UNCOMMITTED</span></div>`;
          const isLive = r.flag === 'PUT' && bcIdx[r.key] === r.id;
          const cls = r.flag === 'DEL' ? 'tomb' : isLive ? 'live' : 'stale';
          return `<div class="rec ${cls}"><span>#${r.id} [K][${r.crc}] ${r.flag} <strong>${r.key}</strong>${r.val ? `=${r.val}` : ''}</span><span>${r.flag === 'DEL' ? 'TOMB' : isLive ? 'LIVE' : 'STALE'}</span></div>`;
        }).join('');

    const idxKeys = Object.keys(bcIdx).sort();
    hashIndex.innerHTML = idxKeys.length === 0
      ? `<span style="color:var(--muted);font-family:var(--font-mono);font-size:.73rem">(empty index)</span>`
      : idxKeys.map((k) => `<span class="kv-chip">${k} → #${bcIdx[k]}</span>`).join('');

    const mKeys = Object.keys(mem).sort();
    memtableView.innerHTML = mKeys.length === 0
      ? `<span style="color:var(--muted);font-family:var(--font-mono);font-size:.73rem">(empty memtable)</span>`
      : mKeys.map((k) => `<span class="kv-chip${mem[k] === null ? ' tomb' : ''}">${k}: ${mem[k] === null ? 'TOMB' : mem[k]}</span>`).join('');

    sstView.innerHTML = ssts.length === 0
      ? `<span style="color:var(--muted);font-family:var(--font-mono);font-size:.73rem">(no flushed SSTables yet — PUT 4 keys or click Compact / Flush)</span>`
      : [...ssts].reverse().map((s) => `
        <div class="sst-box">
          <div class="sst-head"><span>SST#${s.id}</span><span>[${s.entries[0][0]} … ${s.entries[s.entries.length - 1][0]}] · ${s.entries.length} keys</span></div>
          <div class="chip-grid">${s.entries.map(([k, v]) => `<span class="kv-chip${v === null ? ' tomb' : ''}">${k}:${v === null ? 'DEL' : v}</span>`).join('')}</div>
          <div class="bloom-strip" title="32-bit Bloom Filter">${s.bits.map((b) => `<i class="b-bit${b ? ' on' : ''}"></i>`).join('')}</div>
        </div>`).join('');
  };

  const seedDemo = () => {
    log = []; bcIdx = {}; nextRecId = 1; mem = {}; ssts = []; nextSstId = 1; bloomSkips = 0;
    doPut('user:1', 'alice');
    doPut('user:2', 'bob');
    doPut('user:3', 'carol');
    doPut('user:1', 'alice_v2');
    doPut('user:4', 'dave');
    traceBanner.innerHTML = `Pre-loaded 5 writes (notice <strong>user:1</strong> stale in Bitcask &amp; SST#1 flushed in LSM). Try <strong>GET missing:99</strong> or <strong>Compact / Flush</strong>!`;
    render();
  };

  document.getElementById('btnPut').addEventListener('click', () => {
    const k = keyInput.value.trim(); const v = valInput.value.trim() || 'v';
    if (k) { doPut(k, v); render(); }
  });
  document.getElementById('btnGet').addEventListener('click', () => {
    const k = keyInput.value.trim(); if (k) { doGet(k); render(); }
  });
  document.getElementById('btnDel').addEventListener('click', () => {
    const k = keyInput.value.trim(); if (k) { doDel(k); render(); }
  });
  document.getElementById('btnStorm').addEventListener('click', () => {
    const k = keyInput.value.trim() || 'hot:key';
    for (let i = 1; i <= 6; i++) doPut(k, `v${i}`);
    traceBanner.innerHTML = `Overwrite storm: appended 6 versions of <code>${k}</code> — notice 5 STALE records piling up in Bitcask! Click <strong>Compact / Flush</strong> to reclaim.`;
    render();
  });
  document.getElementById('btnCompact').addEventListener('click', () => { doCompact(); render(); });
  document.getElementById('btnCrash').addEventListener('click', () => {
    log.push({ id: -1, key: '', val: '', flag: 'BAD', crc: '00000000', corrupt: true });
    traceBanner.innerHTML = `CRASH INJECTED → partial/garbage tail bytes appended. Click <strong>Recover</strong> to run CRC32 verification &amp; tail truncation.`;
    render();
  });
  document.getElementById('btnRecover').addEventListener('click', () => {
    const bad = log.filter((r) => r.corrupt).length;
    log = log.filter((r) => !r.corrupt);
    traceBanner.innerHTML = bad > 0
      ? `RECOVERY COMPLETE → truncated <strong>${bad}</strong> corrupt tail frame(s). All ${Object.keys(bcIdx).length} committed keys intact!`
      : `RECOVERY CHECK → 0 corrupted tail bytes found. Log clean!`;
    render();
  });
  document.getElementById('btnReset').addEventListener('click', seedDemo);

  seedDemo();

  // Chart tabs
  const img = document.getElementById('activeChartImg');
  const capEl = document.getElementById('activeChartCaption');
  document.querySelectorAll('.tab[data-chart]').forEach((btn) => {
    btn.addEventListener('click', () => {
      document.querySelectorAll('.tab[data-chart]').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      img.src = `./charts/${btn.getAttribute('data-chart')}`;
      capEl.textContent = btn.getAttribute('data-caption');
    });
  });

  // Measured CSV Table
  const data = window.KVLOG_DATA;
  const wrap = document.getElementById('engineTableWrap');
  if (data && data.engines && wrap) {
    wrap.innerHTML = `<table>
      <thead><tr><th>Engine</th><th>PUT (ops/s)</th><th>GET Hit (ops/s)</th><th>GET Miss (ops/s)</th><th>Scan (ms)</th><th>Before</th><th>After</th><th>Write Amp</th><th>Bloom Skips</th><th>Miss Disk Reads</th></tr></thead>
      <tbody>${data.engines.map((r) => `
        <tr class="${r.engine === 'LSM_Bloom10' ? 'highlight' : ''}">
          <td>${r.engine}</td>
          <td>${Math.round(Number(r.put_ops_s)).toLocaleString()}</td>
          <td>${Math.round(Number(r.get_hit_ops_s)).toLocaleString()}</td>
          <td>${Math.round(Number(r.get_miss_ops_s)).toLocaleString()}</td>
          <td>${Number(r.scan_ms).toFixed(3)} ms</td>
          <td>${(Number(r.bytes_before_compact) / 1024).toFixed(1)} KB</td>
          <td>${(Number(r.bytes_after_compact) / 1024).toFixed(1)} KB</td>
          <td>${Number(r.write_amp).toFixed(2)}×</td>
          <td>${r.bloom_skips}</td>
          <td>${r.disk_reads_miss}</td>
        </tr>`).join('')}</tbody>
    </table>`;
  }
})();
