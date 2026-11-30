/* ReliefRoute browser frontend (web/README.md)
 Classes: ApiClient (the routes of web/API.md), MapView (Leaflet map), RunPanel
 (methods, deadline, supply what-ifs, closed roads), Dashboard (comparison
 table and charts), ExperimentsView (sensitivity table, grid heat map),
 Editor (add / move / change / delete sites and depots, save) and App (glue).
 No algorithms here: every allocation, metric, link and total comes from the
 C++ server; this file only asks for them and draws what comes back. */
'use strict';

// Same origin when the C++ server serves web/; a page opened as a file talks to localhost
const API_BASE = location.protocol === 'file:' ? 'http://localhost:8080' : '';

// ---------- small helpers ----------
const $ = (id) => document.getElementById(id);
const esc = (s) => String(s).replace(/[&<>"']/g, (c) =>
  ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const fmt = (x, d = 0) => (x === null || x === undefined ? '–'
  : Number(x).toLocaleString(undefined, { minimumFractionDigits: d, maximumFractionDigits: d }));
const pct = (x) => (x === null || x === undefined ? '–' : (100 * x).toFixed(1) + '%');

// Linear blend between two #rrggbb colors, t in [0, 1]
function blend(a, b, t) {
  const p = (h, i) => parseInt(h.slice(i, i + 2), 16);
  const c = [1, 3, 5].map((i) => Math.round(p(a, i) + (p(b, i) - p(a, i)) * t));
  return '#' + c.map((v) => v.toString(16).padStart(2, '0')).join('');
}
const clamp01 = (t) => Math.max(0, Math.min(1, t));
// Fill rate: red (0) -> yellow (0.5) -> green (1)
const fillColor = (f) => (f < 0.5 ? blend('#c0392b', '#f1c40f', clamp01(f / 0.5))
  : blend('#f1c40f', '#2e8b57', clamp01((f - 0.5) / 0.5)));
// Urgency relative to the most urgent site: pale yellow -> deep red
const urgencyColor = (u, max) => blend('#fde68a', '#b91c1c', clamp01(max > 0 ? u / max : 0));
// Gap: white (0) -> red (30% or more)
const gapColor = (g) => blend('#ffffff', '#e4572e', clamp01(g / 0.3));

function toast(message, ok = false) {
  const t = $('toast');
  t.textContent = message;
  t.className = 'toast' + (ok ? ' ok' : '');
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => t.classList.add('hidden'), ok ? 3000 : 7000);
}

// ---------- ApiClient: one method per route of web/API.md ----------
class ApiClient {
  async request(path, options = {}) {
    let response;
    try {
      response = await fetch(API_BASE + path, options);
    } catch (e) {
      throw new Error('Server not reachable. Start ./build-release/reliefroute-server from the repo root.');
    }
    const body = await response.json().catch(() => ({}));
    if (!response.ok) {
      const err = body.error || {};
      const e = new Error(err.message || 'HTTP ' + response.status);
      e.problems = err.problems || [];
      throw e;
    }
    return body;
  }
  health() { return this.request('/api/health'); }
  methods() { return this.request('/api/methods'); }
  scenarios() { return this.request('/api/scenarios'); }
  scenario(name) { return this.request('/api/scenarios/' + encodeURIComponent(name)); }
  roads(name) { return this.request('/api/scenarios/' + encodeURIComponent(name) + '/roads'); }
  run(params) { return this.request('/api/run?' + new URLSearchParams(params)); }
  sensitivity() { return this.request('/api/experiments/sensitivity'); }
  grid(params) { return this.request('/api/experiments/grid?' + new URLSearchParams(params)); }
  save(scenario) {
    return this.request('/api/scenarios', {
      method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(scenario),
    });
  }
}

// ---------- MapView: draws a scenario, one allocation, and the road layer ----------
class MapView {
  constructor(elementId) {
    this.map = L.map(elementId, { preferCanvas: true }).setView([28.5, -82.5], 6);
    L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png', {
      maxZoom: 18, attribution: '&copy; OpenStreetMap contributors',
    }).addTo(this.map);
    this.roadsLayer = L.layerGroup().addTo(this.map);
    this.linesLayer = L.layerGroup().addTo(this.map);
    this.markersLayer = L.layerGroup().addTo(this.map);
    // Roads get their own pane above the shipment lines so a click always reaches a road
    this.map.createPane('roads').style.zIndex = 450;
    this.roadRenderer = L.canvas({ padding: 0.5, pane: 'roads' });
    this.siteMarkers = new Map();
    this.depotMarkers = new Map();
  }

  /* Draws sites (circles, colored by urgency, sized by demand) and depots
     (squares sized by supply). handlers: { popup(kind, item), drag(kind, item, latlng) } */
  drawScenario(scn, handlers, { draggable = false, fit = true } = {}) {
    this.markersLayer.clearLayers();
    this.linesLayer.clearLayers();
    this.siteMarkers.clear();
    this.depotMarkers.clear();
    const maxDemand = Math.max(1, ...scn.sites.map((s) => s.demand));
    const maxSupply = Math.max(1, ...scn.depots.map((d) => d.supply));
    this.maxUrgency = Math.max(0, ...scn.sites.map((s) => s.urgency));
    const unreachable = new Set(scn.unreachableSites || []);
    for (const s of scn.sites) {
      const size = Math.round(10 + 18 * Math.sqrt(s.demand / maxDemand));
      const m = L.marker([s.lat, s.lon], { icon: this.siteIcon(size, urgencyColor(s.urgency, this.maxUrgency),
        unreachable.has(s.id)), draggable, riseOnHover: true });
      m.size = size;
      m.unreachable = unreachable.has(s.id);
      this.wire(m, 'site', s, handlers);
      this.siteMarkers.set(s.id, m);
    }
    for (const d of scn.depots) {
      const size = Math.round(10 + 16 * Math.sqrt(d.supply / maxSupply));
      const m = L.marker([d.lat, d.lon], { icon: L.divIcon({ className: 'depot-icon' + (draggable ? ' edit' : ''),
        iconSize: [size, size] }), draggable, zIndexOffset: 500 });
      this.wire(m, 'depot', d, handlers);
      this.depotMarkers.set(d.id, m);
    }
    if (fit) {
      const pts = [...scn.sites, ...scn.depots].map((p) => [p.lat, p.lon]);
      if (pts.length) this.map.fitBounds(pts, { padding: [30, 30], maxZoom: 11 });
    }
  }

  siteIcon(size, color, unreachable) {
    const border = unreachable ? '2px dashed #555' : '2px solid #fff';
    return L.divIcon({ className: '', iconSize: [size, size],
      html: `<div style="width:${size}px;height:${size}px;border-radius:50%;background:${color};` +
            `border:${border};box-shadow:0 0 0 1px rgba(0,0,0,.35)"></div>` });
  }

  wire(marker, kind, item, handlers) {
    marker.bindPopup(() => handlers.popup(kind, item), { maxWidth: 320 });
    marker.on('dragend', () => handlers.drag && handlers.drag(kind, item, marker.getLatLng()));
    marker.addTo(this.markersLayer);
  }

  // Colors every site by its fill rate and draws one line per shipment
  showResult(result, scn, unreachable = []) {
    this.linesLayer.clearLayers();
    // This run's unreachable sites (closures or a shorter deadline can cut some off)
    const cut = new Set(unreachable);
    for (const [id, m] of this.siteMarkers) m.unreachable = cut.has(id);
    const byId = new Map(scn.depots.map((d) => [d.id, d]));
    const siteById = new Map(scn.sites.map((s) => [s.id, s]));
    const maxUnits = Math.max(1, ...result.shipments.map((s) => s.units));
    for (const sh of result.shipments) {
      const d = byId.get(sh.depotId);
      const s = siteById.get(sh.siteId);
      if (!d || !s) continue;
      L.polyline([[d.lat, d.lon], [s.lat, s.lon]], {
        color: '#1f5fa8', opacity: 0.55, weight: 1 + 6 * Math.sqrt(sh.units / maxUnits), interactive: true,
      }).bindTooltip(`${esc(d.name)} → ${esc(s.name)}: ${fmt(sh.units)} kits` +
        (sh.minutes !== undefined ? ` (${fmt(sh.minutes, 1)} min)` : ''), { sticky: true })
        .addTo(this.linesLayer);
    }
    for (const row of result.sites) {
      const m = this.siteMarkers.get(row.siteId);
      if (m) m.setIcon(this.siteIcon(m.size, fillColor(row.fill), m.unreachable));
    }
  }

  // Back to urgency colors, no lines
  clearResult(scn) {
    this.linesLayer.clearLayers();
    const cut = new Set(scn.unreachableSites || []);
    for (const [id, m] of this.siteMarkers) m.unreachable = cut.has(id);
    for (const s of scn.sites) {
      const m = this.siteMarkers.get(s.id);
      if (m) m.setIcon(this.siteIcon(m.size, urgencyColor(s.urgency, this.maxUrgency), m.unreachable));
    }
  }

  // Road layer on one canvas (tens of thousands of segments); click toggles a closure
  drawRoads(roads, closed, onToggle) {
    this.roadsLayer.clearLayers();
    for (const r of roads) {
      const key = r.u + '-' + r.v;
      const line = L.polyline([r.from, r.to], { renderer: this.roadRenderer, weight: 3 });
      const restyle = () => line.setStyle(closed.has(key)
        ? { color: '#c0392b', weight: 5, opacity: 1, dashArray: '6 4' }
        : { color: '#5b6573', weight: 3, opacity: 0.55, dashArray: null });
      restyle();
      line.bindTooltip(`road ${key}, ${fmt(r.minutes, 2)} min${r.oneWay ? ', one way' : ''}`, { sticky: true });
      line.on('click', () => { onToggle(key); restyle(); });
      line.addTo(this.roadsLayer);
    }
  }
  hideRoads() { this.roadsLayer.clearLayers(); }

  focus(kind, id) {
    const m = (kind === 'site' ? this.siteMarkers : this.depotMarkers).get(id);
    if (!m) return false;
    this.map.setView(m.getLatLng(), Math.max(this.map.getZoom(), 9));
    m.openPopup();
    return true;
  }
}

