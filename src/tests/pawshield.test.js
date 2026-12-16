/* PawShield MVP scaffolding tests — run: node src/tests/pawshield.test.js */
const assert = require('assert');
const FL = require('../pawshield/filterlist.js');
const ST = require('../pawshield/settings.js');
let n = 0; const t = (name, fn) => { fn(); n++; console.log('PASS ' + name); };

// Filter-list parsing
t('comments and headers ignored', () => {
  assert.equal(FL.parseLine('! a comment'), null);
  assert.equal(FL.parseLine('[Filter list 2.0]'), null);
  assert.equal(FL.parseLine('   '), null);
});
t('domain-anchored rule blocks host and subdomains', () => {
  const e = FL.createEngine(); e.addList('||tracker.example.net^');
  assert.equal(e.match('https://tracker.example.net/pixel.gif', { sourceUrl: 'https://news.example.org/' }).blocked, true);
  assert.equal(e.match('https://cdn.tracker.example.net/a.js', { sourceUrl: 'https://news.example.org/' }).blocked, true);
  assert.equal(e.match('https://nottracker.example.net/', { sourceUrl: 'https://news.example.org/' }).blocked, false);
  assert.equal(e.match('https://example.net/?u=tracker.example.net', { sourceUrl: 'https://news.example.org/' }).blocked, false);
});
t('exception rule unblocks', () => {
  const e = FL.createEngine();
  e.addList('||ads.example.net^\n@@||ads.example.net/allowed.js');
  assert.equal(e.match('https://ads.example.net/banner.js', { sourceUrl: 'https://site.example.org/' }).blocked, true);
  const r = e.match('https://ads.example.net/allowed.js', { sourceUrl: 'https://site.example.org/' });
  assert.equal(r.blocked, false); assert.ok(r.exception);
});
t('important block beats plain exception', () => {
  const e = FL.createEngine();
  e.addList('||ads.example.net^$important\n@@||ads.example.net^');
  assert.equal(e.match('https://ads.example.net/x.js', { sourceUrl: 'https://site.example.org/' }).blocked, true);
});
t('third-party option', () => {
  const e = FL.createEngine(); e.addList('||metrics.example.net^$third-party');
  assert.equal(e.match('https://metrics.example.net/a.js', { sourceUrl: 'https://other.example.org/' }).blocked, true);
  assert.equal(e.match('https://metrics.example.net/a.js', { sourceUrl: 'https://metrics.example.net/page' }).blocked, false);
});
t('resource-type option', () => {
  const e = FL.createEngine(); e.addList('||cdn.example.net^$script');
  assert.equal(e.match('https://cdn.example.net/a.js', { sourceUrl: 'https://s.example.org/', resourceType: 'script' }).blocked, true);
  assert.equal(e.match('https://cdn.example.net/a.png', { sourceUrl: 'https://s.example.org/', resourceType: 'image' }).blocked, false);
});
t('domain option limits source site', () => {
  const e = FL.createEngine(); e.addList('||pop.example.net^$domain=news.example.org|~sport.news.example.org');
  assert.equal(e.match('https://pop.example.net/x', { sourceUrl: 'https://news.example.org/' }).blocked, true);
  assert.equal(e.match('https://pop.example.net/x', { sourceUrl: 'https://sport.news.example.org/' }).blocked, false);
  assert.equal(e.match('https://pop.example.net/x', { sourceUrl: 'https://elsewhere.example.org/' }).blocked, false);
});
t('wildcard and separator', () => {
  const e = FL.createEngine(); e.addList('/banner/*/ad^');
  assert.equal(e.match('https://x.example.org/banner/728/ad?id=1', { sourceUrl: 'https://x.example.org/' }).blocked, true);
  assert.equal(e.match('https://x.example.org/banner/728/advice', { sourceUrl: 'https://x.example.org/' }).blocked, false);
});
t('regex rule', () => {
  const e = FL.createEngine(); e.addList('/\\.example\\.net\\/track[0-9]+/');
  assert.equal(e.match('https://a.example.net/track42', { sourceUrl: 'https://s.example.org/' }).blocked, true);
});
t('cosmetic rules with exception', () => {
  const e = FL.createEngine();
  e.addList('##.ad-banner\nnews.example.org##.sponsored\nnews.example.org#@#.ad-banner');
  assert.deepEqual(e.cosmeticSelectors('news.example.org'), ['.sponsored']);
  assert.deepEqual(e.cosmeticSelectors('other.example.org'), ['.ad-banner']);
});
t('stats count rule kinds', () => {
  const e = FL.createEngine();
  const s = e.addList('! c\n||a.example.net^\n@@||a.example.net/ok\n##.ad\n/bad[/');
  assert.equal(s.network, 1); assert.equal(s.exceptions, 1); assert.equal(s.cosmetic, 1);
});

// Settings store
t('defaults are standard with protections on', () => {
  const s = ST.createStore(); const eff = s.effective('https://www.Example.com/page');
  assert.equal(eff.host, 'example.com'); assert.equal(eff.level, 'standard');
  assert.equal(eff.toggles.tracking, true); assert.equal(eff.shieldsDown, false);
});
t('per-site toggle remembered, other sites unaffected', () => {
  const s = ST.createStore();
  s.setSite('news.example.org', { toggles: { tracking: false } });
  assert.equal(s.effective('news.example.org').toggles.tracking, false);
  assert.equal(s.effective('news.example.org').toggles.ads, true);
  assert.equal(s.effective('other.example.org').toggles.tracking, true);
});
t('subdomain inherits parent entry', () => {
  const s = ST.createStore();
  s.setSite('example.org', { level: 'maximum', toggles: { scripts: false } });
  const eff = s.effective('shop.example.org');
  assert.equal(eff.level, 'maximum'); assert.equal(eff.toggles.scripts, false);
});
t('shields down then restore', () => {
  const s = ST.createStore();
  assert.equal(s.shieldsDown('video.example.org').shieldsDown, true);
  const back = s.restore('video.example.org');
  assert.equal(back.shieldsDown, false); assert.equal(back.hasSiteOverride, false);
});
t('invalid level rejected', () => {
  const s = ST.createStore();
  assert.throws(() => s.setLevel('extreme'));
  assert.throws(() => s.setSite('a.example.org', { level: 'extreme' }));
});
t('serialise round-trip, junk dropped', () => {
  const s = ST.createStore(); s.setLevel('strong');
  s.setSite('a.example.org', { toggles: { cookies: false } });
  const saved = s.serialise(); saved.sites['bad'] = { level: 'nope', toggles: { tracking: 'yes' } };
  const s2 = ST.createStore(saved);
  assert.equal(s2.getLevel(), 'strong');
  assert.equal(s2.effective('a.example.org').toggles.cookies, false);
  assert.equal(s2.effective('bad').toggles.tracking, true);
});
t('brief panel data never invents counts', () => {
  const s = ST.createStore();
  const b = s.brief('news.example.org');
  assert.equal(b.blocked.trackers, null); assert.equal(b.blocked.estimated, false);
  const b2 = s.brief('news.example.org', { trackers: 12, ads: 3, estimated: true });
  assert.equal(b2.blocked.trackers, 12); assert.equal(b2.blocked.estimated, true);
});

console.log(`\n${n}/${n} passed`);
