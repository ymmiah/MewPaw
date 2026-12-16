/* MewPaw download manager logic (shell v1). Simulation only in shell:
   real segmented fetching arrives with CEF. Quarantine verdict is real logic. */
(function (root, factory) {
  const api = factory();
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  root.MewPawDownloads = api;
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';
  const CATEGORIES = {
    Programs: ['exe','msi','dmg','pkg','deb','rpm','appimage','apk'],
    Archives: ['zip','rar','7z','tar','gz','iso','img'],
    Documents: ['pdf','doc','docx','xls','xlsx','ppt','pptx','txt','csv'],
    Media: ['mp4','mkv','webm','mp3','wav','flac','jpg','png','gif'],
    Other: []
  };
  function categoryFor(name) {
    const ext = String(name).split('.').pop().toLowerCase();
    for (const [cat, exts] of Object.entries(CATEGORIES)) if (exts.includes(ext)) return cat;
    return 'Other';
  }
  const DANGEROUS = ['exe','msi','bat','cmd','ps1','vbs','js','jar','scr','hta','lnk','iso','img','dmg','pkg','apk','sh'];
  const MACRO_DOCS = ['docm','xlsm','pptm','dotm','xltm'];
  // declaredType: what the server/page claimed (extension or mime-ish label)
  function quarantineVerdict({ name, declaredType = '', signed = null, reputation = 'unknown' }) {
    const parts = String(name).toLowerCase().split('.');
    const ext = parts[parts.length-1];
    const reasons = [];
    let level = 'ok';
    if (parts.length > 2 && DANGEROUS.includes(ext) && !DANGEROUS.includes(parts[parts.length-2])) {
      level = 'danger'; reasons.push(`Double extension: looks like .${parts[parts.length-2]} but is really a .${ext} program`);
    }
    const declaredExt = String(declaredType).toLowerCase().replace(/^\./,'').split('/').pop();
    if (declaredExt && declaredExt !== ext && DANGEROUS.includes(ext)) {
      level = 'danger'; reasons.push(`Type mismatch: claimed "${declaredType}" but file is .${ext}`);
    }
    if (MACRO_DOCS.includes(ext)) { if(level==='ok')level='warn'; reasons.push('Macro-enabled document — macros can run code'); }
    if (['html','htm','svg'].includes(ext)) { if(level==='ok')level='warn'; reasons.push('Web page file — can contain scripts (HTML smuggling risk)'); }
    if (DANGEROUS.includes(ext) && signed === false) { if(level==='ok')level='warn'; reasons.push('Unsigned program — publisher not verified'); }
    if (reputation === 'bad') { level='danger'; reasons.push('Hash reputation: known bad (demo data)'); }
    if (reputation === 'unknown' && DANGEROUS.includes(ext)) { if(level==='ok')level='warn'; reasons.push('Never seen before — no reputation yet'); }
    if (level === 'ok') reasons.push('No quarantine issues found');
    return { level, ext, category: categoryFor(name), reasons,
             hashNote: 'SHA-256 shown in real build; shell uses placeholder — not computed' };
  }
  function videoPolicy({ protectedStream = false, drm = false } = {}) {
    if (protectedStream || drm) return {
      allowed: false,
      message: 'MewPaw cannot download this protected stream for legal reasons: no circumventing copyright protection or encrypted streams. Use the platform\'s official offline feature instead.'
    };
    return { allowed: true, message: 'Supported stream. Download only content you have the right to save; site terms and copyright still apply.' };
  }
  // Segmented simulation state machine (demo)
  function createDownload({ name, sizeMB = 100, segments = 8 }) {
    return { id: Math.random().toString(36).slice(2,9), name, sizeMB,
      category: categoryFor(name), segments, doneMB: 0, state: 'queued', speedMBs: 0 };
  }
  function tick(dl, seconds, rateMBs) {
    if (dl.state !== 'downloading') { dl.speedMBs = 0; return dl; }
    dl.speedMBs = rateMBs;
    dl.doneMB = Math.min(dl.sizeMB, dl.doneMB + rateMBs * seconds);
    if (dl.doneMB >= dl.sizeMB) { dl.state = 'quarantine'; dl.speedMBs = 0; }
    return dl;
  }
  return { CATEGORIES, categoryFor, quarantineVerdict, videoPolicy, createDownload, tick, DANGEROUS };
});
