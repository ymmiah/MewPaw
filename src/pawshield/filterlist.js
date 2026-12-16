/* PawShield filter-list engine (MVP scaffolding).
   Parses the standard filter-list syntax used by public blocking lists:
   network rules, exception rules, cosmetic rules and rule options.
   Pure logic, no network. List fetching/updating is a later layer. */
(function (root, factory) {
  const api = factory();
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  root.MewPawFilterList = api;
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';

  const RESOURCE_TYPES = ['script','image','stylesheet','xmlhttprequest','subdocument','font','media','websocket','ping','other'];

  function parseOptions(text) {
    const options = { thirdParty: null, types: [], notTypes: [], domains: [], notDomains: [], important: false, raw: [] };
    if (!text) return options;
    for (const part of text.split(',')) {
      const opt = part.trim().toLowerCase();
      if (!opt) continue;
      options.raw.push(opt);
      if (opt === 'third-party' || opt === '3p') options.thirdParty = true;
      else if (opt === '~third-party' || opt === '~3p' || opt === 'first-party' || opt === '1p') options.thirdParty = false;
      else if (opt === 'important') options.important = true;
      else if (opt.startsWith('domain=')) {
        for (const d of opt.slice(7).split('|')) {
          if (d.startsWith('~')) options.notDomains.push(d.slice(1)); else if (d) options.domains.push(d);
        }
      } else if (RESOURCE_TYPES.includes(opt)) options.types.push(opt);
      else if (opt.startsWith('~') && RESOURCE_TYPES.includes(opt.slice(1))) options.notTypes.push(opt.slice(1));
      // Unknown options are kept in raw and ignored for matching (never
      // silently treated as a match restriction we do not understand is
      // wrong the other way too: the rule still applies, which is the
      // safer default for a blocker; unsupported-option rules are counted
      // in stats so list quality is visible).
    }
    return options;
  }

  // Convert a network pattern to a RegExp.
  //  ||host^   domain-anchored, ^ = separator or end
  //  |url      start-anchored        url|  end-anchored
  //  *         wildcard              ^    separator
  //  /regex/   regular expression
  function patternToRegExp(pattern) {
    if (pattern.length > 2 && pattern.startsWith('/') && pattern.endsWith('/')) {
      try { return new RegExp(pattern.slice(1, -1), 'i'); } catch { return null; }
    }
    let p = pattern;
    let prefix = '';
    if (p.startsWith('||')) { prefix = '^[a-z][a-z0-9+.-]*://([^/?#]*\\.)?'; p = p.slice(2); }
    else if (p.startsWith('|')) { prefix = '^'; p = p.slice(1); }
    let suffix = '';
    if (p.endsWith('|') && p.length > 1) { suffix = '$'; p = p.slice(0, -1); }
    const body = p.split('').map((ch) => {
      if (ch === '*') return '.*';
      if (ch === '^') return '(?:[^a-zA-Z0-9_\\-.%]|$)';
      return ch.replace(/[.+?${}()|[\]\\]/g, '\\$&');
    }).join('');
    try { return new RegExp(prefix + body + suffix, 'i'); } catch { return null; }
  }

  function parseLine(line) {
    const raw = String(line || '').trim();
    if (!raw || raw.startsWith('!') || (raw.startsWith('[') && raw.endsWith(']'))) return null;
    // Cosmetic: domains##selector, ##selector, domains#@#selector
    const cosmetic = raw.match(/^([^#]*)#(@)?#(.+)$/);
    if (cosmetic && !raw.includes('://')) {
      const domains = cosmetic[1] ? cosmetic[1].split(',').map((d) => d.trim().toLowerCase()).filter(Boolean) : [];
      return { kind: 'cosmetic', exception: !!cosmetic[2], domains,
               notDomains: domains.filter((d) => d.startsWith('~')).map((d) => d.slice(1)),
               selector: cosmetic[3].trim(), raw };
    }
    let exception = false;
    let rest = raw;
    if (rest.startsWith('@@')) { exception = true; rest = rest.slice(2); }
    let pattern = rest, optionText = '';
    const dollar = rest.lastIndexOf('$');
    // A $ only starts options when what follows looks like options
    // (no slash/space), so URLs containing $ are not mangled.
    if (dollar > 0 && !/[\s/]/.test(rest.slice(dollar + 1))) {
      pattern = rest.slice(0, dollar); optionText = rest.slice(dollar + 1);
    }
    const regex = patternToRegExp(pattern);
    if (!regex) return { kind: 'invalid', raw };
    return { kind: 'network', exception, pattern, regex, options: parseOptions(optionText), raw };
  }

  function hostOf(url) {
    const m = String(url || '').match(/^[a-z][a-z0-9+.-]*:\/\/([^/?#:]+)/i);
    return m ? m[1].toLowerCase() : '';
  }
  function sameSite(a, b) {
    if (!a || !b) return false;
    return a === b || a.endsWith('.' + b) || b.endsWith('.' + a);
  }
  function domainMatches(host, domains) {
    return domains.some((d) => host === d || host.endsWith('.' + d));
  }

  function ruleApplies(rule, ctx) {
    const o = rule.options;
    if (o.thirdParty !== null && ctx.thirdParty !== undefined && o.thirdParty !== ctx.thirdParty) return false;
    if (o.types.length && ctx.resourceType && !o.types.includes(ctx.resourceType)) return false;
    if (ctx.resourceType && o.notTypes.includes(ctx.resourceType)) return false;
    if (o.domains.length && !domainMatches(ctx.sourceHost, o.domains)) return false;
    if (o.notDomains.length && domainMatches(ctx.sourceHost, o.notDomains)) return false;
    return true;
  }

  function createEngine() {
    const network = [], cosmetic = [];
    const stats = { lines: 0, network: 0, exceptions: 0, cosmetic: 0, cosmeticExceptions: 0, invalid: 0, unsupportedOptions: 0 };
    const KNOWN = new Set([...RESOURCE_TYPES, ...RESOURCE_TYPES.map((t) => '~' + t),
      'third-party','~third-party','3p','~3p','first-party','1p','important']);
    return {
      stats,
      addList(text) {
        for (const line of String(text || '').split(/\r?\n/)) {
          stats.lines++;
          const rule = parseLine(line);
          if (!rule) continue;
          if (rule.kind === 'invalid') { stats.invalid++; continue; }
          if (rule.kind === 'cosmetic') {
            cosmetic.push(rule);
            if (rule.exception) stats.cosmeticExceptions++; else stats.cosmetic++;
            continue;
          }
          network.push(rule);
          if (rule.exception) stats.exceptions++; else stats.network++;
          if (rule.options.raw.some((o) => !KNOWN.has(o) && !o.startsWith('domain='))) stats.unsupportedOptions++;
        }
        return stats;
      },
      // ctx: { sourceUrl|sourceHost, resourceType }
      match(url, ctx = {}) {
        const sourceHost = (ctx.sourceHost || hostOf(ctx.sourceUrl || '')).toLowerCase();
        const targetHost = hostOf(url);
        const context = { sourceHost, resourceType: ctx.resourceType || null,
                          thirdParty: sourceHost ? !sameSite(sourceHost, targetHost) : undefined };
        let blockedBy = null, allowedBy = null;
        for (const rule of network) {
          if (!ruleApplies(rule, context) || !rule.regex.test(url)) continue;
          if (rule.exception) { if (!allowedBy || rule.options.important) allowedBy = rule; }
          else if (!blockedBy || rule.options.important) blockedBy = rule;
          if (blockedBy && allowedBy && blockedBy.options.important && !allowedBy.options.important) break;
        }
        if (blockedBy && (!allowedBy || (blockedBy.options.important && !allowedBy.options.important)))
          return { blocked: true, rule: blockedBy.raw, exception: allowedBy ? allowedBy.raw : null };
        return { blocked: false, rule: blockedBy ? blockedBy.raw : null, exception: allowedBy ? allowedBy.raw : null };
      },
      cosmeticSelectors(host) {
        const h = String(host || '').toLowerCase();
        const hide = new Set(), show = new Set();
        for (const rule of cosmetic) {
          const applies = (!rule.domains.filter((d) => !d.startsWith('~')).length ||
                           domainMatches(h, rule.domains.filter((d) => !d.startsWith('~')))) &&
                          !domainMatches(h, rule.notDomains);
          if (!applies) continue;
          (rule.exception ? show : hide).add(rule.selector);
        }
        return [...hide].filter((s) => !show.has(s));
      },
    };
  }

  return { parseLine, parseOptions, patternToRegExp, createEngine, hostOf };
});
