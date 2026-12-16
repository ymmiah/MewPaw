/* PawShield settings store (MVP scaffolding).
   Global level + per-site toggles for the brief panel. Pure logic;
   persistence (encrypted profile store) is a later layer — this module
   only serialises to/from a plain object. */
(function (root, factory) {
  const api = factory();
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  root.MewPawSettings = api;
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';
  const LEVELS = ['standard', 'strong', 'maximum'];
  const TOGGLES = ['tracking', 'ads', 'fingerprinting', 'cookies', 'scripts'];

  function normaliseHost(input) {
    let s = String(input || '').trim().toLowerCase();
    s = s.replace(/^[a-z][a-z0-9+.-]*:\/\//, '').split(/[/?#]/)[0];
    s = s.split('@').pop().split(':')[0].replace(/\.$/, '').replace(/^www\./, '');
    return s;
  }
  function cleanToggles(patch) {
    const out = {};
    if (!patch || typeof patch !== 'object') return out;
    for (const key of TOGGLES) if (typeof patch[key] === 'boolean') out[key] = patch[key];
    return out;
  }

  function createStore(saved) {
    let level = 'standard';
    let defaults = { tracking: true, ads: true, fingerprinting: true, cookies: true, scripts: true };
    let sites = {}; // host -> { level?, toggles? }
    if (saved && typeof saved === 'object') {
      if (LEVELS.includes(saved.level)) level = saved.level;
      defaults = { ...defaults, ...cleanToggles(saved.defaults) };
      if (saved.sites && typeof saved.sites === 'object') {
        for (const [host, entry] of Object.entries(saved.sites)) {
          if (!entry || typeof entry !== 'object') continue;
          const clean = {};
          if (LEVELS.includes(entry.level)) clean.level = entry.level;
          const t = cleanToggles(entry.toggles);
          if (Object.keys(t).length) clean.toggles = t;
          if (Object.keys(clean).length) sites[normaliseHost(host)] = clean;
        }
      }
    }
    return {
      getLevel: () => level,
      setLevel(next) {
        if (!LEVELS.includes(next)) throw new Error('Unknown PawShield level: ' + next);
        level = next; return level;
      },
      setDefaults(patch) { defaults = { ...defaults, ...cleanToggles(patch) }; return { ...defaults }; },
      // Effective settings for a host: site entry wins over global.
      // Subdomains inherit the parent entry (a toggle for example.com
      // covers shop.example.com) unless they have their own entry.
      effective(input) {
        const host = normaliseHost(input);
        let entry = sites[host];
        if (!entry) {
          const parts = host.split('.');
          for (let i = 1; i < parts.length - 1 && !entry; i++) entry = sites[parts.slice(i).join('.')];
        }
        const toggles = { ...defaults, ...((entry && entry.toggles) || {}) };
        return { host, level: (entry && entry.level) || level, toggles,
                 shieldsDown: TOGGLES.every((k) => toggles[k] === false),
                 hasSiteOverride: !!entry };
      },
      setSite(input, patch = {}) {
        const host = normaliseHost(input);
        if (!host) throw new Error('A site host is required');
        const entry = { ...(sites[host] || {}) };
        if (patch.level !== undefined) {
          if (!LEVELS.includes(patch.level)) throw new Error('Unknown PawShield level: ' + patch.level);
          entry.level = patch.level;
        }
        const t = cleanToggles(patch.toggles);
        if (Object.keys(t).length) entry.toggles = { ...(entry.toggles || {}), ...t };
        sites[host] = entry;
        return this.effective(host);
      },
      // One tap: turn every protection off for this site only.
      shieldsDown(input) {
        const off = {}; for (const k of TOGGLES) off[k] = false;
        return this.setSite(input, { toggles: off });
      },
      // One tap back: drop the site entry, global settings apply again.
      restore(input) { delete sites[normaliseHost(input)]; return this.effective(input); },
      // Data for the address-bar brief panel. Counts are passed in by the
      // engine layer; on platforms that cannot report exact counts the
      // caller must label them estimated — this store never invents them.
      brief(input, counts = {}) {
        const eff = this.effective(input);
        return { ...eff,
                 blocked: { trackers: counts.trackers ?? null, ads: counts.ads ?? null,
                            estimated: !!counts.estimated } };
      },
      serialise() { return JSON.parse(JSON.stringify({ level, defaults, sites })); },
    };
  }
  return { LEVELS, TOGGLES, normaliseHost, createStore };
});