// ---------- RunPanel: methods, deadline and what-ifs -> /api/run parameters ----------
class RunPanel {
  constructor(methods) {
    this.methods = methods;
    this.supply = new Map();   // depotId -> what-if units (only changed depots)
    this.closed = new Set();   // "u-v" roads closed for the next run
    $('methods').innerHTML = methods.map((m) =>
      `<label><input type="checkbox" value="${esc(m.id)}" checked> ${esc(m.id)} ${esc(m.name)}</label>`).join('');
    $('whatif-reset').onclick = () => { this.supply.clear(); this.drawSupplies(this.scn); };
  }

  // New scenario: forget the what-ifs, list its depots, show the deadline box if it has roads
  load(scn) {
    this.scn = scn;
    this.supply.clear();
    this.closed.clear();
    this.drawSupplies(scn);
    this.updateBadges();
    $('deadline-row').classList.toggle('hidden', !scn.hasRoads);
    $('deadline').value = scn.deadline || '';
  }

  drawSupplies(scn) {
    $('supplies').innerHTML = scn.depots.map((d) =>
      `<label title="${esc(d.name)}"><span>${d.id} · ${esc(d.name)}</span>` +
      `<input type="number" min="0" step="1" data-id="${d.id}" data-base="${d.supply}" value="${d.supply}"></label>`).join('');
    for (const input of $('supplies').querySelectorAll('input')) {
      input.oninput = () => {
        const id = Number(input.dataset.id);
        const changed = input.value !== '' && Number(input.value) !== Number(input.dataset.base);
        if (changed) this.supply.set(id, input.value); else this.supply.delete(id);
        input.classList.toggle('changed', changed);
        this.updateBadges();
      };
    }
    this.updateBadges();
  }

