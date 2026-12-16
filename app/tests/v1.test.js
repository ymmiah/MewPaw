/* MewPaw shell v1 tests — run: node tests/v1.test.js */
const assert = require('assert');
const AP = require('../js/antiphishing.js');
const DL = require('../js/downloads.js');
const FP = require('../js/fingerprint.js');
let n=0; const t=(name,fn)=>{fn();n++;console.log('PASS '+name)};

// Anti-phishing
t('rnicrosoft visual substitution blocks',()=>{const r=AP.checkDomain('https://rnicrosoft.com/login');assert.equal(r.verdict,'block');assert.equal(r.matchedBrand,'microsoft');assert.equal(r.realSite,'microsoft.com')});
t('faceb00k 0->o substitution',()=>{const r=AP.checkDomain('faceb00k.com');assert.equal(r.matchedBrand,'facebook');assert.notEqual(r.verdict,'ok')});
t('vvhatsapp vv->w',()=>{assert.equal(AP.checkDomain('vvhatsapp.com').matchedBrand,'whatsapp')});
t('paypa1 1->l',()=>{assert.equal(AP.checkDomain('paypa1.com').matchedBrand,'paypal')});
t('typosquat microsft',()=>{const r=AP.checkDomain('microsft.com');assert.equal(r.matchedBrand,'microsoft');assert.ok(r.findings.some(f=>f.type==='typosquat'))});
t('combosquat microsoft-login',()=>{const r=AP.checkDomain('microsoft-login.com');assert.equal(r.verdict,'block');assert.ok(r.findings.some(f=>f.type==='combosquat'))});
t('combosquat facebooksecure',()=>{assert.equal(AP.checkDomain('facebooksecure.com').matchedBrand,'facebook')});
t('wrong TLD netflix.xyz',()=>{const r=AP.checkDomain('netflix.xyz');assert.ok(r.findings.some(f=>f.type==='wrong-tld'))});
t('punycode flagged',()=>{const r=AP.checkDomain('xn--80ak6aa92e.com');assert.ok(r.findings.some(f=>f.type==='punycode'))});
t('homograph mixed script',()=>{const r=AP.checkDomain('micros\u043Eft.com');assert.ok(r.findings.some(f=>f.type==='homograph'||f.type==='typosquat'))});
t('real microsoft ok',()=>assert.equal(AP.checkDomain('https://www.microsoft.com/en-gb').verdict,'ok'));
t('real facebook ok',()=>assert.equal(AP.checkDomain('facebook.com').verdict,'ok'));
t('allowed outlook ok',()=>assert.equal(AP.checkDomain('outlook.com').verdict,'ok'));
t('unrelated site ok',()=>assert.equal(AP.checkDomain('example.org').verdict,'ok'));
t('age red <7 with login',()=>{const a=AP.domainAgeWarning(2,{hasLogin:true});assert.equal(a.level,'red');assert.match(a.message,/registered 2 days ago/)});
t('age amber <30',()=>assert.equal(AP.domainAgeWarning(20,{}).level,'amber'));
t('age deduction <90',()=>{const a=AP.domainAgeWarning(60,{});assert.equal(a.level,'deduction');assert.equal(a.deduction,5)});
t('age old none',()=>assert.equal(AP.domainAgeWarning(9000,{hasLogin:true}).level,'none'));
t('age unknown honest',()=>assert.equal(AP.domainAgeWarning(null,{}).level,'unknown'));
t('new lookalike + age message',()=>{const r=AP.checkDomain('rnicrosoft.com',{ageDays:2,hasLogin:true});assert.equal(r.verdict,'block');assert.match(r.message,/Do not enter your password/);assert.match(r.message,/2 days ago/)});
t('edit distance',()=>{assert.equal(AP.editDistance('microsoft','microsft'),1);assert.equal(AP.editDistance('abc','abc'),0)});

// Downloads
t('category programs',()=>assert.equal(DL.categoryFor('setup.exe'),'Programs'));
t('category media',()=>assert.equal(DL.categoryFor('movie.mp4'),'Media'));
t('double extension danger',()=>{const v=DL.quarantineVerdict({name:'invoice.pdf.exe'});assert.equal(v.level,'danger')});
t('type mismatch danger',()=>{const v=DL.quarantineVerdict({name:'photo.exe',declaredType:'jpg'});assert.equal(v.level,'danger')});
t('macro doc warn',()=>assert.equal(DL.quarantineVerdict({name:'report.docm'}).level,'warn'));
t('unsigned exe warn',()=>assert.equal(DL.quarantineVerdict({name:'tool.exe',signed:false}).level,'warn'));
t('clean pdf ok',()=>assert.equal(DL.quarantineVerdict({name:'guide.pdf',declaredType:'pdf'}).level,'ok'));
t('bad reputation danger',()=>assert.equal(DL.quarantineVerdict({name:'x.zip',reputation:'bad'}).level,'danger'));
t('video protected stream refused',()=>{const p=DL.videoPolicy({drm:true});assert.equal(p.allowed,false);assert.match(p.message,/protected stream for legal reasons/)});
t('video supported allowed',()=>assert.equal(DL.videoPolicy({}).allowed,true));
t('download tick completes to quarantine',()=>{const d=DL.createDownload({name:'a.zip',sizeMB:10});d.state='downloading';DL.tick(d,1,20);assert.equal(d.state,'quarantine');assert.equal(d.doneMB,10)});
t('paused download does not tick',()=>{const d=DL.createDownload({name:'a.zip',sizeMB:10});d.state='paused';DL.tick(d,5,20);assert.equal(d.doneMB,0)});

// Fingerprint
t('bucket cores',()=>{assert.equal(FP.bucketCores(12),'16+');assert.equal(FP.bucketCores(4),'4')});
t('bucket memory',()=>assert.equal(FP.bucketMemory(8),'8 GB'));
t('letterbox rounds',()=>{const l=FP.letterbox(1920,1080);assert.equal(l.width,1800);assert.equal(l.height,1000)});
t('assess deductions + score',()=>{const a=FP.assess({ua:'x'.repeat(80),language:'en-GB',languages:['en-GB','en'],screenW:1920,screenH:1080,cores:8,memoryGB:8,timezone:'Europe/London',canvasHash:'abc',dpr:1.25,touch:0});assert.ok(a.score<100);assert.ok(a.deductions.length>=5);assert.ok(a.rows.length>=8)});
t('assess minimal signals high score',()=>{const a=FP.assess({ua:'MewPaw',language:'en',languages:['en'],screenW:800,screenH:600,timezone:'UTC'});assert.ok(a.score>=85)});

console.log(`\n${n}/${n} passed`);
