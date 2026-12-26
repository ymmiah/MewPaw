// PAW-16: dynamic bundled locales/*.json loader with English fallback.
(function (root) {
  const FALLBACK = 'en';
  const cache = Object.create(null);
  let current = {code: FALLBACK, dir: 'ltr', strings: {}};

  function safeCode(code) {
    const c = String(code || '').toLowerCase();
    return /^[a-z]{2,8}$/.test(c) ? c : FALLBACK;
  }

  function flatten(raw) {
    const out = {dir: 'ltr', name: '', strings: {}};
    if (!raw || typeof raw !== 'object') return out;
    if (raw._meta && typeof raw._meta === 'object') {
      if (raw._meta.dir === 'rtl' || raw._meta.dir === 'ltr') out.dir = raw._meta.dir;
      if (raw._meta.name) out.name = String(raw._meta.name);
    }
    Object.keys(raw).forEach((k) => {
      if (k === '_meta') return;
      if (typeof raw[k] === 'string') out.strings[k] = raw[k];
    });
    return out;
  }

  function sendNative(req) {
    return new Promise((resolve) => {
      if (!root.cefQuery) { resolve(''); return; }
      root.cefQuery({
        request: req,
        onSuccess: (v) => resolve(v || ''),
        onFailure: () => resolve('')
      });
    });
  }

  async function fetchLocale(code) {
    const c = safeCode(code);
    if (cache[c]) return cache[c];
    let raw = null;
    try {
      const res = await fetch('locales/' + c + '.json', {cache: 'no-store'});
      if (res && res.ok) raw = await res.json();
    } catch (e) {}
    if (!raw) {
      const payload = await sendNative('locale-get|' + c);
      if (payload) {
        try { raw = JSON.parse(payload); } catch (e) { raw = null; }
      }
    }
    const loc = flatten(raw);
    cache[c] = loc;
    return loc;
  }

  function lookup(strings, key, fallbackStrings) {
    if (strings && strings[key]) return strings[key];
    if (fallbackStrings && fallbackStrings[key]) return fallbackStrings[key];
    return '';
  }

  function applyToDom(loc, en) {
    const strings = loc.strings || {};
    const fallback = (en && en.strings) || {};
    document.documentElement.lang = loc.code || FALLBACK;
    document.documentElement.dir = loc.dir || 'ltr';
    document.querySelectorAll('[data-i18n]').forEach((el) => {
      const v = lookup(strings, el.getAttribute('data-i18n'), fallback);
      if (v) el.textContent = v;
    });
    document.querySelectorAll('[data-i18n-placeholder],[data-i18n-ph]').forEach((el) => {
      const key = el.getAttribute('data-i18n-placeholder') || el.getAttribute('data-i18n-ph');
      const v = lookup(strings, key, fallback);
      if (v) el.placeholder = v;
    });
    document.querySelectorAll('[data-i18n-title]').forEach((el) => {
      const v = lookup(strings, el.getAttribute('data-i18n-title'), fallback);
      if (v) el.title = v;
    });
    document.querySelectorAll('[data-i18n-aria-label]').forEach((el) => {
      const v = lookup(strings, el.getAttribute('data-i18n-aria-label'), fallback);
      if (v) el.setAttribute('aria-label', v);
    });
  }

  async function applyLocale(code) {
    const c = safeCode(code);
    const en = await fetchLocale(FALLBACK);
    const loc = c === FALLBACK ? en : await fetchLocale(c);
    current = {
      code: c,
      dir: loc.dir || en.dir || 'ltr',
      strings: Object.assign({}, en.strings, loc.strings)
    };
    applyToDom(current, en);
    const sel = document.getElementById('localePick');
    if (sel) sel.value = c;
    try { localStorage.setItem('mp-locale', c); } catch (e) {}
    return current;
  }

  function t(key) {
    return lookup(current.strings, key, cache[FALLBACK] && cache[FALLBACK].strings) || key;
  }

  root.mewpawI18n = {applyLocale, t, fetchLocale, safeCode, current: () => current};
  root.applyLocale = applyLocale;
})(window);