  toggleRoad(key) {
    if (this.closed.has(key)) this.closed.delete(key); else this.closed.add(key);
    this.updateBadges();
  }

  updateBadges() {
    $('whatif-count').textContent = this.supply.size ? this.supply.size + ' changed' : '';
    $('closed-count').textContent = this.closed.size ? this.closed.size + ' closed' : '';
  }

  // Query parameters for GET /api/run
  params() {
    const ids = [...$('methods').querySelectorAll('input:checked')].map((c) => c.value);
    if (!ids.length) throw new Error('Pick at least one method.');
    const p = { scenario: this.scn.name, methods: ids.join(',') };
    if (this.supply.size) p.supply = [...this.supply].map(([id, units]) => id + ':' + units).join(',');
    if (this.scn.hasRoads) {
      if (this.closed.size) p.closed = [...this.closed].join(',');
      if ($('deadline').value) p.deadline = $('deadline').value;
    }
    return p;
  }
}

// ---------- Dashboard: metrics table and bar charts for one run ----------
class Dashboard {
  constructor() { this.charts = []; }

  clear() {
    $('metrics').innerHTML = '';
    $('compare-title').textContent = '';
    $('compare-empty').classList.remove('hidden');
    this.charts.forEach((c) => c.destroy());
    this.charts = [];
  }

