// PAW-16 full-tab settings (mewpaw://settings). State arrives from the
// native side via window.mewpawState (same broadcast as the shell);
// changes go back over the isolated cefQuery IPC bridge only.
(function () {
  'use strict';
  var state = {};
  var section = new URLSearchParams(location.search).get('section') || 'appearance';
  function send(req) {
    if (window.cefQuery) cefQuery({ request: req, onSuccess: function () {}, onFailure: function () {} });
    else console.log(req);
  }
  function $(id) { return document.getElementById(id); }
  function esc(t) { return String(t == null ? '' : t).replace(/[&<>"']/g, function (c) {
    return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]; }); }
  function toast(msg) { $('toast').textContent = msg || ''; }

  function show(name) {
    section = name;
    document.querySelectorAll('[data-nav]').forEach(function (b) {
      b.classList.toggle('on', b.getAttribute('data-nav') === name);
    });
    document.querySelectorAll('[data-section]').forEach(function (s) {
      s.hidden = s.getAttribute('data-section') !== name;
    });
  }
  document.querySelectorAll('[data-nav]').forEach(function (b) {
    b.addEventListener('click', function () { show(b.getAttribute('data-nav')); });
  });
  show(section);

  function seg(id, attr, value) {
    document.querySelectorAll('#' + id + ' button').forEach(function (b) {
      b.setAttribute('aria-selected', b.getAttribute(attr) === value ? 'true' : 'false');
    });
  }
  function toggle(id, on) { $(id).setAttribute('aria-checked', on ? 'true' : 'false'); }

  document.querySelectorAll('[data-theme-pick]').forEach(function (b) {
    b.addEventListener('click', function () { send('theme|' + b.getAttribute('data-theme-pick')); });
  });
  $('localePick').addEventListener('change', function (e) {
    send('locale-set|' + e.target.value);
    window.MewPawI18n.apply(e.target.value);
  });
  $('muteToggle').addEventListener('click', function () { send('mute'); });
  $('trackingToggle').addEventListener('click', function () { send('toggle-tracking'); });
  document.querySelectorAll('[data-fp]').forEach(function (b) {
    b.addEventListener('click', function () { send('fp-global|' + b.getAttribute('data-fp')); });
  });
  $('rejectToggle').addEventListener('click', function () { send('pro-reject-toggle'); });
  $('searchSel').addEventListener('change', function (e) { send('search-set|' + e.target.value); });
  $('searchPrivateSel').addEventListener('change', function (e) { send('search-private|' + e.target.value); });
  $('suggestToggle').addEventListener('click', function () {
    send('search-suggest|' + (state.search && state.search.suggestions ? '0' : '1'));
  });
  $('clearBtn').addEventListener('click', function () { $('clearConfirm').hidden = false; });
  $('clearNo').addEventListener('click', function () { $('clearConfirm').hidden = true; });
  $('clearYes').addEventListener('click', function () {
    $('clearConfirm').hidden = true; send('clear-site-data');
  });
  $('dlSave').addEventListener('click', function () {
    send('dl-settings|' + ($('dlSpeed').value || '0') + '|-1|-1|' +
         ($('wifiToggle').getAttribute('aria-checked') === 'true' ? '1' : '0') +
         '|' + ($('dlParallel').value || '2'));
  });
  $('wifiToggle').addEventListener('click', function () {
    toggle('wifiToggle', $('wifiToggle').getAttribute('aria-checked') !== 'true');
  });
  document.querySelectorAll('[data-perm-min]').forEach(function (b) {
    b.addEventListener('click', function () { send('pro-perm-minutes|' + b.getAttribute('data-perm-min')); });
  });
  document.querySelectorAll('[data-doh-pick]').forEach(function (b) {
    b.addEventListener('click', function () { send('dns-doh|' + b.getAttribute('data-doh-pick')); });
  });
  $('dohStrictToggle').addEventListener('click', function () {
    send('dns-doh-mode|' + (state.dohMode === 'strict' ? 'automatic' : 'strict'));
  });
  $('dohCustomSave').addEventListener('click', function () {
    send('dns-custom|' + encodeURIComponent($('dohCustom').value));
  });
  $('jitToggle').addEventListener('click', function () { send('jitless-toggle'); });
  document.querySelectorAll('[data-send]').forEach(function (b) {
    b.addEventListener('click', function () { send(b.getAttribute('data-send')); });
  });

  var shortcuts = [['New tab', 'Ctrl+T'], ['New private tab', 'Ctrl+Shift+N'],
    ['New sandbox tab', 'Ctrl+Shift+S'], ['History and bookmarks', 'Ctrl+H'],
    ['Download Vault', 'Ctrl+J'], ['Settings', 'Ctrl+,'],
    ['Command palette', 'Ctrl+K'], ['Student Suite', 'Ctrl+Shift+K'],
    ['Smart Listen', 'Alt+R'], ['Developer Suite', 'Ctrl+Shift+I'],
    ['Print Studio', 'Ctrl+P'], ['Quit MewPaw', 'Ctrl+Q']];
  function renderShortcuts() {
    $('shortcutGrid').innerHTML = shortcuts.map(function (s) {
      return '<div><span>' + esc(window.MewPawI18n.t(
        'palette.' + s[0].toLowerCase().replace(/[^a-z]+(.)/g, function (_, c) { return c.toUpperCase(); }),
        s[0])) + '</span><kbd>' + esc(s[1]) + '</kbd></div>';
    }).join('');
  }
  document.addEventListener('mewpaw-locale', renderShortcuts);
  renderShortcuts();

  window.mewpawState = function (s) {
    state = s || {};
    if (s.theme) {
      document.documentElement.setAttribute('data-theme', s.theme);
      seg('themeSeg', 'data-theme-pick', s.theme);
    }
    if (s.locale && window.MewPawI18n.current().code !== s.locale) {
      window.MewPawI18n.apply(s.locale);
    }
    toggle('muteToggle', !!s.muted);
    toggle('trackingToggle', s.tracking !== false);
    seg('fpSeg', 'data-fp', s.fpGlobal || 'standard');
    toggle('rejectToggle', !!(s.pro && s.pro.rejectAll));
    seg('permSeg', 'data-perm-min', String(s.pro ? s.pro.permMinutes : 15));
    seg('dohSeg', 'data-doh-pick', s.dohProvider || 'cloudflare');
    toggle('dohStrictToggle', s.dohMode === 'strict');
    if (document.activeElement !== $('dohCustom')) $('dohCustom').value = s.dohCustom || '';
    $('dohStatus').textContent = 'Encrypted DNS: ' + (s.dohProvider || 'cloudflare') +
      ' (' + (s.dohMode || 'automatic') + ' DNS-over-HTTPS). ' +
      window.MewPawI18n.t('settings.restart', 'Restart MewPaw to apply.');
    toggle('jitToggle', !!s.jitless);
    if (document.activeElement !== $('dlSpeed')) $('dlSpeed').value = s.dlSpeedKbps || 0;
    if (document.activeElement !== $('dlParallel')) $('dlParallel').value = s.dlMaxParallel || 2;
    toggle('wifiToggle', !!s.dlWifiOnly);
    if (s.search) {
      var opts = (s.search.engines || []).map(function (e) {
        return '<option value="' + esc(e.id) + '">' + esc(e.name) + '</option>';
      }).join('');
      if (opts) { $('searchSel').innerHTML = opts; $('searchPrivateSel').innerHTML = opts; }
      $('searchSel').value = s.search.engine || '';
      $('searchPrivateSel').value = s.search.privateEngine || '';
      toggle('suggestToggle', !!s.search.suggestions);
    }
    if (s.settingsSection && s.settingsSection !== section &&
        document.querySelector('[data-section="' + s.settingsSection + '"]')) {
      show(s.settingsSection);
    }
    if (s.extensions) {
      $('extList').innerHTML = s.extensions.length ? s.extensions.map(function (e) {
        return '<div class="entry"><b>' + esc(e.name) + '</b><small>' +
          esc(e.version || '') + ' ' + esc(e.id || '') + '</small></div>';
      }).join('') : '<p class="note">—</p>';
    }
    if (s.containers) {
      $('contList').innerHTML = s.containers.length ? s.containers.map(function (c) {
        return '<div class="entry"><b>' + esc(c.name) + '</b><small>' +
          esc(c.id || '') + '</small></div>';
      }).join('') : '<p class="note">—</p>';
    }
    if (s.toast) toast(s.toast);
  };

  // Demo harness (?demo=1) for screenshots without CEF.
  if (new URLSearchParams(location.search).get('demo')) {
    var th = new URLSearchParams(location.search).get('theme');
    window.mewpawState({ theme: th || 'obsidian-gold', locale: 'en', muted: false,
      tracking: true, fpGlobal: 'strong', pro: { rejectAll: true, permMinutes: 15 },
      dohProvider: 'quad9', dohMode: 'strict', dohCustom: '', jitless: false,
      dlSpeedKbps: 0, dlMaxParallel: 2, dlWifiOnly: false,
      search: { engine: 'mojeek', privateEngine: 'mojeek', suggestions: false,
        engines: [{ id: 'mojeek', name: 'Mojeek' }, { id: 'duckduckgo', name: 'DuckDuckGo' }] },
      extensions: [], containers: [{ name: 'Personal', id: 'personal' }] });
  }
  window.MewPawI18n.apply(new URLSearchParams(location.search).get('lang') || 'en');
  send('settings-state');
})();
