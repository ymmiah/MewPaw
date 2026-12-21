// PAW-16 dynamic i18n: locale strings are loaded at runtime from the
// bundled locales/*.json assets. In the app the native side reads the
// exact allowlisted file and returns it over the isolated IPC bridge
// (cefQuery / CefProcessMessage); in a plain browser harness the same
// JSON is fetched relative to this page. English is the safe fallback
// for a missing locale or a missing key. No strings are hard-coded here.
(function () {
  'use strict';
  var cache = {};
  var current = { code: 'en', dir: 'ltr', strings: {} };
  var english = null;

  function parse(text) {
    var data = JSON.parse(text);
    var meta = data._meta || {};
    var strings = {};
    Object.keys(data).forEach(function (k) {
      if (k !== '_meta' && typeof data[k] === 'string') strings[k] = data[k];
    });
    return { code: meta.code || 'en', dir: meta.dir === 'rtl' ? 'rtl' : 'ltr',
             name: meta.name || '', strings: strings };
  }

  function viaNative(code) {
    return new Promise(function (resolve, reject) {
      if (!window.cefQuery) { reject(new Error('no native bridge')); return; }
      window.cefQuery({
        request: 'locale-load|' + code,
        onSuccess: function (text) {
          try { resolve(parse(text)); } catch (e) { reject(e); }
        },
        onFailure: function () { reject(new Error('locale load refused')); }
      });
    });
  }

  function viaFetch(code) {
    return fetch('locales/' + code + '.json').then(function (r) {
      if (!r.ok) throw new Error('locale fetch ' + r.status);
      return r.text();
    }).then(parse);
  }

  function load(code) {
    if (cache[code]) return Promise.resolve(cache[code]);
    return viaNative(code).catch(function () { return viaFetch(code); })
      .then(function (loc) { cache[code] = loc; return loc; });
  }

  function t(key, fallback) {
    if (current.strings[key]) return current.strings[key];
    if (english && english.strings[key]) return english.strings[key];
    return fallback || key;
  }

  function applyTo(root) {
    root = root || document;
    root.querySelectorAll('[data-i18n]').forEach(function (el) {
      el.textContent = t(el.getAttribute('data-i18n'), el.textContent);
    });
    root.querySelectorAll('[data-i18n-placeholder]').forEach(function (el) {
      el.placeholder = t(el.getAttribute('data-i18n-placeholder'), el.placeholder);
    });
    // Back-compat spelling used by the first i18n foundation.
    root.querySelectorAll('[data-i18n-ph]').forEach(function (el) {
      el.placeholder = t(el.getAttribute('data-i18n-ph'), el.placeholder);
    });
    root.querySelectorAll('[data-i18n-title]').forEach(function (el) {
      el.title = t(el.getAttribute('data-i18n-title'), el.title);
    });
    root.querySelectorAll('[data-i18n-aria-label]').forEach(function (el) {
      el.setAttribute('aria-label',
        t(el.getAttribute('data-i18n-aria-label'),
          el.getAttribute('aria-label') || ''));
    });
  }

  function apply(code) {
    if (!/^[a-z]{2}$/.test(code || '')) code = 'en';
    return load('en').catch(function () { return null; }).then(function (en) {
      english = en;
      return load(code).catch(function () { return en; });
    }).then(function (loc) {
      if (!loc) return current;
      current = loc;
      document.documentElement.lang = loc.code;
      document.documentElement.dir = loc.dir;
      applyTo(document);
      document.querySelectorAll('#localePick').forEach(function (sel) {
        sel.value = loc.code;
      });
      try { localStorage.setItem('mp-locale', loc.code); } catch (e) {}
      document.dispatchEvent(new CustomEvent('mewpaw-locale',
        { detail: { code: loc.code, dir: loc.dir } }));
      return loc;
    });
  }

  window.MewPawI18n = { load: load, apply: apply, applyTo: applyTo, t: t,
                        current: function () { return current; } };
})();