  render(run, title) {
    this.clear();
    $('compare-empty').classList.add('hidden');
    $('compare-title').textContent = '· ' + title;
    const head = ['Method', 'Kits delivered', 'Urgency-weighted', 'Gap to best', 'Coverage',
      'Min fill', 'Sites with nothing', 'Runtime (ms)', 'Valid'];
    const rows = run.results.map((r) => {
      const m = r.metrics;
      return `<tr class="${run.best && run.best.method === r.method ? 'best' : ''}">` +
        `<td>${esc(r.method)} ${esc(r.name)}</td><td>${fmt(m.delivered)}</td><td>${fmt(m.weighted, 1)}</td>` +
        `<td>${pct(m.gap)}</td><td>${pct(m.coverage)}</td><td>${pct(m.minFill)}</td>` +
        `<td>${fmt(m.sitesWithNothing)}</td><td>${fmt(m.runtimeMs, 3)}</td>` +
        `<td class="${m.valid ? '' : 'bad'}">${m.valid ? 'yes' : 'NO'}</td></tr>`;
    });
    $('metrics').innerHTML = `<thead><tr>${head.map((h) => `<th>${h}</th>`).join('')}</tr></thead>` +
      `<tbody>${rows.join('')}</tbody>` +
      `<tfoot><tr><td colspan="9" class="muted" style="text-align:left">Total demand ${fmt(run.totals.demand)} · ` +
      `total supply ${fmt(run.totals.supply)} · links ${fmt(run.network.links)} (${esc(run.network.source)}) · ` +
      `best: ${run.best ? esc(run.best.method) : '–'}</td></tr></tfoot>`;

    if (typeof Chart === 'undefined') return;  // CDN blocked: the table is still there
    const labels = run.results.map((r) => r.method);
    const bar = (id, title, datasets, percent) => {
      this.charts.push(new Chart($(id), {
        type: 'bar',
        data: { labels, datasets },
        options: {
          maintainAspectRatio: false,
          plugins: { title: { display: true, text: title }, legend: { display: datasets.length > 1 } },
          scales: { y: { beginAtZero: true, ...(percent ? { max: 100, ticks: { callback: (v) => v + '%' } } : {}) } },
        },
      }));
    };
    const pick = (key, scale = 1) => run.results.map((r) => r.metrics[key] * scale);
    bar('chart-weighted', 'Urgency-weighted value (higher is better)',
      [{ label: 'weighted', data: pick('weighted'), backgroundColor: '#1f5fa8' }]);
    bar('chart-delivered', 'Kits delivered', [{ label: 'kits', data: pick('delivered'), backgroundColor: '#4a7fb5' }]);
    bar('chart-fill', 'Coverage and minimum fill rate (%)', [
      { label: 'coverage', data: pick('coverage', 100), backgroundColor: '#2e8b57' },
      { label: 'min fill', data: pick('minFill', 100), backgroundColor: '#e4a72e' }], true);
    bar('chart-runtime', 'Runtime (ms)', [{ label: 'ms', data: pick('runtimeMs'), backgroundColor: '#66717e' }]);
  }
}

// ---------- ExperimentsView: Milton sensitivity table, synthetic grid heat map ----------
class ExperimentsView {
  constructor(api) {
    this.api = api;
    $('sens-metric').onchange = () => this.drawSensitivity();
    $('g-run').onclick = () => this.runGrid();
    for (const id of ['g-method', 'g-size', 'g-crit']) $(id).onchange = () => this.drawHeat();
  }

  async open() {
    if (this.sens) return;
    try {
      this.sens = (await this.api.sensitivity()).rows;
      this.drawSensitivity();
    } catch (e) { $('sens-table').innerHTML = `<p class="muted">${esc(e.message)}</p>`; }
  }

