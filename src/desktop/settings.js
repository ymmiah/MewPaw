const q = new URLSearchParams(location.search);
const esc = (t) => String(t).replace(/[&<>"']/g, (c) => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const enc = encodeURIComponent;
function send(req) {
  if (window.cefQuery) cefQuery({request: req, onSuccess: () => {}, onFailure: () => {}});
  else console.log(req);
}
function showSettingsSection(name) {
  const n = name || 'appearance';
  document.body.dataset.setSection = n;
  document.querySelectorAll('[data-set-nav]').forEach((b) => b.setAttribute('aria-selected', b.dataset.setNav === n ? 'true' : 'false'));
}
window.showSettingsSection = showSettingsSection;
showSettingsSection(q.get('section') || 'appearance');
if (q.get('theme')) document.documentElement.dataset.theme = q.get('theme');

const _themeNames = {'obsidian-gold':'Obsidian Gold','brushed-titanium':'Brushed Titanium','porcelain-pearl':'Porcelain Pearl','emerald-vault':'Emerald Vault'};
const _a11yNames = ['WCAG AAA high contrast','Colour-blind filters + shape badges','Text-reflow zoom to 400%','Offline read-aloud, word highlight','Cursor magnifier + screen-reader landmarks','Offline live captions','Visual sound and alert cues','Mono audio + voice clarity','Keyboard-only link hinting','Enlarged easy-hit targets','Dwell-click + single-key shortcuts','Local hands-free voice commands','Switch-access auto-scanning','Guided reading ruler + line mask','Dyslexia + eye-fatigue font kit','Calm Web sensory mode','Active-field focus + timeout protection','Photosensitive flash guard','Strict zero-motion','Portable accessibility presets'];
const _ag = document.getElementById('a11yGrid');
if (_ag) _ag.innerHTML = _a11yNames.map((n, i) => '<div class="setRow"><span>' + (i + 1) + '. ' + n + '</span><button class="mp-toggle" role="switch" aria-checked="false" aria-label="' + n + '" data-a11y-toggle="' + i + '"></button></div>').join('');
const _shortcuts = [['New tab','Ctrl+T'],['Close tab','Ctrl+W'],['Reopen closed tab','Ctrl+Shift+T'],['Focus address bar','Ctrl+L / Alt+D'],['Reload','Ctrl+R / F5'],['Download Vault','Ctrl+J'],['Bookmark','Ctrl+D'],['Settings','Ctrl+,'],['Find in page','Ctrl+F'],['Toggle tab rail','Ctrl+B'],['Next / previous tab','Ctrl+Tab / Ctrl+Shift+Tab'],['Jump to tab','Ctrl+1..9'],['Back / forward','Alt+Left / Alt+Right'],['New private tab','Ctrl+Shift+N'],['History','Ctrl+H'],['Smart Listen','Alt+R'],['Command palette','Ctrl+K'],['Student Suite','Ctrl+Shift+K'],['Offline Page Vault','Ctrl+Shift+A'],['Capture & Redact','Ctrl+Shift+X'],['Print Studio','Ctrl+P'],['Developer Suite','Ctrl+Shift+I'],['Quit','Ctrl+Q']];
const _sg = document.getElementById('shortcutGrid');
if (_sg) _sg.innerHTML = _shortcuts.map((x) => `<span>${x[0]}</span><kbd>${x[1]}</kbd>`).join('');

let _searchState = null;
function searchToggleSuggest() { send('search-suggest|' + (_searchState && _searchState.suggestions ? '0' : '1')); }
function searchToggleMyweb() { send('search-myweb|' + (_searchState && _searchState.mywebFirst ? '0' : '1')); }
function searchCustomSave() { send('search-custom|' + enc(document.getElementById('searchCustomName').value) + '|' + enc(document.getElementById('searchCustomTemplate').value)); }
function renderSearch(s) {
  const sr = s.search; if (!sr) return; _searchState = sr;
  const box = document.getElementById('searchEngines'); if (!box) return;
  box.innerHTML = (sr.engines || []).map((e) => `<div class="entry${e.id === sr.engine ? ' sel' : ''}"><div><b>${esc(e.name)}${e.id === sr.engine ? ' · in use' : ''}${e.id === sr.privateEngine ? ' · private tabs' : ''}</b><small>${esc(e.method)} · index: ${esc(e.index)}</small><small>${esc(e.who)}</small></div><button data-send="search-set|${esc(e.id)}">${e.id === sr.engine ? 'Selected' : 'Use'}</button></div>`).join('');
  const sel = document.getElementById('searchPrivateSel');
  if (sel) { sel.innerHTML = (sr.engines || []).map((e) => `<option value="${esc(e.id)}">${esc(e.name)}</option>`).join(''); sel.value = sr.privateEngine || 'mojeek'; }
  const sb = document.getElementById('searchSuggestBtn'); if (sb) sb.textContent = sr.suggestions ? 'Web suggestions: ON — sends what you type (tap to turn off)' : 'Web suggestions: off — nothing sent while you type (tap to turn on)';
  const mb = document.getElementById('searchMywebBtn'); if (mb) mb.textContent = sr.mywebFirst ? 'My web first: on — bookmarks/history above web search' : 'My web first: off — web search entry first';
  const cn = document.getElementById('searchCustomName'); if (cn && document.activeElement !== cn) cn.value = sr.customName || '';
  const ct = document.getElementById('searchCustomTemplate'); if (ct && document.activeElement !== ct) ct.value = sr.customTemplate || '';
  const msg = document.getElementById('searchMsg'); if (msg) msg.textContent = sr.msg || '';
}
function vaultSend(a) { send(a + '|' + enc(document.getElementById('vaultPw').value)); document.getElementById('vaultPw').value = ''; }
function vaultMain() { vaultSend(window._vaultExists ? 'vault-unlock' : 'vault-create'); }
function vaultAdd() {
  const g = (id) => enc(document.getElementById(id).value);
  send('vault-add|' + [g('eType'), g('eTitle'), g('eSite'), g('eUser'), g('ePass')].join('|'));
  document.getElementById('ePass').value = '';
}
let _entries = [];
function renderVault() {
  const query = (document.getElementById('vaultSearch').value || '').toLowerCase();
  const list = _entries.filter((e) => !query || (e.title + ' ' + e.site + ' ' + e.username).toLowerCase().includes(query));
  document.getElementById('vaultEntries').innerHTML = list.length ? list.map((e) =>
    `<div class="entry"><div><b>${esc(e.title)}</b><small>${esc(e.site)} · ${esc(e.username)}</small></div>` +
    (e.type === 'passkey' ? '' : `<button data-send="vault-fill|${esc(enc(e.id))}">Fill</button><button data-send="pro-breach|${esc(enc(e.id))}">Breach check</button>`) +
    `<button class="del" data-send="vault-delete|${esc(enc(e.id))}">Delete</button></div>`).join('')
    : '<p>No entries yet.</p>';
}
function pinSet() { send('pin-set|' + enc(document.getElementById('pinCurrent').value) + '|' + enc(document.getElementById('pinNew').value)); document.getElementById('pinCurrent').value = ''; document.getElementById('pinNew').value = ''; }
function pinRemove() { send('pin-remove|' + enc(document.getElementById('pinCurrent').value)); document.getElementById('pinCurrent').value = ''; }
function backupEnc() { send('backup-export|encrypted|' + enc(document.getElementById('backupPass').value)); document.getElementById('backupPass').value = ''; }
function extInstall() { const v = document.getElementById('extPath').value.trim(); if (v) send('ext-install|' + enc(v)); }
function renderExtensions(s) {
  const pend = document.getElementById('extPending'), list = document.getElementById('extList');
  if (!pend || !list) return;
  document.getElementById('extMsg').textContent = s.extMsg || '';
  if (s.extPending) {
    const m = s.extPending; pend.style.display = 'block';
    pend.innerHTML = `<b>Install ${esc(m.name)} v${esc(m.version)} (Manifest V${m.mv})?</b>` +
      ((m.permissions || []).map((p) => `<p>${esc(p.plain)}${p.danger ? ' <b>(sensitive)</b>' : ''}</p>`).join('') || '<p>Nothing beyond its own storage.</p>') +
      `<div class="row"><button class="act primary" data-send="ext-confirm">Install</button><button class="act" data-send="ext-cancel">Cancel</button></div>`;
  } else pend.style.display = 'none';
  list.innerHTML = (s.extensions || []).map((e) => `<div class="entry"><div><b>${esc(e.name)} <small>v${esc(e.version)} · MV${e.mv}${e.enabled ? '' : ' · disabled'}</small></b><small>${esc(e.description || '')}</small></div></div><div class="row">` +
    (e.hasPopup ? `<button class="act" data-send="ext-popup|${esc(e.id)}">Toolbar popup</button>` : '') +
    (e.hasOptions ? `<button class="act" data-send="ext-options|${esc(e.id)}">Options</button>` : '') +
    `<button class="act" data-send="ext-toggle|${esc(e.id)}">${e.enabled ? 'Disable' : 'Enable'}</button>` +
    `<button class="act" data-send="ext-remove|${esc(e.id)}">Remove</button></div>`).join('')
    || '<p>No extensions installed yet.</p>';
}
function contAdd() { const n = document.getElementById('contName').value.trim(); if (!n) return; send('cont-add|' + enc(n) + '|' + document.getElementById('contColor').value + '|' + document.getElementById('contIcon').value); document.getElementById('contName').value = ''; }
function renderContainers(s) {
  const el = document.getElementById('containerList'); if (!el) return;
  el.innerHTML = (s.containers || []).map((c) =>
    `<div class="contRow"><div><b>${esc(c.name)}</b>${s.activeContainer === c.id ? ' · current' : ''}<small>${c.tabs} tab(s)</small></div>` +
    `<div class="acts"><button data-send="cont-newtab|${esc(c.id)}">New tab</button>` +
    `<button data-send="cont-open|${esc(c.id)}">Open this site here</button>` +
    `<button data-send="cont-assign|${esc(c.id)}">Always open this site here</button>` +
    `<button data-send="shred-container|${esc(c.id)}">Shred</button></div>` +
    `<div class="acts"><input id="proxy-${esc(c.id)}" placeholder="Proxy socks5://host:port (blank = none)" value="${esc(c.proxy || '')}" style="flex:2;min-width:0"><button data-proxy-save="${esc(c.id)}">Save proxy</button></div>` +
    `<div class="acts"><input id="lock-${esc(c.id)}" type="password" inputmode="numeric" placeholder="${c.hasLock ? (c.locked ? 'PIN to unlock' : 'PIN set') : 'Set container PIN'}" style="flex:2;min-width:0">` +
    (c.hasLock && c.locked ? `<button data-lock-unlock="${esc(c.id)}">Unlock</button>` : c.hasLock ? `<button data-send="pro-lock-now|${esc(c.id)}">Lock now</button><button data-lock-set="${esc(c.id)}">Change PIN</button>` : `<button data-lock-set="${esc(c.id)}">Set PIN</button>`) +
    `</div></div>`).join('');
  const cm = document.getElementById('contMsg'); if (cm) cm.textContent = s.contMsg || '';
  const sc = document.getElementById('shredConfirm');
  if (sc) { sc.classList.toggle('on', !!s.shredPending); if (s.shredPending) document.getElementById('shredText').textContent = s.contMsg || ''; }
}
function dlSettings() {
  const g = (id) => enc((document.getElementById(id) || {}).value || '-1');
  send('dl-settings|' + [enc((document.getElementById('dlSpeed') || {}).value || '0'), g('dlFrom'), g('dlTo'),
    document.getElementById('dlWifiOnly').checked ? '1' : '0',
    enc((document.getElementById('dlParallel') || {}).value || '2')].join('|'));
}
function applyTabLayout(v) {
  const mode = (v === 'vertical' || v === 'hybrid') ? v : 'horizontal';
  document.querySelectorAll('[data-layout-pick]').forEach((b) => b.setAttribute('aria-selected', b.dataset.layoutPick === mode ? 'true' : 'false'));
  try { localStorage.setItem('mp-tab-layout', mode); } catch (e) {}
  send('tab-layout|' + mode);
}

window.mewpawState = (s) => {
  const theme = _themeNames[s.theme] ? s.theme : 'obsidian-gold';
  document.documentElement.dataset.theme = theme;
  if (s.settingsSection) showSettingsSection(s.settingsSection);
  if (s.locale && window.applyLocale && window._mpLocaleApplied !== s.locale) {
    window._mpLocaleApplied = s.locale;
    window.applyLocale(s.locale);
  }
  const tr = document.getElementById('trackingToggle'); if (tr) tr.setAttribute('aria-checked', s.tracking ? 'true' : 'false');
  const so = document.getElementById('soundsToggle'); if (so) so.setAttribute('aria-checked', s.muted ? 'false' : 'true');
  document.querySelectorAll('[data-doh-pick]').forEach((b) => b.setAttribute('aria-selected', b.dataset.dohPick === (s.dohProvider || 'cloudflare') ? 'true' : 'false'));
  const dc = document.getElementById('dohCustom'); if (dc && document.activeElement !== dc) dc.value = s.dohCustom || '';
  const dst = document.getElementById('dohStrictToggle'); if (dst) dst.setAttribute('aria-checked', (s.dohMode === 'strict' || s.dohMode === 'secure') ? 'true' : 'false');
  const ds = document.getElementById('dohStatus'); if (ds) ds.textContent = (s.dohProvider === 'system' || s.doh === false) ? 'Encrypted DNS is off (system resolver). Restart MewPaw after changing this.' : 'Encrypted DNS: ' + (s.dohProvider || 'cloudflare') + ' (' + ((s.dohMode === 'strict' || s.dohMode === 'secure') ? 'strict DNS-over-HTTPS, no plaintext fallback' : 'automatic DNS-over-HTTPS') + '). Restart MewPaw after changing this.';
  const jb = document.getElementById('jitlessBtn'); if (jb) jb.textContent = s.jitless ? 'On (restart to apply)' : 'Off';
  const js = document.getElementById('jitlessStatus'); if (js) js.textContent = s.jitless ? 'JIT-restricted mode is on for the next restart. CEF applies --jitless to the whole browser process, including Emerald Vault and Disposable Sandbox tabs.' : 'JIT-restricted mode applies --jitless to the whole browser process on restart. CEF has no per-tab JIT switch, so Emerald Vault and Disposable Sandbox tabs inherit this process setting.';
  const psl = document.getElementById('permSavedList'); if (psl) {
    const rows = s.permSaved || [];
    psl.innerHTML = rows.length ? rows.map((r) => `<div class="siteRow"><span>${esc(r.origin)} · ${esc(r.kind)} · ${esc(r.container)}</span><b>${esc(r.decision)}</b><button class="mp-btn" data-perm-forget="${esc(r.container)}|${encodeURIComponent(r.origin)}">Forget</button></div>`).join('') : '<p style="color:var(--mp-text-muted);font-size:12.5px">No remembered site permissions yet.</p>';
  }
  const sb2 = document.getElementById('sandboxStatus2'); if (sb2 && s.sandbox) sb2.textContent = s.sandbox;
  const scc = document.getElementById('siteClearConfirm'); if (scc) { scc.classList.toggle('on', s.shredPending === 'site'); const tx = document.getElementById('siteClearText'); if (tx && s.contMsg && s.shredPending === 'site') tx.textContent = s.contMsg; }
  const pjs = document.getElementById('permJsBtn'); if (pjs) pjs.textContent = s.fpJsOff ? 'JavaScript back on for this site' : 'JavaScript off for this site';
  const pps = document.getElementById('permPasskeyStatus'); if (pps && s.passkeyStatus) pps.textContent = s.passkeyStatus;
  const fp = document.getElementById('fpStatus'); if (fp) fp.textContent = 'Level for this site: ' + (s.fpLevel || 'standard') + ' · everywhere: ' + (s.fpGlobal || 'standard') + (s.fpJsOff ? ' · JavaScript OFF' : '');
  const fm = document.getElementById('fpMsg'); if (fm) fm.textContent = s.fpMsg || '';
  const fj = document.getElementById('fpJsBtn'); if (fj) fj.textContent = s.fpJsOff ? 'JavaScript back on for this site' : 'JavaScript off for this site';
  const pf = s.perf || {};
  const ps = document.getElementById('perfSummary');
  if (ps) ps.textContent = 'MewPaw Performance: ' + (pf.processes || 0) + ' active processes · ~' + (pf.ramMb || 0) + ' MB RAM (estimate) · ' + (pf.sleeping || 0) + ' sleeping tabs saving ~' + (pf.savedMb || 0) + ' MB · Lite ' + (pf.lite ? 'on for this site' : 'off') + ' · ' + (pf.liteBlocked || 0) + ' heavy requests blocked';
  const lg = document.getElementById('liteGlobalBtn'); if (lg) lg.textContent = 'Lite Mode: ' + (['Auto (slow/metered)', 'On', 'Off'][pf.liteMode || 0]);
  const mb = document.getElementById('meteredBtn'); if (mb) mb.textContent = 'Metered: ' + (pf.metered ? 'on' : 'off');
  const pm = document.getElementById('perfMsg'); if (pm) pm.textContent = pf.msg || '';
  window._vaultExists = s.vaultExists;
  const vmb = document.getElementById('vaultMainBtn'); if (vmb) vmb.textContent = s.vaultExists ? 'Unlock vault' : 'Create vault';
  const vl = document.getElementById('vaultLocked'); if (vl) vl.style.display = s.vaultUnlocked ? 'none' : 'block';
  const vo = document.getElementById('vaultOpen'); if (vo) vo.style.display = s.vaultUnlocked ? 'block' : 'none';
  const vs = document.getElementById('vaultStatus'); if (vs) vs.textContent = s.vaultUnlocked ? 'Vault unlocked. Fill needs your tap per entry.' : (s.vaultExists ? 'Vault locked.' : 'No vault yet — choose a strong password. Forgotten password = vault cannot be opened.');
  const vm = document.getElementById('vaultMsg'); if (vm) vm.textContent = s.vaultMsg || '';
  if (s.generated && document.getElementById('ePass')) document.getElementById('ePass').value = s.generated;
  _entries = s.vaultEntries || []; if (s.vaultUnlocked) renderVault();
  const pin = document.getElementById('pinStatus'); if (pin) pin.textContent = 'Uninstall PIN: ' + (s.pinSet ? 'ON — uninstall will ask for it' : 'off (default)');
  const pinm = document.getElementById('pinMsg'); if (pinm) pinm.textContent = s.pinMsg || '';
  renderSearch(s); renderContainers(s); renderExtensions(s);
  if (s.a11y) {
    document.querySelectorAll('[data-a11y-toggle]').forEach((b) => b.setAttribute('aria-checked', ((s.a11y.on >> (+b.dataset.a11yToggle)) & 1) ? 'true' : 'false'));
    document.querySelectorAll('[data-a11y-zoom]').forEach((b) => b.setAttribute('aria-selected', String(+b.dataset.a11yZoom === s.a11y.zoom)));
    document.querySelectorAll('[data-a11y-filter]').forEach((b) => b.setAttribute('aria-selected', String(+b.dataset.a11yFilter === s.a11y.filter)));
    const am = document.getElementById('a11yMsg'); if (am && s.a11y.msg) am.textContent = s.a11y.msg;
  }
  if (s.pro) {
    const pm2 = document.getElementById('proMsg2'); if (pm2) pm2.textContent = s.pro.msg || '';
    const rt = document.getElementById('rejectToggle'); if (rt) rt.setAttribute('aria-checked', s.pro.rejectAll ? 'true' : 'false');
    document.querySelectorAll('[data-perm-min]').forEach((b) => b.setAttribute('aria-selected', String(+b.dataset.permMin === s.pro.permMinutes)));
    window._cleanUrl = s.pro.cleanUrl || '';
  }
};

document.addEventListener('click', (e) => {
  const el = e.target.closest('[data-call],[data-send],[data-set-nav],[data-doh-pick],[data-doh-mode],#dohStrictToggle,[data-theme-pick],[data-layout-pick],[data-perm-forget],[data-perm-min],[data-proxy-save],[data-lock-set],[data-lock-unlock],[data-a11y-toggle],[data-a11y-preset],[data-a11y-zoom],[data-a11y-filter]');
  if (!el) return;
  if (el.dataset.setNav) { showSettingsSection(el.dataset.setNav); send('settings-open|' + el.dataset.setNav); return; }
  if (el.dataset.dohPick) { send('dns-doh|' + el.dataset.dohPick); return; }
  if (el.dataset.dohMode || el.id === 'dohStrictToggle') { const on = el.getAttribute('aria-checked') !== 'true'; send('dns-doh-mode|' + (on ? 'strict' : 'automatic')); return; }
  if (el.dataset.themePick) { send('theme|' + el.dataset.themePick); return; }
  if (el.dataset.layoutPick) { applyTabLayout(el.dataset.layoutPick); return; }
  if (el.dataset.permForget) { send('perm-forget|' + el.dataset.permForget); return; }
  if (el.dataset.permMin !== undefined) { send('pro-perm-minutes|' + el.dataset.permMin); return; }
  if (el.dataset.proxySave) { const i = document.getElementById('proxy-' + el.dataset.proxySave); send('pro-proxy|' + enc(el.dataset.proxySave) + '|' + enc(i ? i.value.trim() : '')); return; }
  if (el.dataset.lockSet) { const i = document.getElementById('lock-' + el.dataset.lockSet); send('pro-lock-set|' + enc(el.dataset.lockSet) + '|' + enc(i ? i.value : '')); if (i) i.value = ''; return; }
  if (el.dataset.lockUnlock) { const i = document.getElementById('lock-' + el.dataset.lockUnlock); send('pro-lock-unlock|' + enc(el.dataset.lockUnlock) + '|' + enc(i ? i.value : '')); if (i) i.value = ''; return; }
  if (el.dataset.a11yToggle !== undefined) { send('a11y-toggle|' + el.dataset.a11yToggle); return; }
  if (el.dataset.a11yPreset) { send('a11y-preset|' + el.dataset.a11yPreset); return; }
  if (el.dataset.a11yZoom) { send('a11y-zoom|' + el.dataset.a11yZoom); return; }
  if (el.dataset.a11yFilter) { send('a11y-filter|' + el.dataset.a11yFilter); return; }
  if (el.dataset.call !== undefined) {
    const f = {vaultSend, vaultMain, vaultAdd, searchToggleSuggest, searchToggleMyweb, searchCustomSave, pinSet, pinRemove, backupEnc, extInstall, contAdd}[el.dataset.call];
    if (f) f(el.dataset.arg); return;
  }
  if (el.dataset.send !== undefined) { send(el.dataset.send); return; }
});
document.getElementById('dohCustomSave')?.addEventListener('click', () => send('dns-custom|' + encodeURIComponent(document.getElementById('dohCustom').value.trim())));
document.getElementById('dlSettingsBtn')?.addEventListener('click', dlSettings);
document.getElementById('vaultSearch')?.addEventListener('input', () => renderVault());
document.getElementById('searchPrivateSel')?.addEventListener('change', (e) => send('search-private|' + e.target.value));
document.getElementById('localePick')?.addEventListener('change', (e) => {
  const code = e.target.value;
  if (window.applyLocale) window.applyLocale(code);
  send('locale-set|' + code);
});
document.getElementById('copyCleanUrl2')?.addEventListener('click', () => {
  send('pro-clean-url');
  setTimeout(() => {
    const u = window._cleanUrl || '';
    const clean = u.replace(/([?&])(utm_[^=&]*|fbclid|gclid|dclid|msclkid|mc_cid|mc_eid|igshid)=[^&]*&?/g, '$1').replace(/[?&]$/, '');
    if (navigator.clipboard && clean) navigator.clipboard.writeText(clean).catch(() => {});
  }, 350);
});
document.getElementById('copyPreset')?.addEventListener('click', () => send('a11y-preset-copy'));

try {
  const stored = localStorage.getItem('mp-locale') || 'en';
  if (window.applyLocale) window.applyLocale(stored);
} catch (e) { if (window.applyLocale) window.applyLocale('en'); }
try { applyTabLayout(localStorage.getItem('mp-tab-layout') || 'horizontal'); } catch (e) { applyTabLayout('horizontal'); }
send('ready|settings');
