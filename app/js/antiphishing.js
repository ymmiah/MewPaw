/* MewPaw anti-phishing engine (shell v1). Pure logic, no network.
   Real build adds RDAP/CT/blocklists; here domain age is an input. */
(function (root, factory) {
  const api = factory();
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  root.MewPawAntiPhishing = api;
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';
  const BRANDS = {
    microsoft: 'microsoft.com', google: 'google.com', facebook: 'facebook.com',
    instagram: 'instagram.com', whatsapp: 'whatsapp.com', apple: 'apple.com',
    amazon: 'amazon.com', paypal: 'paypal.com', netflix: 'netflix.com',
    mewlith: 'mewlith.com'
  };
  // Legitimate alternate domains that must never be flagged for that brand.
  const ALLOWED = {
    microsoft: ['microsoft.com','live.com','outlook.com','office.com','microsoftonline.com','windows.com','xbox.com','github.com'],
    google: ['google.com','youtube.com','gmail.com','google.co.uk'],
    facebook: ['facebook.com','fb.com','meta.com','messenger.com'],
    instagram: ['instagram.com'], whatsapp: ['whatsapp.com','wa.me'],
    apple: ['apple.com','icloud.com'], amazon: ['amazon.com','amazon.co.uk','amazon.de'],
    paypal: ['paypal.com','paypal.co.uk'], netflix: ['netflix.com'], mewlith: ['mewlith.com']
  };
  const COMBO_WORDS = ['login','signin','sign-in','secure','verify','support','account','update','auth','help','official','online','web','app','id'];

  function parseHost(input) {
    let s = String(input || '').trim().toLowerCase();
    s = s.replace(/^[a-z][a-z0-9+.-]*:\/\//, '').split(/[/?#]/)[0];
    s = s.split('@').pop().split(':')[0].replace(/\.$/, '');
    return s;
  }
  function registrable(host) {
    const p = host.split('.').filter(Boolean);
    if (p.length <= 2) return host;
    // crude co.uk-style handling
    if (p[p.length-2].length <= 3 && ['uk','au','nz','jp','br','in','za'].includes(p[p.length-1]))
      return p.slice(-3).join('.');
    return p.slice(-2).join('.');
  }
  function sld(host) { const r = registrable(host); return r.split('.')[0] || ''; }
  function tld(host) { const r = registrable(host); return r.split('.').slice(1).join('.'); }

  // Visual normalisation: what the eye reads.
  function visualFold(s) {
    return s.replace(/rn/g,'m').replace(/vv/g,'w').replace(/1/g,'l')
            .replace(/0/g,'o').replace(/\|/g,'l').replace(/5/g,'s').replace(/3/g,'e');
  }
  function editDistance(a, b) {
    const m=a.length,n=b.length,d=Array.from({length:m+1},(_,i)=>[i,...Array(n).fill(0)]);
    for(let j=0;j<=n;j++)d[0][j]=j;
    for(let i=1;i<=m;i++)for(let j=1;j<=n;j++)
      d[i][j]=Math.min(d[i-1][j]+1,d[i][j-1]+1,d[i-1][j-1]+(a[i-1]===b[j-1]?0:1));
    return d[m][n];
  }
  const CONFUSABLE = /[\u0400-\u04FF\u0370-\u03FF]/; // Cyrillic / Greek
  function homographInfo(host) {
    const puny = host.split('.').some(l => l.startsWith('xn--'));
    const confusable = CONFUSABLE.test(host);
    const mixed = confusable && /[a-z]/.test(host);
    return { punycode: puny, confusableScript: confusable, mixedScript: mixed };
  }

  function checkDomain(input, opts = {}) {
    const host = parseHost(input);
    const reg = registrable(host), name = sld(host), ext = tld(host);
    const findings = [];
    let matchedBrand = null;
    for (const [brand, real] of Object.entries(BRANDS)) {
      if ((ALLOWED[brand]||[]).includes(reg) || reg.endsWith('.'+real)) continue;
      const folded = visualFold(name);
      if (folded === brand && name !== brand) {
        findings.push({type:'visual-substitution', brand, detail:`"${name}" reads as "${brand}" (rn→m, vv→w, 1→l, 0→o style swap)`});
        matchedBrand = brand;
      } else if (name === brand && ext !== tld(real)) {
        findings.push({type:'wrong-tld', brand, detail:`Real ${brand} is ${real}, not ${reg}`});
        matchedBrand = brand;
      } else if (name.startsWith(brand+'-') || name.endsWith('-'+brand) ||
                 COMBO_WORDS.some(w => name === brand+w || name === w+brand)) {
        findings.push({type:'combosquat', brand, detail:`"${reg}" uses the ${brand} name plus a trust word — real site is ${real}`});
        matchedBrand = brand;
      } else if (name.includes(brand) && name !== brand) {
        findings.push({type:'brand-embedded', brand, detail:`"${reg}" contains "${brand}" but is not ${real}`});
        matchedBrand = brand;
      } else {
        const dist = editDistance(name, brand);
        const limit = brand.length >= 7 ? 2 : 1;
        if (dist > 0 && dist <= limit) {
          findings.push({type:'typosquat', brand, detail:`"${reg}" is ${dist} letter${dist>1?'s':''} away from ${real}`});
          matchedBrand = brand;
        }
      }
    }
    const homo = homographInfo(host);
    if (homo.punycode) findings.push({type:'punycode', brand:matchedBrand, detail:'Internationalised domain shown in punycode (xn--) — lookalike characters may be hidden'});
    if (homo.mixedScript) findings.push({type:'homograph', brand:matchedBrand, detail:'Domain mixes alphabets (e.g. Cyrillic letters that look Latin)'});
    else if (homo.confusableScript && matchedBrand) findings.push({type:'homograph', brand:matchedBrand, detail:'Domain uses lookalike non-Latin characters'});

    const age = domainAgeWarning(opts.ageDays, {hasLogin: !!opts.hasLogin, brandClaim: !!opts.brandClaim || !!matchedBrand});
    if (['red','amber','deduction'].includes(age.level)) findings.push({type:'domain-age', brand:matchedBrand, detail:age.message});

    const severe = findings.some(f => ['visual-substitution','combosquat','homograph'].includes(f.type)) || age.level==='red';
    const verdict = findings.length === 0 ? 'ok' : (severe ? 'block' : 'warn');
    const realSite = matchedBrand ? BRANDS[matchedBrand] : null;
    let message = '';
    if (verdict !== 'ok') {
      message = realSite
        ? `Careful — this looks like ${realSite} but it is ${reg}. Do not enter your password here.`
        : `Careful — ${reg} shows phishing signs. Do not enter your password here.`;
      if (['red','amber'].includes(age.level)) message += ' ' + age.message;
    }
    return { host, registrable: reg, verdict, matchedBrand, realSite, findings, age, message };
  }

  function domainAgeWarning(ageDays, opts = {}) {
    if (ageDays === null || ageDays === undefined || isNaN(ageDays))
      return { level:'unknown', deduction:0, message:'Domain age unknown — real build checks registration (RDAP) live.' };
    const d = Math.floor(ageDays);
    if (d < 7 && (opts.hasLogin || opts.brandClaim))
      return { level:'red', deduction:40, message:`This domain was registered ${d} day${d===1?'':'s'} ago and asks for a login. Careful — real brands use old, well-known domains.` };
    if (d < 30)
      return { level:'amber', deduction:15, message:`This domain was registered ${d} days ago. New domains are often used for phishing — check the address carefully.` };
    if (d < 90)
      return { level:'deduction', deduction:5, message:`Domain is ${d} days old (under 90) — PawShield score reduced.` };
    return { level:'none', deduction:0, message:`Domain registered ${d} days ago.` };
  }

  return { BRANDS, ALLOWED, checkDomain, domainAgeWarning, visualFold, editDistance, parseHost, registrable };
});