  // Rows = scenario (rho, deadline) in file order, columns = methods
  drawSensitivity() {
    if (!this.sens) return;
    const key = $('sens-metric').value;
    const scenarios = [...new Map(this.sens.map((r) => [r.scenario, r])).values()];
    const methods = [...new Set(this.sens.map((r) => r.method))];
    const cell = new Map(this.sens.map((r) => [r.scenario + '|' + r.method, r]));
    const show = (v) => (key === 'sitesWithNothing' ? fmt(v) : pct(v));
    const shade = (v) => (key === 'gap' ? gapColor(v) : key === 'sitesWithNothing' ? '#fff'
      : fillColor(v));
    $('sens-table').innerHTML = `<table class="grid"><thead><tr><th>rho</th><th>deadline (min)</th>` +
      methods.map((m) => `<th>${esc(m)}</th>`).join('') + '</tr></thead><tbody>' +
      scenarios.map((s) => `<tr><td>${s.rho}</td><td>${s.deadline}</td>` + methods.map((m) => {
        const r = cell.get(s.scenario + '|' + m);
        return r ? `<td class="heat" style="background:${shade(r[key])}">${show(r[key])}</td>` : '<td>–</td>';
      }).join('') + '</tr>').join('') + '</tbody></table>';
  }

  async runGrid() {
    const p = { sizes: $('g-sizes').value, scarcity: $('g-scarcity').value, reach: $('g-reach').value,
      critical: $('g-critical').value, seeds: $('g-seeds').value };
    $('g-run').disabled = true;
    $('g-info').textContent = 'running…';
    try {
      this.grid = await this.api.grid(p);
      const g = this.grid.grid;
      const fill = (id, values) => { $(id).innerHTML = values.map((v) => `<option>${v}</option>`).join(''); };
      fill('g-method', [...new Set(this.grid.cells.map((c) => c.method))]);
      fill('g-size', g.sizes);
      fill('g-crit', g.critical);
      $('g-info').textContent = `${fmt(this.grid.rows)} runs, averaged over ${g.seeds} seed(s). ` +
        'Cell = mean gap to the best method in the run (white = none, red = 30% or more).';
      this.drawHeat();
    } catch (e) {
      $('g-info').textContent = '';
      toast(e.message);
    } finally { $('g-run').disabled = false; }
  }

  // Rows = scarcity, columns = reach, for the chosen method / size / critical share
  drawHeat() {
    if (!this.grid) return;
    const g = this.grid.grid;
    const method = $('g-method').value;
    const size = Number($('g-size').value);
    const crit = Number($('g-crit').value);
    const cell = new Map(this.grid.cells.filter((c) => c.method === method && c.size === size &&
      c.critical === crit).map((c) => [c.scarcity + '|' + c.reach, c]));
    $('heat').innerHTML = '<table class="grid"><thead><tr><th>scarcity \\ reach</th>' +
      g.reach.map((r) => `<th>${r}</th>`).join('') + '</tr></thead><tbody>' +
      g.scarcity.map((s) => `<tr><td>${s}</td>` + g.reach.map((r) => {
        const c = cell.get(s + '|' + r);
        return c ? `<td class="heat" style="background:${gapColor(c.meanGap)}" ` +
          `title="max gap ${pct(c.maxGap)}, mean min fill ${pct(c.meanMinFill)}, ${fmt(c.meanRuntimeMs, 3)} ms">` +
          `${pct(c.meanGap)}</td>` : '<td>–</td>';
      }).join('') + '</tr>').join('') + '</tbody></table>';
  }
}

// ---------- Editor: a working copy of the scenario, saved with POST /api/scenarios ----------
class Editor {
  constructor(app) {
    this.app = app;
    this.copy = null;
  }

  get active() { return this.copy !== null; }

  start(scn) {
    this.copy = JSON.parse(JSON.stringify({ sites: scn.sites, depots: scn.depots, links: scn.links || [] }));
    this.base = scn;
    $('edit-title').value = scn.title + ' (edited)';
    $('edit-problems').innerHTML = '';
    this.redraw(true);
  }

  stop() { this.copy = null; }

  redraw(fit = false) {
    this.app.map.drawScenario({ ...this.copy, unreachableSites: [] }, {
      popup: (kind, item) => this.form(kind, item),
      drag: (kind, item, ll) => { item.lat = +ll.lat.toFixed(6); item.lon = +ll.lng.toFixed(6); },
    }, { draggable: true, fit });
  }

  // Map click while editing: a new site or depot with the next free id
  add(latlng) {
    const kind = $('edit-kind').value;
    const list = kind === 'site' ? this.copy.sites : this.copy.depots;
    const id = Math.max(0, ...list.map((x) => x.id)) + 1;
    const item = kind === 'site'
      ? { id, name: 'New site ' + id, demand: 100, urgency: 5, lat: 0, lon: 0 }
      : { id, name: 'New depot ' + id, supply: 100, lat: 0, lon: 0 };
    item.lat = +latlng.lat.toFixed(6);
    item.lon = +latlng.lng.toFixed(6);
    list.push(item);
    this.redraw();
    this.app.map.focus(kind, id);
  }

  linkedIds(kind, item) {
    return this.copy.links.filter((l) => (kind === 'site' ? l.siteId : l.depotId) === item.id)
      .map((l) => (kind === 'site' ? l.depotId : l.siteId));
  }

  // Popup form; links are only edited by hand for scenarios without roads
  form(kind, item) {
    const div = document.createElement('div');
    div.className = 'edit-form';
    const num = (key, label, step) =>
      `<label>${label}<input name="${key}" type="number" step="${step}" value="${item[key]}"></label>`;
    const roads = this.base.hasRoads;
    div.innerHTML = `<b>${kind} ${item.id}</b>` +
      `<label>Name<input name="name" value="${esc(item.name)}"></label>` +
      (kind === 'site' ? num('demand', 'Demand', 1) + num('urgency', 'Urgency', 0.1) : num('supply', 'Supply', 1)) +
      (roads ? '<p class="muted">Links come from the road network.</p>'
        : `<label>Linked ${kind === 'site' ? 'depots' : 'sites'}<input name="links" ` +
          `value="${this.linkedIds(kind, item).join(',')}" placeholder="ids, comma separated"></label>` +
          '<label>New link cap.<input name="cap" type="number" min="0" step="1" value="' +
          (kind === 'site' ? item.demand : item.supply) + '"></label>') +
      '<button name="apply" class="primary">Apply</button> <button name="delete">Delete</button>';
    div.querySelector('[name=apply]').onclick = () => {
      const v = (n) => div.querySelector(`[name=${n}]`).value;
      item.name = v('name');
      if (kind === 'site') { item.demand = Number(v('demand')); item.urgency = Number(v('urgency')); }
      else item.supply = Number(v('supply'));
      if (!roads) this.setLinks(kind, item, v('links'), Number(v('cap')));
      this.redraw();
    };
    div.querySelector('[name=delete]').onclick = () => {
      const list = kind === 'site' ? this.copy.sites : this.copy.depots;
      list.splice(list.indexOf(item), 1);
      this.copy.links = this.copy.links.filter((l) => (kind === 'site' ? l.siteId : l.depotId) !== item.id);
      this.redraw();
    };
    return div;
  }

  // Keeps the capacity of links that stay; new ids get cap; the server checks the ids
  setLinks(kind, item, text, cap) {
    const wanted = text.split(',').map((t) => t.trim()).filter(Boolean).map(Number);
    const mine = (l) => (kind === 'site' ? l.siteId : l.depotId) === item.id;
    const other = (l) => (kind === 'site' ? l.depotId : l.siteId);
    const kept = this.copy.links.filter((l) => !mine(l) || wanted.includes(other(l)));
    const have = new Set(kept.filter(mine).map(other));
    for (const id of wanted) {
      if (have.has(id)) continue;
      kept.push(kind === 'site' ? { depotId: id, siteId: item.id, capacity: cap }
        : { depotId: item.id, siteId: id, capacity: cap });
    }
    this.copy.links = kept;
  }

  async save() {
    const body = { title: $('edit-title').value || 'Edited scenario', sites: this.copy.sites, depots: this.copy.depots };
    if (this.base.hasRoads) { body.base = this.base.name; body.deadline = this.base.deadline; }
    else body.links = this.copy.links.map(({ depotId, siteId, capacity }) => ({ depotId, siteId, capacity }));
    $('edit-problems').innerHTML = '';
    try {
      const saved = await this.app.api.save(body);
      toast(`Saved as ${saved.name}: ${saved.sites} sites, ${saved.depots} depots, ${saved.links} links`, true);
      $('edit-on').checked = false;
      this.stop();
      await this.app.loadScenarioList(saved.name);
    } catch (e) {
      toast(e.message);
      $('edit-problems').innerHTML = (e.problems || []).map((p) => `<li>${esc(p)}</li>`).join('');
    }
  }
}

// ---------- App: wires the panels together ----------
class App {
  constructor() {
    this.api = new ApiClient();
    this.map = new MapView('map');
    this.dashboard = new Dashboard();
    this.experiments = new ExperimentsView(this.api);
    this.editor = new Editor(this);
    this.scn = null;   // GET /api/scenarios/{name}
    this.run = null;   // last GET /api/run
    this.roads = null; // GET /api/scenarios/{name}/roads, loaded when first shown
  }

  async start() {
    for (const tab of document.querySelectorAll('.tab')) tab.onclick = () => this.showView(tab.dataset.view);
    try {
      await this.api.health();
      $('status').textContent = 'server ok';
      this.panel = new RunPanel((await this.api.methods()).methods);
    } catch (e) {
      $('status').textContent = 'server not reachable';
      $('status').classList.add('down');
      toast(e.message);
      return;
    }
    $('scenario').onchange = () => this.loadScenario($('scenario').value);
    $('run').onclick = () => this.runMethods();
    $('shown').onchange = () => this.showResult();
    $('search-go').onclick = () => this.search();
    $('search').onkeydown = (e) => { if (e.key === 'Enter') this.search(); };
    $('roads-show').onchange = () => this.toggleRoads();
    $('roads-reset').onclick = () => { this.panel.closed.clear(); this.panel.updateBadges(); this.toggleRoads(); };
    $('edit-on').onchange = () => this.toggleEditing();
    $('edit-save').onclick = () => this.editor.active ? this.editor.save() : toast('Turn editing on first.');
    this.map.map.on('click', (e) => { if (this.editor.active) this.editor.add(e.latlng); });
    await this.loadScenarioList('milton');
  }

  showView(name) {
    for (const tab of document.querySelectorAll('.tab')) tab.classList.toggle('active', tab.dataset.view === name);
    for (const v of document.querySelectorAll('.view')) v.classList.toggle('active', v.id === 'view-' + name);
    if (name === 'map') this.map.map.invalidateSize();
    if (name === 'experiments') this.experiments.open();
  }

  async loadScenarioList(select) {
    const list = (await this.api.scenarios()).scenarios;
    $('scenario').innerHTML = list.map((s) =>
      `<option value="${esc(s.name)}">${esc(s.title)}</option>`).join('');
    const pick = list.some((s) => s.name === select) ? select : list[0] && list[0].name;
    if (pick) { $('scenario').value = pick; await this.loadScenario(pick); }
  }

  async loadScenario(name) {
    try {
      this.scn = await this.api.scenario(name);
    } catch (e) { toast(e.message); return; }
    const s = this.scn;
    this.run = null;
    this.roads = null;
    this.editor.stop();
    $('edit-on').checked = false;
    $('roads-show').checked = false;
    this.map.hideRoads();
    this.dashboard.clear();
    $('shown').innerHTML = '';
    $('run-summary').innerHTML = '';
    $('scenario-info').textContent = `${s.sites.length} sites · ${s.depots.length} depots · ` +
      `${s.links.length} links · demand ${fmt(s.totals.demand)} · supply ${fmt(s.totals.supply)}` +
      (s.unreachableSites.length ? ` · ${s.unreachableSites.length} site(s) unreachable (dashed)` : '');
    $('problems').innerHTML = s.problems.slice(0, 30).map((p) => `<li>${esc(p)}</li>`).join('');
    $('roads-info').textContent = s.hasRoads ? `Road network; default deadline ${s.deadline} min.`
      : 'This scenario has no road network; links come from links.csv.';
    $('roads-show').disabled = !s.hasRoads;
    this.panel.load(s);
    this.map.drawScenario(s, { popup: (kind, item) => this.popup(kind, item) });
  }

  async runMethods() {
    let params;
    try { params = this.panel.params(); } catch (e) { toast(e.message); return; }
    $('run').disabled = true;
    try {
      this.run = await this.api.run(params);
    } catch (e) {
      toast(e.message);
      return;
    } finally { $('run').disabled = false; }
    const ids = this.run.results.map((r) => r.method);
    $('shown').innerHTML = ids.map((id) => `<option>${esc(id)}</option>`).join('');
    $('shown').value = ids.includes('A4') ? 'A4' : ids[0];
    this.showResult();
    const changes = [];
    if (params.supply) changes.push('supplies changed');
    if (params.closed) changes.push(this.panel.closed.size + ' road(s) closed');
    if (params.deadline) changes.push('deadline ' + params.deadline + ' min');
    this.dashboard.render(this.run, this.scn.title + (changes.length ? ' · ' + changes.join(', ') : ''));
  }

  shownResult() {
    return this.run && this.run.results.find((r) => r.method === $('shown').value);
  }

  showResult() {
    const r = this.shownResult();
    if (!r) { this.map.clearResult(this.scn); return; }
    this.map.showResult(r, this.scn, this.run.network.unreachableSites);
    const m = r.metrics;
    const n = this.run.network;
    $('run-summary').innerHTML = '<table>' + [
      ['Kits delivered', `${fmt(m.delivered)} of ${fmt(this.run.totals.demand)} needed`],
      ['Urgency-weighted', fmt(m.weighted, 1)], ['Gap to best', pct(m.gap)],
      ['Coverage', pct(m.coverage)], ['Min fill', pct(m.minFill)],
      ['Sites with nothing', fmt(m.sitesWithNothing)], ['Runtime', fmt(m.runtimeMs, 3) + ' ms'],
      ['Links', `${fmt(n.links)} (${esc(n.source)})`],
      ['Unreachable sites', fmt(n.unreachableSites.length)],
    ].map(([k, v]) => `<tr><td>${k}</td><td>${v}</td></tr>`).join('') + '</table>' +
      (m.valid ? '' : '<p class="problems">This allocation failed validation.</p>');
  }

  // Inspect popup: the scenario values, plus this run's numbers for the shown method
  popup(kind, item) {
    const r = this.shownResult();
    let rows = kind === 'site'
      ? [['Id', item.id], ['Demand', fmt(item.demand)], ['Urgency', fmt(item.urgency, 2)]]
      : [['Id', item.id], ['Supply', fmt(item.supply)]];
    if (kind === 'depot' && this.panel.supply.has(item.id)) rows.push(['What-if supply', fmt(this.panel.supply.get(item.id))]);
    if (r && kind === 'site') {
      const row = r.sites.find((x) => x.siteId === item.id);
      if (row) rows.push([`Received (${r.method})`, fmt(row.received)], ['Fill', pct(row.fill)]);
    }
    let extra = '';
    if (r && kind === 'depot') {
      const out = r.shipments.filter((sh) => sh.depotId === item.id);
      extra = out.length ? `<p class="muted">${r.method} ships to: ` + out.map((sh) => `site ${sh.siteId} (${fmt(sh.units)})`).join(', ') + '</p>'
        : `<p class="muted">${r.method} ships nothing from here.</p>`;
    }
    if (kind === 'site' && this.scn.unreachableSites.includes(item.id)) extra += '<p class="muted">No link reaches this site.</p>';
    return `<b>${esc(item.name)}</b><table>${rows.map(([k, v]) => `<tr><td>${k}</td><td>${v}</td></tr>`).join('')}</table>${extra}`;
  }

  search() {
    const id = Number($('search').value.trim());
    if (!Number.isInteger(id) || !this.scn) { toast('Type a numeric id.'); return; }
    if (!this.map.focus('site', id) && !this.map.focus('depot', id)) toast(`No site or depot with id ${id}.`);
  }

  async toggleRoads() {
    if (!$('roads-show').checked || !this.scn.hasRoads) { this.map.hideRoads(); return; }
    try {
      if (!this.roads) {
        $('roads-info').textContent = 'Loading roads…';
        this.roads = await this.api.roads(this.scn.name);
        $('roads-info').textContent = `${fmt(this.roads.count)} roads, ${fmt(this.roads.nodes)} nodes. ` +
          'Closed roads are red; press Run to see the effect.';
      }
      this.map.drawRoads(this.roads.roads, this.panel.closed, (key) => this.panel.toggleRoad(key));
    } catch (e) { toast(e.message); $('roads-show').checked = false; }
  }

  toggleEditing() {
    if ($('edit-on').checked) {
      this.editor.start(this.scn);
      this.map.hideRoads();
      toast('Editing: click the map to add, drag to move, click a marker to change it.', true);
    } else {
      this.editor.stop();
      this.loadScenario(this.scn.name);
    }
  }
}

window.addEventListener('DOMContentLoaded', () => {
  if (typeof L === 'undefined') {
    toast('Leaflet did not load (no internet?). The map needs unpkg.com.');
    return;
  }
  window.reliefRoute = new App();  // handy in the browser console
  window.reliefRoute.start();
});
