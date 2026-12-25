const q=new URLSearchParams(location.search), panel=q.get('panel')||'top';
document.getElementById('p-'+panel).classList.add('on');

function send(req){if(window.cefQuery)cefQuery({request:req,onSuccess:()=>{},onFailure:()=>{}});else console.log(req)}
const reducedMotion=()=>matchMedia('(prefers-reduced-motion: reduce)').matches;
const esc=t=>String(t).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const _mpMap={back:'mp-icon-back',forward:'mp-icon-forward',refresh:'mp-icon-reload',reload:'mp-icon-reload',lock:'mp-icon-vault-lock',vault:'mp-icon-vault-lock',shield:'mp-icon-shield',settings:'mp-icon-settings',menu:'mp-icon-app-menu',plus:'mp-icon-new-tab',x:'mp-icon-close',fingerprint:'mp-icon-fingerprint',check:'mp-icon-check',download:'mp-icon-download',play:'mp-icon-resume',resume:'mp-icon-resume',pause:'mp-icon-pause',trash:'mp-icon-trash',folder:'mp-icon-folder',copy:'mp-icon-copy',search:'mp-icon-search',globe:'mp-icon-globe',bookmark:'mp-icon-bookmarks',history:'mp-icon-history',sync:'mp-icon-theme-sync',private:'mp-icon-private',star:'mp-icon-star',containers:'mp-icon-containers',extension:'mp-icon-extensions',home:'mp-icon-home',retry:'mp-icon-retry',webrtc:'mp-icon-webrtc',keyboard:'mp-icon-keyboard'};
const icon=(n,c='ic')=>`<svg class="${c}" aria-hidden="true"><use href="#${_mpMap[n]||('i-'+n)}"/></svg>`;
const urlEl=document.getElementById('url');
urlEl.addEventListener('keydown',e=>{if(e.key==='Enter')send('navigate|'+urlEl.value)});
urlEl.addEventListener('input',()=>send('lib-suggest|'+encodeURIComponent(urlEl.value)));
function ask(){const t=document.getElementById('askInput').value;if(!t)return;send('agent-start|'+[enc(t),enc(document.getElementById('agentAllow').value),enc(document.getElementById('agentEndpoint').value)].join('|'))}
function askText(t){if(t)send('ask|'+t)}
document.getElementById('askInput')?.addEventListener('keydown',e=>{if(e.key==='Enter')ask()});
const enc=encodeURIComponent;
let _searchState=null;
function searchToggleSuggest(){send('search-suggest|'+(_searchState&&_searchState.suggestions?'0':'1'))}
function searchToggleMyweb(){send('search-myweb|'+(_searchState&&_searchState.mywebFirst?'0':'1'))}
function searchCustomSave(){send('search-custom|'+enc(document.getElementById('searchCustomName').value)+'|'+enc(document.getElementById('searchCustomTemplate').value))}
function renderSearch(s){const sr=s.search;if(!sr)return;_searchState=sr;
 const box=document.getElementById('searchEngines');if(!box)return;
 box.innerHTML=(sr.engines||[]).map(e=>`<div class="entry${e.id===sr.engine?' sel':''}"><div><b>${icon(e.id==='myweb'?'paw':'search','ic sm')}${esc(e.name)}${e.id===sr.engine?' · in use':''}${e.id===sr.privateEngine?' · private tabs':''}</b><small>${esc(e.method)} · index: ${esc(e.index)}${e.suggest?' · suggestions available (opt-in)':''}</small><small>Who sees it: ${esc(e.who)}</small><small>${esc(e.notes||'')}</small>${e.id==='custom'&&e.template?`<small>${esc(e.template)}</small>`:''}</div><button data-send="search-set|${esc(e.id)}">${e.id===sr.engine?'Selected':'Use'}</button></div>`).join('');
 const sel=document.getElementById('searchPrivateSel');
 if(sel){sel.innerHTML=(sr.engines||[]).map(e=>`<option value="${esc(e.id)}">${esc(e.name)}</option>`).join('');sel.value=sr.privateEngine||'mojeek'}
 const sb=document.getElementById('searchSuggestBtn');if(sb)sb.textContent=sr.suggestions?'Web suggestions: ON — sends what you type (tap to turn off)':'Web suggestions: off — nothing sent while you type (tap to turn on)';
 const mb=document.getElementById('searchMywebBtn');if(mb)mb.textContent=sr.mywebFirst?'My web first: on — bookmarks/history above web search':'My web first: off — web search entry first';
 const cn=document.getElementById('searchCustomName');if(cn&&document.activeElement!==cn)cn.value=sr.customName||'';
 const ct=document.getElementById('searchCustomTemplate');if(ct&&document.activeElement!==ct)ct.value=sr.customTemplate||'';
 const msg=document.getElementById('searchMsg');if(msg)msg.textContent=sr.msg||''}
function reportGate(){const ok=document.getElementById('reportConsent').checked&&document.getElementById('reportDesc').value.trim().length>0;document.getElementById('reportSubmitBtn').disabled=!ok;document.getElementById('reportDirectBtn').disabled=!ok}
function reportFields(){return [enc(document.getElementById('reportDesc').value),enc(document.getElementById('reportPreview').value),document.getElementById('reportSite').checked?'1':'0',document.getElementById('reportShot').checked?'1':'0']}
function reportSend(mode){send('report-submit|'+[mode].concat(reportFields(),[document.getElementById('reportConsent').checked?'1':'0']).join('|'))}
function reportCopy(){send('report-copy|'+reportFields().join('|'))}
function reportShotToggle(){send(document.getElementById('reportShot').checked?'report-screenshot':'report-screenshot-off')}
function copyPreparedReport(ta){const done=()=>{document.getElementById('reportMsg').textContent='Report copied. Paste it wherever you like - nothing was sent.'};
 const fallback=()=>{ta.focus();ta.select();let ok=false;try{ok=document.execCommand('copy')}catch(e){}if(ok)done();else document.getElementById('reportMsg').textContent='Copying was blocked, so the report below is selected - press Ctrl+C / Cmd+C to copy it. Nothing was sent.'};
 if(navigator.clipboard&&navigator.clipboard.writeText)navigator.clipboard.writeText(ta.value).then(done).catch(fallback);else fallback()}
function vaultSend(a){send(a+'|'+enc(document.getElementById('vaultPw').value));document.getElementById('vaultPw').value=''}
function vaultMain(){vaultSend(window._vaultExists?'vault-unlock':'vault-create')}
function vaultAdd(){const g=id=>enc(document.getElementById(id).value);
 send('vault-add|'+[g('eType'),g('eTitle'),g('eSite'),g('eUser'),g('ePass')].join('|'));
 document.getElementById('ePass').value=''}
let _entries=[];
function renderVault(){const q=(document.getElementById('vaultSearch').value||'').toLowerCase();
 const list=_entries.filter(e=>!q||(e.title+' '+e.site+' '+e.username).toLowerCase().includes(q));
 document.getElementById('vaultEntries').innerHTML=list.length?list.map(e=>
  `<div class="entry"><div><b>${icon(e.type==='passkey'?'key':'lock','ic sm')} ${esc(e.title)}</b><small>${esc(e.site)} · ${esc(e.username)}</small></div>`+
  (e.type==='passkey'?'':`<button data-send="vault-fill|${esc(enc(e.id))}">Fill</button><button data-send="pro-breach|${esc(enc(e.id))}">Breach check</button>`)+
  `<button class="del" data-send="vault-delete|${esc(enc(e.id))}">Delete</button></div>`).join('')
  :'<p>No entries yet.</p>'}
function flashCopied(btn,label){if(!btn)return;const prev=btn.getAttribute('aria-label')||label||'Copy';btn.classList.add('copied');btn.setAttribute('aria-label','Copied');btn.title='Copied';clearTimeout(btn._copyT);btn._copyT=setTimeout(()=>{btn.classList.remove('copied');btn.setAttribute('aria-label',prev);btn.title=prev},1400)}
function copyText(t,label,btn){const done=()=>{const m=document.getElementById('dlMsg');if(m)m.textContent=label+' copied.';flashCopied(btn,label);
 if(/password|secret|vault/i.test(label||'')){const keep=t;setTimeout(async()=>{try{const now=await navigator.clipboard.readText();if(now===keep)await navigator.clipboard.writeText('')}catch(e){}},30000)}};
 if(navigator.clipboard&&navigator.clipboard.writeText)navigator.clipboard.writeText(t).then(done).catch(()=>fallbackCopy(t,done));else fallbackCopy(t,done)}
function fallbackCopy(t,done){const ta=document.createElement('textarea');ta.value=t;document.body.appendChild(ta);ta.select();try{document.execCommand('copy');done()}catch(e){}ta.remove()}
function dlImport(){const t=document.getElementById('dlImport').value.trim();if(t)send('dl-import|'+enc(t));document.getElementById('dlImport').value=''}
function dlCatRules(){send('dl-category-rules|'+enc(document.getElementById('dlCatRules').value))}
function dlMirror(id){const el=document.getElementById('mirror-'+id);if(el&&el.value.trim())send('dl-mirror|'+enc(id)+'|'+enc(el.value.trim()))}
const catIcon=c=>({Programs:'program',Media:'media',Documents:'document',Archives:'archive',Images:'image'}[c]||'other');
const dlSpeedSmooth=d=>{window._dlSpeed=window._dlSpeed||{};const raw=d.speed||0;
 if(!raw||d.status!=='downloading'){delete window._dlSpeed[d.id];return raw}
 const prev=window._dlSpeed[d.id];const v=prev?prev*0.65+raw*0.35:raw;window._dlSpeed[d.id]=v;return v};
const fmtEta=(d,speed)=>{if(!speed||d.total<=d.done)return '';const sec=Math.ceil((d.total-d.done)/speed);
 if(sec<60)return 'ETA '+sec+'s';if(sec<3600)return 'ETA '+Math.floor(sec/60)+'m '+String(sec%60).padStart(2,'0')+'s';
 return 'ETA '+Math.floor(sec/3600)+'h '+String(Math.floor(sec%3600/60)).padStart(2,'0')+'m'};
const dlStatusLabel=d=>({downloading:'Downloading',queued:'Queued',scheduled:'Scheduled',paused:'Paused',quarantine:'In quarantine',done:'Completed',error:'Needs attention'}[d.status]||d.status);
function dlAdd(){const u=document.getElementById('dlUrl').value.trim();if(u)send('dl-add|'+enc(u));document.getElementById('dlUrl').value=''}
function dlSettings(){const g=id=>enc(document.getElementById(id).value||'-1');
 send('dl-settings|'+[enc(document.getElementById('dlSpeed').value||'0'),g('dlFrom'),g('dlTo'),
  document.getElementById('dlWifiOnly').checked?'1':'0',
  enc(document.getElementById('dlParallel').value||'2')].join('|'))}
function dlRefreshLink(id){const el=document.getElementById('fresh-'+id);
 if(el&&el.value.trim())send('dl-refresh-link|'+enc(id)+'|'+enc(el.value.trim()))}
function dlCap(id){const el=document.getElementById('cap-'+id);
 if(el)send('dl-cap|'+enc(id)+'|'+enc(el.value||'0'))}
document.getElementById('dlAddBtn').addEventListener('click',dlAdd);
document.getElementById('dlSettingsBtn').addEventListener('click',dlSettings);
const fmtB=n=>n<1024?n+' B':n<1048576?(n/1024).toFixed(1)+' KB':n<1073741824?(n/1048576).toFixed(1)+' MB':(n/1073741824).toFixed(2)+' GB';
function renderDownloads(s){
 window._state=s;
 document.getElementById('dlMsg').textContent=s.dlMsg||'';
 window._videoPopup=s.videoPopup;
 const vt=document.getElementById('videoToggleBtn');
 vt.innerHTML=icon('video','ic sm')+(s.videoPopup?' Video popup ON — tap to turn off everywhere':' Video popup OFF — tap to turn on');
 const cr=document.getElementById('dlCatRules');
 if(cr&&document.activeElement!==cr&&s.dlCatRules)cr.value=s.dlCatRules;
 const wifi=document.getElementById('dlWifiOnly');
 if(wifi&&document.activeElement!==wifi)wifi.checked=!!s.dlWifiOnly;
 const par=document.getElementById('dlParallel');
 if(par&&document.activeElement!==par&&s.dlMaxParallel)par.value=s.dlMaxParallel;
 if(s.dlExport){const ta=document.getElementById('dlImport');ta.value=s.dlExport;
  document.getElementById('dlMsg').textContent='Exported list is in the import box — copy it anywhere.'}
 let list=[...(s.downloads||[])];
 const badge=document.getElementById('dlBadge');
 const active=list.filter(d=>['downloading','queued','scheduled'].includes(d.status)).length;
 if(badge){badge.style.display=active?'block':'none';badge.textContent=active}
 const q=(document.getElementById('dlSearch')?.value||'').toLowerCase();
 const f=(window._dlSeg!=null&&window._dlSeg!=='')?window._dlSeg:(document.getElementById('dlFilter')?.value||'');
 const sort=document.getElementById('dlSort')?.value||'new';
 const activeStates=['downloading','queued','scheduled'];
 list=list.filter(d=>(!q||(d.name+' '+d.category+' '+d.status+' '+(d.url||'')).toLowerCase().includes(q))&&(!f||(f==='active'||f==='downloading'?activeStates.includes(d.status):d.status===f)));
 list.sort((a,b)=>sort==='name'?a.name.localeCompare(b.name):sort==='size'?(b.total-a.total):
  sort==='category'?a.category.localeCompare(b.category)||a.name.localeCompare(b.name):
  sort==='progress'?((b.total>0?b.done/b.total:0)-(a.total>0?a.done/a.total:0)):(b.added-a.added));
 const _all=s.downloads||[];
 const _setCount=(id,n)=>{const e=document.getElementById(id);if(e)e.textContent=n};
 _setCount('dlCountAll',_all.length);
 _setCount('dlCountActive',_all.filter(d=>activeStates.includes(d.status)).length);
 _setCount('dlCountPaused',_all.filter(d=>d.status==='paused').length);
 _setCount('dlCountDone',_all.filter(d=>d.status==='done').length);
 const _dlEl=document.getElementById('dlList');
 const _saved={};_dlEl.querySelectorAll('input[id]').forEach(i=>{_saved[i.id]=i.value});
 const _open=new Set([..._dlEl.querySelectorAll('details[data-dl-details][open]')].map(x=>x.dataset.dlDetails));
 const _focusId=document.activeElement&&_dlEl.contains(document.activeElement)?document.activeElement.id:'';
 const _sel=_focusId&&document.activeElement.selectionStart;
 _dlEl.innerHTML=list.length?list.map(d=>{
  const pct=d.total>0?Math.min(100,Math.round(d.done/d.total*100)):0;
  let btns='';
  if(['downloading','queued','scheduled'].includes(d.status))
    btns=`<button data-send="dl-pause|${esc(enc(d.id))}">${icon('pause','ic sm')}Pause</button>`;
  if(d.status==='paused'||d.status==='error')
    btns=`<button data-send="dl-resume|${esc(enc(d.id))}">${icon('play','ic sm')}Resume</button>`;
  if(d.status==='quarantine')
    btns=`<button data-send="dl-release|${esc(enc(d.id))}">${icon('check','ic sm')}${d.verdict==='danger'?'Release anyway':'Release'}</button>`;
  if(d.status==='done')
    btns=`<button data-send="dl-open|${esc(enc(d.id))}">${icon('file','ic sm')}Open file</button>
          <button data-send="dl-open-folder|${esc(enc(d.id))}"><svg class="ic sm" aria-hidden="true"><use href="#mp-icon-folder"/></svg>Open folder</button>`;
  btns+=`<button data-copy="${esc(d.url||'')}" data-copy-label="URL">${icon('copy','ic sm')}Copy URL</button>`;
  if(d.sha256)btns+=`<button data-copy="${esc(d.sha256)}" data-copy-label="SHA-256">${icon('copy','ic sm')}Copy SHA-256</button>`;
  btns+=`<button class="del" data-send="dl-cancel|${esc(enc(d.id))}">${icon('close','ic sm')}Cancel</button>`;
  const speed=dlSpeedSmooth(d);const eta=fmtEta(d,speed);
  return `<div class="dlItem"><div class="dlHead"><b title="${esc(d.name)}">${icon(catIcon(d.category),'ic sm')}${esc(d.name)}</b><span class="dlStatus ${esc(d.status)}"><i></i>${esc(dlStatusLabel(d))}</span></div>
   <small class="dlMeta">${fmtB(d.done)}${d.total>0?' / '+fmtB(d.total)+' · '+pct+'%':''}${speed?' · '+fmtB(Math.round(speed))+'/s':''}${eta?' · <span class="eta">'+eta+'</span>':''}${d.streams>1?' · '+d.streams+' streams':''}${d.capKbps?' · cap '+d.capKbps+' KB/s':''}</small>
   <div class="dlBar" role="progressbar" aria-label="Download progress" aria-valuemin="0" aria-valuemax="100" aria-valuenow="${pct}"><i style="width:${pct}%"></i></div>
   <div class="dlBadges">${d.rangeOk?'<span class="mp-badge">Range 206 Verified</span>':''}${d.etag?'<span class="mp-badge">ETag Locked</span>':''}${d.sha256?'<span class="mp-badge">SHA-256</span>':''}</div>
   ${['paused','error'].includes(d.status)?`<div class="resumeLine">Resumes from ${fmtB(d.done)} — zero restart</div>`:''}
   ${d.status==='quarantine'||d.verdict?`<div class="quarantineBox ${d.verdict==='danger'?'danger':''}"><b>${icon(d.verdict==='clean'?'shield':'alert','ic sm')}PawShield quarantine: ${d.verdict==='clean'?'Clean · Safe to open':d.verdict==='danger'?'Danger · Do not open':'Check before opening'}</b>${d.findings?`<small>${esc(d.findings)}</small>`:''}${d.sha256?`<small>SHA-256 ${esc(d.sha256.slice(0,8))}…${esc(d.sha256.slice(-4))}</small>`:''}</div>`:''}
   ${d.error?`<small>${esc(d.error)}</small><button data-copy="${esc(d.error)}" data-copy-label="Error">${icon('copy','ic sm')}Copy error</button>`:''}
   ${d.status==='done'?`<small>Saved: ${esc(d.path)}</small>`:''}
   <details class="dlDetails" data-dl-details="${esc(d.id)}"><summary>Details / Mirrors</summary>
    <small>${esc(d.category)}${d.mirrors?' · '+d.mirrors+' mirror'+(d.mirrors>1?'s':''):''}${d.streams>1?' · '+d.streams+' streams':''} · exact resume offset ${Number(d.done||0).toLocaleString('en-GB')} bytes</small>
    <small title="${esc(d.url||'')}">${esc(d.url||'')}</small>
    ${d.expired?`<div class="row"><input id="fresh-${esc(d.id)}" placeholder="Paste a fresh link — downloaded bytes are kept"><button data-fresh="${esc(d.id)}">${icon('resume','ic sm')}Resume with fresh link</button></div>`:''}
    ${d.expired&&d.pageUrl?`<div class="row"><button data-send="dl-reopen-source|${esc(enc(d.id))}">${icon('globe','ic sm')}Re-open source page</button></div>`:''}
    ${d.status!=='done'?`<div class="row"><input id="mirror-${esc(d.id)}" placeholder="Mirror address (fallback)"><button data-mirror="${esc(d.id)}">${icon('mirror','ic sm')}Add mirror</button></div>`:''}
    ${d.status!=='done'?`<div class="row"><input id="cap-${esc(d.id)}" type="number" min="0" placeholder="Speed cap KB/s (0 = none)"><button data-cap="${esc(d.id)}">${icon('check','ic sm')}Set cap</button></div>`:''}
   </details>
   <div class="row">${btns}</div></div>`}).join('')
  :'<p class="dlEmpty">No downloads here yet. Paste an address above, or downloads you start will appear in this drawer.</p>';
 _dlEl.querySelectorAll('input[id]').forEach(i=>{if(_saved[i.id]!==undefined)i.value=_saved[i.id]});
 _dlEl.querySelectorAll('details[data-dl-details]').forEach(x=>{if(_open.has(x.dataset.dlDetails))x.open=true});
 if(_focusId){const fe=document.getElementById(_focusId);if(fe){fe.focus();try{fe.setSelectionRange(_sel,_sel)}catch(e){}}}
 // Aggregate bandwidth graph: all active downloads, filled area + peak/avg.
 const cv=document.getElementById('dlGraph');if(cv.clientWidth&&cv.width!==cv.clientWidth)cv.width=cv.clientWidth;const ctx=cv.getContext('2d');
 const cs=getComputedStyle(document.documentElement);
 ctx.clearRect(0,0,cv.width,cv.height);
 ctx.strokeStyle=cs.getPropertyValue('--border');ctx.lineWidth=1;
 for(let i=1;i<4;i++){ctx.beginPath();ctx.moveTo(0,cv.height*i/4);ctx.lineTo(cv.width,cv.height*i/4);ctx.stroke()}
 const hists=(s.downloads||[]).map(d=>d.hist||[]).filter(h=>h.length);
 const len=Math.max(0,...hists.map(h=>h.length));
 const agg=Array.from({length:len},(_,i)=>hists.reduce((a,h)=>a+(h[h.length-len+i]||0),0));
 if(agg.length>1){const mx=Math.max(...agg,1),avg=agg.reduce((a,b)=>a+b,0)/agg.length;
  const pts=agg.map((v,i)=>[i/(agg.length-1)*(cv.width-8)+4,cv.height-5-(v/mx)*(cv.height-16)]);
  ctx.beginPath();pts.forEach((p,i)=>i?ctx.lineTo(p[0],p[1]):ctx.moveTo(p[0],p[1]));
  ctx.lineTo(cv.width-4,cv.height-2);ctx.lineTo(4,cv.height-2);ctx.closePath();
  const accentHex=(cs.getPropertyValue('--mp-accent')||'').trim()||'#D4AF6A';
  ctx.save();ctx.globalAlpha=0.22;ctx.fillStyle=accentHex;ctx.fill();ctx.restore();
  ctx.beginPath();pts.forEach((p,i)=>i?ctx.lineTo(p[0],p[1]):ctx.moveTo(p[0],p[1]));
  ctx.strokeStyle=accentHex;ctx.lineWidth=2;ctx.stroke();
  ctx.fillStyle=cs.getPropertyValue('--muted');ctx.font='10px system-ui';
  ctx.fillText('now '+fmtB(agg[agg.length-1])+'/s · peak '+fmtB(mx)+'/s · avg '+fmtB(avg)+'/s',6,12);}
 else{ctx.fillStyle=cs.getPropertyValue('--muted');ctx.font='10px system-ui';ctx.fillText('Bandwidth graph — starts with a download',6,14)}
 const v=s.video||{},pop=document.getElementById('videoPop');
 pop.style.display=(v.msg||(v.variants||[]).length)?'block':'none';
 document.getElementById('videoMsg').textContent=v.msg||'';
 document.getElementById('videoVariants').innerHTML=(v.variants||[]).map((x,i)=>{
  const kind=x.kind==='audio'?'Audio':x.kind==='subtitles'?'Subtitles':'Video';
  const icn=x.kind==='audio'?'audio':x.kind==='subtitles'?'captions':'video';
  return `<div class="entry"><div><b>${icon(icn,'ic sm')}${esc(x.label)}</b><small>${kind}${x.kind==='video'?' · best quality first':''}</small></div><button data-send="video-download|${i}">${icon('download','ic sm')}Download</button></div>`}).join('');
}
function contAdd(){const n=document.getElementById('contName').value.trim();if(!n)return;send('cont-add|'+enc(n)+'|'+document.getElementById('contColor').value+'|'+document.getElementById('contIcon').value);document.getElementById('contName').value=''}
function renderContainers(s){
 const el=document.getElementById('containerList');if(!el)return;
 el.innerHTML=(s.containers||[]).map(c=>
  `<div class="contRow cont cont-${esc(c.color)}"><div class="head">${icon(c.icon,'ic')}${esc(c.name)}${s.activeContainer===c.id?' · current':''}<small>${c.tabs} tab(s)</small></div>`+
  `<div class="acts"><button data-send="cont-newtab|${esc(c.id)}">New tab</button>`+
  `<button data-send="cont-open|${esc(c.id)}">Open this site here</button>`+
  `<button data-send="cont-assign|${esc(c.id)}">Always open this site here</button>`+
  `<button class="danger" data-send="shred-container|${esc(c.id)}">${icon('shred','ic sm')}Shred</button></div>`+
  `<div class="acts"><input id="proxy-${esc(c.id)}" placeholder="Proxy socks5://host:port (blank = none)" value="${esc(c.proxy||'')}" style="flex:2;min-width:0"><button data-proxy-save="${esc(c.id)}">Save proxy</button></div>`+
  `<div class="acts"><input id="lock-${esc(c.id)}" type="password" inputmode="numeric" placeholder="${c.hasLock?(c.locked?'PIN to unlock':'PIN set - enter to lock now / change'):'Set container PIN'}" style="flex:2;min-width:0">`+
  (c.hasLock&&c.locked?`<button data-lock-unlock="${esc(c.id)}">Unlock</button>`:c.hasLock?`<button data-send="pro-lock-now|${esc(c.id)}">Lock now</button><button data-lock-set="${esc(c.id)}">Change PIN</button>`:`<button data-lock-set="${esc(c.id)}">Set PIN</button>`)+
  `</div></div>`).join('');
 document.getElementById('contMsg').textContent=s.contMsg||'';
 const sc=document.getElementById('shredConfirm');
 sc.classList.toggle('on',!!s.shredPending);
 if(s.shredPending)document.getElementById('shredText').textContent=s.contMsg||'';
}
function libBookmark(){send('lib-bookmark-toggle|'+enc(document.getElementById('libFolder').value||'Bookmarks'))}
function pinSet(){send('pin-set|'+enc(document.getElementById('pinCurrent').value)+'|'+enc(document.getElementById('pinNew').value));document.getElementById('pinCurrent').value='';document.getElementById('pinNew').value=''}
function pinRemove(){send('pin-remove|'+enc(document.getElementById('pinCurrent').value));document.getElementById('pinCurrent').value=''}
function backupPw(){return document.getElementById('backupPwCsv').checked?'|pwcsv':''}
function backupPlain(){send('backup-export|plain|'+enc('')+backupPw());document.getElementById('backupPwCsv').checked=false}
function backupEnc(){send('backup-export|encrypted|'+enc(document.getElementById('backupPass').value)+backupPw());document.getElementById('backupPass').value='';document.getElementById('backupPwCsv').checked=false}
function syncSend(a){send(a+'|'+enc(document.getElementById('syncPass').value));document.getElementById('syncPass').value=''}

function extInstall(){const v=document.getElementById('extPath').value.trim();if(v)send('ext-install|'+enc(v))}
function renderExtensions(s){
 const pend=document.getElementById('extPending'),list=document.getElementById('extList');
 if(!pend||!list)return;
 document.getElementById('extMsg').textContent=s.extMsg||'';
 if(s.extPending){const m=s.extPending;pend.style.display='block';
  pend.innerHTML=`<b>${icon('alert','ic sm')} Install ${esc(m.name)} v${esc(m.version)} (Manifest V${m.mv})?</b>`+
   (m.description?`<p>${esc(m.description)}</p>`:'')+
   `<p>It will be able to:</p>`+
   ((m.permissions||[]).length?(m.permissions.map(p=>`<p>${icon(p.danger?'alert':'check','ic sm')} ${esc(p.plain)}${p.danger?' <b>(sensitive)</b>':''}</p>`).join('')):'<p>Nothing beyond its own storage.</p>')+
   (m.background?`<p>${icon('alert','ic sm')} Declares a background worker (${esc(m.background)}) — MewPaw does not run background workers yet, so parts of it may not work.</p>`:'')+
   `<div class="row"><button class="act primary" data-send="ext-confirm">Install</button><button class="act" data-send="ext-cancel">Cancel</button></div>`;
 } else pend.style.display='none';
 list.innerHTML=(s.extensions||[]).map(e=>`<div class="entry"><div><b>${icon('extension','ic sm')} ${esc(e.name)} <small>v${esc(e.version)} · MV${e.mv}${e.enabled?'':' · disabled'}</small></b><small>${esc(e.description||'')}</small>`+
  (e.updateAvailable?`<small>Update available: v${esc(e.latestSeen)} — install the new file to upgrade.</small>`:'')+
  (e.background?`<small>Background worker declared, not run.</small>`:'')+
  `</div></div><div class="row" style="flex-wrap:wrap">`+
  (e.hasPopup?`<button class="act" data-send="ext-popup|${esc(e.id)}">Toolbar popup</button>`:'')+
  (e.hasOptions?`<button class="act" data-send="ext-options|${esc(e.id)}">Options</button>`:'')+
  `<button class="act" data-send="ext-toggle|${esc(e.id)}">${e.enabled?'Disable':'Enable'}</button>`+
  `<button class="act" data-send="ext-site|${esc(e.id)}">${e.siteOff?'On for this site':'Off for this site'}</button>`+
  `<button class="act" data-send="ext-private|${esc(e.id)}">Private: ${e.privateAllowed?'allowed':'off'}</button>`+
  `<button class="act" data-send="ext-update|${esc(e.id)}">Check updates</button>`+
  `<button class="act" data-send="ext-remove|${esc(e.id)}">${icon('trash','ic sm')}Remove</button></div>`).join('')
  ||'<p>No extensions installed yet.</p>';
}
function renderLibrary(s){
 const q=(document.getElementById('libSearch')?.value||'').toLowerCase();
 const marks=(s.bookmarks||[]).filter(b=>!q||(b.title+' '+b.url+' '+b.folder).toLowerCase().includes(q));
 document.getElementById('bookmarkList').innerHTML=marks.length?marks.map(b=>
  `<div class="entry"><div><b>${icon('bookmark','ic sm')}${esc(b.title)}</b><small>${esc(b.folder)} · ${esc(b.url)}</small></div>`+
  `<button data-send="navigate|${esc(b.url)}">Open</button>`+
  `<button data-bm-move="${esc(enc(b.id))}">Move</button>`+
  `<button class="del" data-send="lib-bookmark-delete|${esc(enc(b.id))}">${icon('trash','ic sm')}</button></div>`).join('')
  :'<p>No bookmarks yet — tap the star.</p>';
 const hist=(s.history||[]).filter(x=>!q||(x.title+' '+x.url).toLowerCase().includes(q));
 document.getElementById('historyList').innerHTML=hist.length?hist.slice(0,30).map(x=>
  `<div class="entry"><div><b>${icon('history','ic sm')}${esc(x.title)}</b><small>${esc(x.url)} · ${x.count} visit(s)</small></div>`+
  `<button data-send="navigate|${esc(x.url)}">Open</button></div>`).join('')
  :'<p>No history yet.</p>';
 document.getElementById('libMsg').textContent=s.libMsg||'';
 document.getElementById('syncMsg').textContent=s.syncMsg||'';
 const ps=document.getElementById('pinStatus');if(ps)ps.textContent='Uninstall PIN: '+(s.pinSet?'ON — uninstall will ask for it':'off (default)');
 const pm=document.getElementById('pinMsg');if(pm)pm.textContent=s.pinMsg||'';
 const star=document.getElementById('starBtn');
 if(star){star.style.color=s.bookmarked?'var(--violet)':'';star.title=s.isPrivate?'Private tab — bookmarking is your choice, history is never kept':'Bookmark this page'}
 const sug=document.getElementById('suggest');
 if(sug){const list=s.suggestions||[];
  sug.style.display=list.length&&document.activeElement===urlEl?'block':'none';
  window._sug=list;
  sug.innerHTML=list.map((x,i)=>`<button class="sug" data-sug="${i}">${icon(x.kind==='bookmark'?'bookmark':x.kind==='history'?'history':'search','ic sm')}<span><b>${esc(x.title)}</b><small>${esc(x.kind==='search'?'web search':x.kind==='web-suggestion'?'web suggestion — sent as you typed':x.url+' · '+x.kind)}</small></span></button>`).join('')}}
function hideUpdate(){document.getElementById('update').classList.remove('on')}
window.mewpawUpdate=()=>{const v=document.getElementById('updateVideo');if(v&&!v.getAttribute('src')&&v.dataset.src){v.src=v.dataset.src;v.play().catch(()=>{});}document.getElementById('update').classList.add('on')};
const _themeNames={'obsidian-gold':'Obsidian Gold','brushed-titanium':'Brushed Titanium','porcelain-pearl':'Porcelain Pearl','emerald-vault':'Emerald Vault'};
const _layoutNames={horizontal:'Horizontal',vertical:'Vertical Only',hybrid:'Hybrid'};
function isInternalUrl(u){if(!u)return true;const x=String(u).trim();return x==='about:blank'||x.startsWith('mewpaw://')||(x.startsWith('file://')&&/\/(start|ui|interstitial|agent-demo|fingerprint-test|leak-test|demo)\.html([?#]|$)/i.test(x));}
function renderTabs(s){
 const list=s.tabs||[];
 const tabs=document.getElementById('tabs');
 if(tabs){
  tabs.innerHTML=list.map((t,i)=>`<div class="tab cont cont-${esc(t.contColor||'violet')} ${i===s.active?'active':''}" title="${t.isPrivate?'Private tab':esc(t.container||'personal')+' container'}" data-send="tab|${i}"><span class="contDot"></span><span class="contIc">${icon(t.isPrivate?'private':(t.contIcon||'paw'),'ic sm')}</span><span>${t.sleeping?'Sleeping · ':''}${t.pinned?'Pinned · ':''}${t.isPrivate?'Private · ':''}${esc(t.title||t.host||'New tab')}</span><button class="x" title="Close tab" data-stop="1" data-send="closetab|${i}">${icon('x','ic sm')}</button></div>`).join('')
   +` <button id="newtab" title="New tab" data-send="newtab">${icon('plus')}</button>`;
 }
 const rail=document.getElementById('railTabs');
 if(rail){
  rail.innerHTML=list.map((t,i)=>`<div class="railTab cont cont-${esc(t.contColor||'violet')} ${i===s.active?'active':''}" title="${t.isPrivate?'Private tab':esc(t.container||'personal')+' container'}" data-send="tab|${i}"><span class="contDot"></span><span class="contIc">${icon(t.isPrivate?'private':(t.contIcon||'paw'),'ic sm')}</span><span class="railTitle">${t.sleeping?'Sleeping · ':''}${t.pinned?'Pinned · ':''}${t.isPrivate?'Private · ':''}${esc(t.title||t.host||'New tab')}</span><button class="x" title="Close tab" data-stop="1" data-send="closetab|${i}">${icon('x','ic sm')}</button></div>`).join('');
 }
 const ws=document.getElementById('railWorkspaces');
 if(ws){
  const conts=s.containers&&s.containers.length?s.containers:[{id:'personal',name:'Personal',color:'violet'},{id:'work',name:'Work',color:'blue'},{id:'banking',name:'Banking',color:'green'}];
  ws.innerHTML=conts.map(c=>`<button class="wsChip cont cont-${esc(c.color||'violet')}${s.activeContainer===c.id?' on':''}" data-send="cont-newtab|${esc(c.id)}"><i></i>${esc(c.name)}</button>`).join('');
 }
}
window.mewpawState=s=>{if(s&&s.locale&&window.MewPawI18n&&window.MewPawI18n.current().code!==s.locale)applyLocale(s.locale);
 const theme=_themeNames[s.theme]?s.theme:'obsidian-gold';
 document.documentElement.dataset.theme=theme;
 document.querySelectorAll('.dots button').forEach(b=>b.classList.toggle('on',b.dataset.t===theme));
 const rawUrl=s.url||'';
 const internal=isInternalUrl(rawUrl);
 const ib=document.getElementById('internalBadge');
 if(ib)ib.style.display=internal?'inline-flex':'none';
 if(document.activeElement!==urlEl)urlEl.value=internal?'':rawUrl;
 document.getElementById('pillScore').textContent=s.score;
 renderTabs(s);
 const stShield=document.getElementById('statusShield');
 if(stShield)stShield.textContent='PawShield '+(s.score!=null?s.score+'/100':'Active')+(s.blocked?' · '+s.blocked+' blocked':'');
 const pf=s.perf||{};const pp=document.getElementById('perfPill');
 if(pp)pp.textContent='Performance · '+(pf.processes||0)+' processes · ~'+(pf.ramMb||0)+' MB'+(pf.sleeping?' · '+pf.sleeping+' sleeping, ~'+pf.savedMb+' MB saved':'')+(pf.lite?' · Lite on':'');
 const ps=document.getElementById('perfSummary');
 if(ps)ps.textContent='MewPaw Performance: '+(pf.processes||0)+' active processes · ~'+(pf.ramMb||0)+' MB RAM (estimate) · '+(pf.sleeping||0)+' sleeping tabs saving ~'+(pf.savedMb||0)+' MB · Lite '+(pf.lite?'on for this site':'off')+' · '+(pf.liteBlocked||0)+' heavy requests blocked';
 const lg=document.getElementById('liteGlobalBtn');if(lg)lg.textContent='Lite Mode: '+(['Auto (slow/metered)','On','Off'][pf.liteMode||0]);
 const mb=document.getElementById('meteredBtn');if(mb)mb.textContent='Metered: '+(pf.metered?'on':'off');
 const pm=document.getElementById('perfMsg');if(pm)pm.textContent=pf.msg||'';
 const stUrl=document.getElementById('statusUrl');
 if(stUrl)stUrl.textContent=internal?'MewPaw Start Page':rawUrl;
 const stTheme=document.getElementById('statusTheme');
 if(stTheme)stTheme.textContent=_themeNames[theme]||'Obsidian Gold';
 document.getElementById('host').textContent=s.host||'—';
 document.getElementById('score').textContent=s.score;
 document.getElementById('ring').style.strokeDashoffset=283-(283*s.score/100);
 document.getElementById('blocked').textContent=s.blocked;
 document.getElementById('allowed').textContent=s.allowed;
 document.getElementById('verdict').textContent=s.verdict+(s.host?' · '+s.host:'');
 const mx=Math.max(1,s.analytics,s.advertising,s.third);
 for(const[k,v]of[['Analytics',s.analytics],['Advertising',s.advertising],['Third',s.third]]){
   document.getElementById('n'+k).textContent=v;
   document.getElementById('b'+k).style.width=(v/mx*100)+'%';}
 const tb=document.getElementById('toggleBtn');
 tb.innerHTML=icon(s.tracking?'shield':'alert','ic sm')+(s.tracking?' Tracking protection ON for this site — tap to turn off':' Tracking protection OFF for this site — tap to turn on');
 tb.classList.toggle('off',!s.tracking);
 document.getElementById('cookies').textContent=s.tracking?'Protected':'Off';
 document.getElementById('finger').textContent=s.tracking?(s.fpLevel||'standard'):'Off';const fp=document.getElementById('fpStatus');if(fp)fp.textContent='Level for this site: '+(s.fpLevel||'standard')+' · everywhere: '+(s.fpGlobal||'standard')+(s.fpJsOff?' · JavaScript OFF':'');const fm=document.getElementById('fpMsg');if(fm)fm.textContent=s.fpMsg||'';const fj=document.getElementById('fpJsBtn');if(fj)fj.textContent=s.fpJsOff?'JavaScript back on for this site':'JavaScript off for this site';
 document.getElementById('toast').textContent=s.toast||'';
 const st=document.getElementById('shellToast');
 if(st){st.textContent=s.toast||'';st.classList.toggle('on',!!s.toast)}
 const sbStatus=document.getElementById('statusUrl');
 if(s.toast&&sbStatus&&panel==='top'&&!s.findOpen)sbStatus.dataset.toast=s.toast;
 const tp=document.getElementById('toolPanel');
 tp.classList.toggle('on',!!s.toolTitle);
 document.getElementById('toolTitle').textContent=s.toolTitle||'';
 document.getElementById('toolBody').textContent=s.toolBody||'';
 document.getElementById('domainAge').textContent=s.domainAge||'';
 document.getElementById('filterBtn').innerHTML=icon('shield','ic sm')+' Filter list: '+(s.filterRules||0)+' rules ('+(s.filterSource||'starter')+') — check for updates';
 window._vaultExists=s.vaultExists;
 document.getElementById('vaultMainBtn').textContent=s.vaultExists?'Unlock vault':'Create vault';
 document.getElementById('vaultLocked').style.display=s.vaultUnlocked?'none':'block';
 document.getElementById('vaultOpen').style.display=s.vaultUnlocked?'block':'none';
 document.getElementById('vaultStatus').textContent=s.vaultUnlocked?'Vault unlocked. Fill needs your tap per entry.':(s.vaultExists?'Vault locked.':'No vault yet — choose a strong password. Forgotten password = vault cannot be opened.');
 document.getElementById('vaultMsg').textContent=s.vaultMsg||'';
 if(s.generated)document.getElementById('ePass').value=s.generated;
 _entries=s.vaultEntries||[]; if(s.vaultUnlocked)renderVault();
 if(s.passkeyStatus)document.getElementById('passkeyStatus').textContent=s.passkeyStatus;
 document.getElementById('sandboxStatus').textContent=s.sandbox||'Process sandbox: unknown';
  document.getElementById('updateStatus').textContent=(s.updateMsg||'Signed updates only.')+' Current version '+(s.version||'');
 const up=document.getElementById('update');
 up.classList.toggle('on',!!s.updateAvailable&&panel==='panel');
 if(s.updateAvailable){document.getElementById('updateTitle').textContent='MewPaw '+s.updateVersion+' ready';
  document.getElementById('updateText').textContent=(s.updateNotes||'')+' Signature verified. Update downloads, verifies hash, and stages it — nothing installs silently.';
  const v=document.getElementById('updateVideo'); if(v.paused)v.play().catch(()=>{})}
 if(s.panelMode)document.body.dataset.mode=s.panelMode;
 if(s.toolsView)document.body.dataset.toolsView=s.toolsView;
 if(s.settingsSection&&window.showSettingsSection)window.showSettingsSection(s.settingsSection);
 const mv=document.getElementById('menuVersion');if(mv)mv.textContent=s.version||'0.2.2';
 const mu=document.getElementById('menuUpdate');if(mu)mu.textContent=s.updateAvailable?('Update '+s.updateVersion+' ready'):'Up to date';
 const ud=document.getElementById('menuUpdateDot');if(ud)ud.classList.toggle('on',!!s.updateAvailable);
 const tr=document.getElementById('trackingToggle');if(tr)tr.setAttribute('aria-checked',s.tracking?'true':'false');
 const so=document.getElementById('soundsToggle');if(so)so.setAttribute('aria-checked',s.muted?'false':'true');
 document.querySelectorAll('[data-doh-pick]').forEach(b=>b.setAttribute('aria-selected',b.dataset.dohPick===(s.dohProvider||'cloudflare')?'true':'false'));
 const dc=document.getElementById('dohCustom');if(dc&&document.activeElement!==dc)dc.value=s.dohCustom||'';
 const dst=document.getElementById('dohStrictToggle');if(dst)dst.setAttribute('aria-checked',(s.dohMode==='strict'||s.dohMode==='secure')?'true':'false');
 const ds=document.getElementById('dohStatus');if(ds)ds.textContent=(s.dohProvider==='system'||s.doh===false)?'Encrypted DNS is off (system resolver). Restart MewPaw after changing this.':'Encrypted DNS: '+(s.dohProvider||'cloudflare')+' ('+((s.dohMode==='strict'||s.dohMode==='secure')?'strict DNS-over-HTTPS, no plaintext fallback':'automatic DNS-over-HTTPS')+'). Restart MewPaw after changing this.';
 const pp2=document.getElementById('permPrompt');if(pp2){pp2.classList.toggle('open',!!s.permPrompt);if(s.permPrompt){document.getElementById('permTitle').textContent='Allow '+s.permPrompt.label+'?';document.getElementById('permText').textContent=s.permPrompt.origin+' requests '+s.permPrompt.label+' access'+(s.permPrompt.isPrivate?' in this private tab. Remembering lasts only for this private session.':' inside the '+s.permPrompt.container+' container only.');document.getElementById('permAllowBtn').textContent=s.permPrompt.isPrivate?'Allow for session':'Remember for container';if(panel==='top')shellHeight(560)}}
 const hp=document.getElementById('httpsPrompt');if(hp){hp.classList.toggle('open',!!s.httpsPrompt&&!s.permPrompt);if(s.httpsPrompt){document.getElementById('httpsText').textContent='MewPaw upgraded '+s.httpsPrompt.host+' to HTTPS, but the secure connection failed. This may be a legacy HTTP-only site. Continuing sends this site over plain HTTP.';if(panel==='top')shellHeight(560)}}
 const prp=document.getElementById('protoPrompt');if(prp){prp.classList.toggle('open',!!s.protoPrompt&&!s.permPrompt&&!s.httpsPrompt);if(s.protoPrompt){document.getElementById('protoText').textContent='This page wants to open '+s.protoPrompt.url+' in another app. MewPaw will not launch it unless you confirm.';if(panel==='top')shellHeight(560)}}
 const jb=document.getElementById('jitlessBtn');if(jb)jb.textContent=s.jitless?'On (restart to apply)':'Off';
 const js=document.getElementById('jitlessStatus');if(js)js.textContent=s.jitless?'JIT-restricted mode is on for the next restart. CEF applies --jitless to the whole browser process, including Emerald Vault and Disposable Sandbox tabs.':'JIT-restricted mode applies --jitless to the whole browser process on restart. CEF has no per-tab JIT switch, so Emerald Vault and Disposable Sandbox tabs inherit this process setting.';
 const psl=document.getElementById('permSavedList');if(psl){const rows=s.permSaved||[];psl.innerHTML=rows.length?rows.map(r=>`<div class="siteRow"><span>${esc(r.origin)} · ${esc(r.kind)} · ${esc(r.container)}</span><b>${esc(r.decision)}</b><button class="mp-btn" data-perm-forget="${esc(r.container)}|${encodeURIComponent(r.origin)}">Forget</button></div>`).join(''):'<p style="color:var(--mp-text-muted);font-size:12.5px">No remembered site permissions yet.</p>'}
 const sb2=document.getElementById('sandboxStatus2');if(sb2&&s.sandbox)sb2.textContent=s.sandbox;
 const scc=document.getElementById('siteClearConfirm');if(scc){scc.classList.toggle('on',s.shredPending==='site');const tx=document.getElementById('siteClearText');if(tx&&s.contMsg&&s.shredPending==='site')tx.textContent=s.contMsg}
 const fb=document.getElementById('findBar');if(fb)fb.classList.toggle('on',!!s.findOpen);
 const fc=document.getElementById('findCount');if(fc)fc.textContent=(s.findActive||0)+'/'+(s.findCount||0);
 const fi=document.getElementById('findInput');if(fi&&s.findQuery!=null&&document.activeElement!==fi)fi.value=s.findQuery;
 const pjs=document.getElementById('permJsBtn');if(pjs)pjs.textContent=s.fpJsOff?'JavaScript back on for this site':'JavaScript off for this site';
 const pps=document.getElementById('permPasskeyStatus');if(pps&&s.passkeyStatus)pps.textContent=s.passkeyStatus;
 const th=document.getElementById('toolsHeadTitle');if(th)th.textContent=s.toolsView==='library'?'History and library':s.toolsView==='report'?'Report a problem':(s.toolTitle||'Tools');
 const ph=document.getElementById('popHost');if(ph)ph.textContent=s.host||'This site';
 const pb=document.getElementById('popBlocked');if(pb)pb.textContent=s.blocked||0;
 const ps2=document.getElementById('popScore');if(ps2)ps2.textContent=s.score!=null?s.score:'–';
 const pr=document.getElementById('popRules');if(pr)pr.textContent=s.filterRules||0;
 const pt=document.getElementById('popTracking');if(pt)pt.textContent=s.tracking?'On':'Off';
 window._shieldReport='PawShield report\nSite: '+(s.host||'-')+'\nScore: '+s.score+'/100\nTrackers blocked: '+(s.blocked||0)+'\nFilter rules: '+(s.filterRules||0)+'\nTracking protection: '+(s.tracking?'on':'off');
 renderDownloads(s); renderLibrary(s); renderSearch(s); renderContainers(s);renderExtensions(s);
 if(s.a11y)renderA11y(s.a11y); if(s.study)renderStudy(s.study); if(s.doc)renderDoc(s.doc); if(s.dev)renderDev(s.dev);
 if(s.pro){const pl=document.getElementById('popLink');if(pl)pl.textContent=s.pro.linkLabel||'Hover a link';
 const pc=document.getElementById('popCookie');if(pc)pc.textContent=s.pro.cookieRejected||0;
 const pm=document.getElementById('proMsg');if(pm)pm.textContent=s.pro.msg||'';
 const pm2=document.getElementById('proMsg2');if(pm2)pm2.textContent=s.pro.msg||'';
 const rt=document.getElementById('rejectToggle');if(rt)rt.setAttribute('aria-checked',s.pro.rejectAll?'true':'false');
 document.querySelectorAll('[data-perm-min]').forEach(b=>b.setAttribute('aria-selected',String(+b.dataset.permMin===s.pro.permMinutes)));
 window._cleanUrl=s.pro.cleanUrl||'';}
 const ag=s.agent||{};
 document.getElementById('agentStatus').textContent=ag.status||'';
 document.getElementById('agentMsg').textContent=ag.msg||'';
 const ep=document.getElementById('agentEndpoint');
 if(document.activeElement!==ep&&ag.endpoint)ep.value=ag.endpoint;
 const al=document.getElementById('agentAllow');
 if(document.activeElement!==al&&ag.allowlist)al.value=ag.allowlist;
 document.getElementById('agentPending').style.display=ag.pending?'block':'none';
 document.getElementById('agentPendingText').textContent=ag.pendingText||'';
 document.getElementById('agentKill').textContent=ag.kill?'Kill switch ON — tap to re-enable':'Kill switch';
 document.getElementById('agentAudit').innerHTML=(ag.audit||[]).map(e=>
  `<div>#${e.seq} ${esc(e.tool)} → <b>${esc(e.verdict)}</b> ${esc(e.target||'')}</div>`).join('')||'<div>No agent actions yet.</div>';
 const rp=s.report||{};
 if(rp.previewSeq!==window._reportPreviewSeq){window._reportPreviewSeq=rp.previewSeq;if(rp.preview)document.getElementById('reportPreview').value=rp.preview;['reportSite','reportShot','reportConsent'].forEach(id=>document.getElementById(id).checked=false);reportGate()}
 document.getElementById('reportMsg').textContent=rp.msg||'';
 document.getElementById('reportHost').textContent=s.host||'no site open';
 document.getElementById('reportShotPath').textContent=rp.screenshotPath?('Screenshot PNG: '+rp.screenshotPath+' - attach it yourself on the form.'):'';
 document.getElementById('reportDirectBtn').style.display=rp.directAvailable?'block':'none';
 document.getElementById('reportDirectNote').style.display=rp.directAvailable?'block':'none';
 if(rp.preparedSeq&&rp.preparedSeq!==window._reportPreparedSeq){window._reportPreparedSeq=rp.preparedSeq;const ta=document.getElementById('reportPrepared');ta.style.display='block';ta.value=rp.prepared||'';copyPreparedReport(ta)}
 document.getElementById('muteBtn').innerHTML=icon(s.muted?'mute':'sound','ic sm')+(s.muted?' Sounds off — tap to unmute':' Sounds on — tap to mute');
};
send('ready|'+(reducedMotion()?'reduced':'motion'));




document.addEventListener('click',e=>{
 const el=e.target.closest('[data-call],[data-send],[data-copy],[data-mirror],[data-fresh],[data-cap],[data-sug],[data-bm-move],[data-perm-min],[data-proxy-save],[data-lock-set],[data-lock-unlock]');
 if(!el)return;
 if(el.dataset.stop)e.stopPropagation();
 if(el.dataset.call!==undefined){const f={vaultSend,syncSend,reportSend,vaultMain,vaultAdd,libBookmark,contAdd,extInstall,searchToggleSuggest,searchToggleMyweb,searchCustomSave,pinSet,pinRemove,backupPlain,backupEnc,reportCopy,videoToggle:()=>send(window._videoPopup?'video-off-global':'video-on')}[el.dataset.call];if(f)f(el.dataset.arg);return;}
 if(el.dataset.send!==undefined){send(el.dataset.send);return;}
 if(el.dataset.copy!==undefined){copyText(el.dataset.copy,el.dataset.copyLabel||'Text',el);return;}
 if(el.dataset.mirror!==undefined){dlMirror(el.dataset.mirror);return;}
 if(el.dataset.fresh!==undefined){dlRefreshLink(el.dataset.fresh);return;}
 if(el.dataset.cap!==undefined){dlCap(el.dataset.cap);return;}
 if(el.dataset.sug!==undefined){const it=(window._sug||[])[Number(el.dataset.sug)];if(it)send('navigate|'+it.url);return;}
 if(el.dataset.bmMove!==undefined){send('lib-bookmark-move|'+el.dataset.bmMove+'|'+enc(document.getElementById('libFolder')?.value||'Bookmarks'));return;}
 if(el.dataset.permMin!==undefined){send('pro-perm-minutes|'+el.dataset.permMin);return;}
 if(el.dataset.proxySave!==undefined){const i=document.getElementById('proxy-'+el.dataset.proxySave);send('pro-proxy|'+enc(el.dataset.proxySave)+'|'+enc(i?i.value.trim():''));return;}
 if(el.dataset.lockSet!==undefined){const i=document.getElementById('lock-'+el.dataset.lockSet);send('pro-lock-set|'+enc(el.dataset.lockSet)+'|'+enc(i?i.value:''));if(i)i.value='';return;}
 if(el.dataset.lockUnlock!==undefined){const i=document.getElementById('lock-'+el.dataset.lockUnlock);send('pro-lock-unlock|'+enc(el.dataset.lockUnlock)+'|'+enc(i?i.value:''));if(i)i.value='';return;}
});
document.querySelectorAll('.dots button,[data-theme-btn]').forEach(b=>b.addEventListener('click',()=>send('theme|'+(b.dataset.t||b.dataset.themeBtn))));
['copyCleanUrl','copyCleanUrl2'].forEach(id=>{const b=document.getElementById(id);if(b)b.addEventListener('click',()=>{send('pro-clean-url');setTimeout(()=>{const u=window._cleanUrl||document.getElementById('url')?.value||'';const clean=u.replace(/([?&])(utm_[^=&]*|fbclid|gclid|dclid|msclkid|mc_cid|mc_eid|igshid)=[^&]*&?/g,'$1').replace(/[?&]$/,'');copyText(clean,'Clean URL',b)},350)})});
const _cu=document.getElementById('copyUrl');if(_cu)_cu.addEventListener('click',()=>{const u=document.getElementById('url');if(u&&u.value){const done=()=>flashCopied(_cu,'Copy URL');if(navigator.clipboard&&navigator.clipboard.writeText)navigator.clipboard.writeText(u.value).then(done).catch(()=>fallbackCopy(u.value,done));else fallbackCopy(u.value,done);}});
const _tl=document.getElementById('tabLayout');
function applyTabLayout(v){
 const mode=(v==='vertical'||v==='hybrid')?v:'horizontal';
 document.body.dataset.tabLayout=mode;
 document.body.dataset.railCollapsed='false';
 try{localStorage.setItem('mp-tab-layout',mode)}catch(e){}
 if(_tl)_tl.value=mode;
 const sl=document.getElementById('statusLayout');
 if(sl)sl.textContent=_layoutNames[mode]||'Horizontal';
 const tip=document.getElementById('railTip');
 if(tip){let dismissed=false;try{dismissed=!!localStorage.getItem('mp-rail-tip')}catch(e){}tip.style.display=(mode==='vertical'||mode==='hybrid')&&!dismissed?'block':'none';}
}
function toggleRail(){
 const cur=document.body.dataset.tabLayout||'horizontal';
 if(cur==='horizontal'){applyTabLayout('vertical');return;}
 if(cur==='hybrid'){const col=document.body.dataset.railCollapsed==='true';document.body.dataset.railCollapsed=col?'false':'true';return;}
 applyTabLayout('horizontal');
}
applyTabLayout((()=>{try{return localStorage.getItem('mp-tab-layout')||'horizontal'}catch(e){return 'horizontal'}})());
if(_tl)_tl.addEventListener('change',()=>applyTabLayout(_tl.value));
window.addEventListener('storage',e=>{if(e.key==='mp-tab-layout'&&e.newValue)applyTabLayout(e.newValue);});
const _rt=document.getElementById('railTipOk');if(_rt)_rt.addEventListener('click',()=>{try{localStorage.setItem('mp-rail-tip','1')}catch(e){}document.getElementById('railTip').style.display='none';});
const _rb=document.getElementById('railToggleBtn');if(_rb)_rb.addEventListener('click',toggleRail);
const _rc=document.getElementById('railCollapseBtn');if(_rc)_rc.addEventListener('click',toggleRail);
document.addEventListener('keydown',e=>{if(e.ctrlKey&&!e.shiftKey&&(e.key==='b'||e.key==='B')){e.preventDefault();toggleRail();}});

// PAW-02 panels/menu/popover/settings wiring
document.body.dataset.mode=q.get('mode')||document.body.dataset.mode||'shield';

// PAW-09 accessibility + Smart Listen (offline OS voices)
const _a11yNames=['WCAG AAA high contrast','Colour-blind filters + shape badges','Text-reflow zoom to 400%','Offline read-aloud, word highlight','Cursor magnifier + screen-reader landmarks','Offline live captions','Visual sound and alert cues','Mono audio + voice clarity','Keyboard-only link hinting','Enlarged easy-hit targets','Dwell-click + single-key shortcuts','Local hands-free voice commands','Switch-access auto-scanning','Guided reading ruler + line mask','Dyslexia + eye-fatigue font kit','Calm Web sensory mode','Active-field focus + timeout protection','Photosensitive flash guard','Strict zero-motion','Portable accessibility presets'];
const _ag=document.getElementById('a11yGrid');
if(_ag)_ag.innerHTML=_a11yNames.map((n,i)=>'<div class="setRow"><span>'+(i+1)+'. '+n+'</span><button class="mp-toggle" role="switch" aria-checked="false" aria-label="'+n+'" data-a11y-toggle="'+i+'"></button></div>').join('');
let _listen={paras:[],idx:0,rate:1,lang:'auto',playing:false};
function listenParas(){const t=document.getElementById('listenText');return (t?t.value:'').split(/\n\s*\n/).map(x=>x.trim()).filter(Boolean)}
function listenShow(word){const now=document.getElementById('listenNow');if(!now)return;
 const para=_listen.paras[_listen.idx]||'Press Read main content.';
 if(word==null){now.textContent=para;return}
 const words=para.split(/\s+/);now.innerHTML=words.map((w,i)=>i===word?'<mark>'+esc(w)+'</mark>':esc(w)).join(' ')}
function listenSpeak(from){
 if(!('speechSynthesis' in window)){const m=document.getElementById('listenMsg');if(m)m.textContent='No speech engine in this build. Install your OS voice pack, then reopen Smart Listen.';return}
 _listen.paras=listenParas();if(!_listen.paras.length){send('listen-read');return}
 _listen.idx=Math.max(0,Math.min(from||0,_listen.paras.length-1));
 speechSynthesis.cancel();_listen.playing=true;
 const speakNext=()=>{if(_listen.idx>=_listen.paras.length){_listen.playing=false;listenShow(null);return}
  const para=_listen.paras[_listen.idx];listenShow(0);
  const cap=document.getElementById('captionBar');
  if(document.body.classList.contains('a11y-captions')&&cap){cap.textContent=para.slice(0,140);cap.classList.add('on')}
  const u=new SpeechSynthesisUtterance(para);u.rate=_listen.rate;
  if(_listen.lang&&_listen.lang!=='auto')u.lang=_listen.lang;
  const v=speechSynthesis.getVoices().find(x=>u.lang&&x.lang&&x.lang.toLowerCase().startsWith(u.lang.toLowerCase()));
  if(v)u.voice=v;
  u.onboundary=e=>{if(e.charIndex!=null)listenShow(para.slice(0,e.charIndex).split(/\s+/).length-1)};
  u.onend=()=>{if(_listen.playing){_listen.idx++;speakNext()}};
  speechSynthesis.speak(u)};
 speakNext()}
function renderA11y(a){window._a11y=a;
 document.querySelectorAll('[data-a11y-toggle]').forEach(b=>b.setAttribute('aria-checked',((a.on>>(+b.dataset.a11yToggle))&1)?'true':'false'));
 document.querySelectorAll('[data-a11y-zoom]').forEach(b=>b.setAttribute('aria-selected',String(+b.dataset.a11yZoom===a.zoom)));
 document.querySelectorAll('[data-a11y-filter]').forEach(b=>b.setAttribute('aria-selected',String(+b.dataset.a11yFilter===a.filter)));
 document.querySelectorAll('[data-listen-excl]').forEach(b=>b.setAttribute('aria-pressed',String(!!(a.excl&(+b.dataset.listenExcl)))));
 document.querySelectorAll('[data-listen-rate]').forEach(b=>b.setAttribute('aria-selected',String(parseFloat(b.dataset.listenRate)===a.rate)));
 document.querySelectorAll('[data-listen-lang]').forEach(b=>b.setAttribute('aria-selected',String(b.dataset.listenLang===a.lang)));
 _listen.rate=a.rate||1;_listen.lang=a.lang||'auto';
 const lt=document.getElementById('listenText');
 if(lt&&a.text&&document.activeElement!==lt&&lt.value!==a.text){lt.value=a.text;_listen.paras=listenParas();listenShow(null)}
 const lm=document.getElementById('listenMsg');if(lm&&a.msg)lm.textContent=a.msg;
 const am=document.getElementById('a11yMsg');if(am&&a.msg)am.textContent=a.msg;
 document.body.classList.toggle('a11y-contrast',!!(a.on&1));
 document.body.classList.toggle('a11y-targets',!!(a.on&(1<<9)));
 document.body.classList.toggle('a11y-dyslexia',!!(a.on&(1<<14)));
 document.body.classList.toggle('a11y-calm',!!(a.on&(1<<15)));
 document.body.classList.toggle('a11y-motion',!!(a.on&(1<<18)));
 document.body.classList.toggle('a11y-captions',!!(a.on&(1<<5)));
 const vc=document.getElementById('visualCue');
 if(vc&&(a.on&(1<<6))&&a.msg){vc.textContent='Alert: '+a.msg;vc.classList.add('on')}else if(vc)vc.classList.remove('on');
 if(a.overview&&window._listenOverview!==a.overview){window._listenOverview=a.overview;
  const lt2=document.getElementById('listenText');if(lt2&&document.body.dataset.mode==='listen'&&a.text){/* overview queued first on demand */}}
}
document.addEventListener('click',e=>{
 const t=e.target.closest('[data-a11y-toggle]');if(t){send('a11y-toggle|'+t.dataset.a11yToggle);return}
 const pr=e.target.closest('[data-a11y-preset]');if(pr){send('a11y-preset|'+pr.dataset.a11yPreset);return}
 const z=e.target.closest('[data-a11y-zoom]');if(z){send('a11y-zoom|'+z.dataset.a11yZoom);return}
 const f=e.target.closest('[data-a11y-filter]');if(f){send('a11y-filter|'+f.dataset.a11yFilter);return}
 const ex=e.target.closest('[data-listen-excl]');if(ex){send('listen-exclude|'+ex.dataset.listenExcl);return}
 const r=e.target.closest('[data-listen-rate]');if(r){send('listen-rate|'+r.dataset.listenRate);return}
 const l=e.target.closest('[data-listen-lang]');if(l){send('listen-lang|'+l.dataset.listenLang);return}
});

function renderDev(d){window._dev=d;const m=document.getElementById('devMsg');if(m&&d.msg)m.textContent=d.msg;
 const o=document.getElementById('devOut');if(o&&d.out&&document.activeElement!==o)o.value=d.out;
 document.querySelectorAll('[data-dev-net]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.devNet===(d.profile||'none')?'true':'false'))}
function renderDoc(d){window._doc=d;const m=document.getElementById('docMsg');if(m&&d.msg)m.textContent=d.msg;
 const ps=document.getElementById('printSummary');if(ps)ps.textContent=d.printSummary||'';
 const th=document.getElementById('pageThumbs');if(th&&th.childElementCount!==(d.pages||1)){
  th.innerHTML='';for(let i=1;i<=(d.pages||1);i++){const b=document.createElement('button');b.textContent='Page '+i;b.dataset.pageThumb=i;b.setAttribute('aria-pressed','true');th.appendChild(b)}}}
const DOC_MAX_FILE=32*1024*1024,DOC_MAX_ENTRY=16*1024*1024;
async function zipText(buf,part){
 if(buf.byteLength>DOC_MAX_FILE)throw new Error('document too large to preview (32 MB limit)');
 const v=new DataView(buf);let e=-1;
 for(let i=buf.byteLength-22,lo=Math.max(0,buf.byteLength-22-65536);i>=lo;i--){if(v.getUint32(i,true)===0x06054b50){e=i;break}}
 if(e<0)throw new Error('bad zip');let off=v.getUint32(e+16,true);const dec=new TextDecoder();
 for(let n=0;n<4096&&off+46<=buf.byteLength&&v.getUint32(off,true)===0x02014b50;n++){
  const method=v.getUint16(off+10,true),size=v.getUint32(off+20,true),usize=v.getUint32(off+24,true),nl=v.getUint16(off+28,true),el=v.getUint16(off+30,true),cl=v.getUint16(off+32,true),lo=v.getUint32(off+42,true);
  if(off+46+nl>buf.byteLength)throw new Error('bad zip');
  const name=dec.decode(new Uint8Array(buf,off+46,nl));
  if(name===part||(part.includes('slide')&&/^ppt\/slides\/slide\d+\.xml$/.test(name))){
   if(method!==0&&method!==8)throw new Error('unsupported zip compression');
   if(size>DOC_MAX_ENTRY||usize>DOC_MAX_ENTRY)throw new Error('document part too large to preview (16 MB limit)');
   if(lo+30>buf.byteLength)throw new Error('bad zip');
   const lnl=v.getUint16(lo+26,true),lel=v.getUint16(lo+28,true),start=lo+30+lnl+lel;
   if(start>buf.byteLength||size>buf.byteLength-start)throw new Error('bad zip');
   const data=new Uint8Array(buf,start,size);
   if(method===0)return dec.decode(data);
   const reader=new Blob([data]).stream().pipeThrough(new DecompressionStream('deflate-raw')).getReader();
   const chunks=[];let total=0;
   for(;;){const{done,value}=await reader.read();if(done)break;
    total+=value.byteLength;
    if(total>DOC_MAX_ENTRY){await reader.cancel();throw new Error('document part too large to preview (16 MB limit)')}
    chunks.push(value)}
   const out=new Uint8Array(total);let p=0;for(const c of chunks){out.set(c,p);p+=c.byteLength}
   return dec.decode(out)}
  off+=46+nl+el+cl}
 throw new Error('part missing')}
function xmlText(x){const d=new DOMParser().parseFromString(x,'text/xml');return [...d.querySelectorAll('t')].map(e=>e.textContent).join(' ')}
document.getElementById('docFile')?.addEventListener('change',async e=>{const f=e.target.files[0];if(!f)return;
 if(f.size>DOC_MAX_FILE){document.getElementById('docText').value='This document is too large to preview locally (32 MB limit).';return}
 const ext=f.name.split('.').pop().toLowerCase();let text='';
 try{ if(ext==='txt'||ext==='md')text=await f.text();
  else if(ext==='pdf'){text='PDF opened in tab for native viewing, highlight, notes, form fill and page tools.';send('doc-file|'+f.name)}
  else{const part=ext==='docx'?'word/document.xml':ext==='xlsx'?'xl/sharedStrings.xml':'ppt/slides/slide1.xml';
   text=xmlText(await zipText(await f.arrayBuffer(),part))}
 }catch(err){text='Could not read this document locally: '+err.message}
 const ta=document.getElementById('docText');ta.value=text.replace(/\s+/g,' ').trim();
 const heads=ta.value.split(/(?<=[.!?])\s+/).filter(x=>x.length<90).slice(0,12);
 document.getElementById('docOutline').textContent=heads.join(' · ')||'No outline headings found.';
 send('doc-pages|'+Math.max(1,Math.ceil(ta.value.length/3000)))});
document.getElementById('docCopy')?.addEventListener('click',e=>copyText(document.getElementById('docText').value.replace(/[ \t]+/g,' '),'Clean document text',e.currentTarget));
document.getElementById('docAnnotate')?.addEventListener('click',()=>send('doc-annotate|'+document.getElementById('docNotePage').value+'|'+document.getElementById('docNoteKind').value+'|'+document.getElementById('docNoteText').value));
document.getElementById('docExportNotes')?.addEventListener('click',e=>copyText((window._doc||{}).highlights||'','Highlights',e.currentTarget));
document.getElementById('docSign')?.addEventListener('click',()=>send('doc-signature|'+document.getElementById('docSignature').value));
document.getElementById('docSearch')?.addEventListener('input',e=>{const q=e.target.value.toLowerCase();const t=document.getElementById('docText').value.toLowerCase();document.getElementById('docMsg').textContent=q?((t.split(q).length-1)+' matches'):'Search document'});
document.getElementById('docPages')?.addEventListener('change',e=>send('doc-pages|'+e.target.value));
document.getElementById('printPages')?.addEventListener('change',e=>send('print-pages|'+e.target.value));
document.getElementById('printMargin')?.addEventListener('change',e=>send('print-margin|'+e.target.value));
document.getElementById('printWatermark')?.addEventListener('change',e=>send('print-watermark|'+e.target.value));
document.getElementById('printNup')?.addEventListener('change',e=>send('print-nup|'+e.target.value));
document.getElementById('printHardware')?.addEventListener('click',()=>send('print-hardware'));
document.getElementById('printPdf')?.addEventListener('click',()=>send('print-pdf|mewpaw-print.pdf'));
document.getElementById('docCleanPdf')?.addEventListener('click',()=>send('print-pdf|mewpaw-clean.pdf'));
document.addEventListener('click',e=>{const r=e.target.closest('[data-print-remove]');if(r){send('print-remove|'+r.dataset.printRemove);return}
 const t=e.target.closest('[data-print-toggle]');if(t){t.setAttribute('aria-pressed',t.getAttribute('aria-pressed')!=='true');send('print-toggle|'+t.dataset.printToggle);return}
 const th=e.target.closest('[data-page-thumb]');if(th){th.setAttribute('aria-pressed',th.getAttribute('aria-pressed')!=='true');
  const pages=[...document.querySelectorAll('[data-page-thumb][aria-pressed=true]')].map(b=>b.dataset.pageThumb).join(',');
  document.getElementById('printPages').value=pages;send('print-pages|'+pages)}});

document.getElementById('listenPlay')?.addEventListener('click',()=>listenSpeak(0));
document.getElementById('listenPause')?.addEventListener('click',()=>{if('speechSynthesis' in window){if(speechSynthesis.paused)speechSynthesis.resume();else speechSynthesis.pause()}});
document.getElementById('listenSkip')?.addEventListener('click',()=>{if('speechSynthesis' in window)speechSynthesis.cancel();listenSpeak(_listen.idx+1)});
document.getElementById('copyListen')?.addEventListener('click',e=>copyText(document.getElementById('listenText')?.value||'','Queued text',e.currentTarget));
document.getElementById('copyPreset')?.addEventListener('click',e=>{const a=window._a11y||{};copyText('MewPaw accessibility preset on='+(a.on||0)+' zoom='+(a.zoom||100)+' filter='+(a.filter||0),'Accessibility preset',e.currentTarget)});
document.addEventListener('click',e=>{const p=e.target.closest('[data-dev-port]');if(p){send('dev-port-open|'+p.dataset.devPort);return}
 const r=e.target.closest('[data-dev-role]');if(r){send('dev-role|'+r.dataset.devRole);return}
 const n=e.target.closest('[data-dev-net]');if(n){send('dev-net|'+n.dataset.devNet);return}});
document.getElementById('devJson')?.addEventListener('click',()=>send('dev-json|'+document.getElementById('devInput').value));
document.getElementById('devYaml')?.addEventListener('click',()=>send('dev-yaml|'+document.getElementById('devInput').value));
document.getElementById('devJwt')?.addEventListener('click',()=>send('dev-jwt|'+document.getElementById('devInput').value.trim()));
document.getElementById('devBug')?.addEventListener('click',()=>send('dev-bug|'+document.getElementById('devInput').value));
document.getElementById('copyDev')?.addEventListener('click',e=>copyText(document.getElementById('devOut')?.value||'','Developer output',e.currentTarget));
const _shortcuts=[['New tab','Ctrl+T'],['Close tab','Ctrl+W'],['Reopen closed tab','Ctrl+Shift+T'],['Focus address bar','Ctrl+L / Alt+D'],['Reload','Ctrl+R / F5'],['Download Vault','Ctrl+J'],['Bookmark','Ctrl+D'],['Settings','Ctrl+,'],['Find in page','Ctrl+F'],['Toggle tab rail','Ctrl+B'],['Next / previous tab','Ctrl+Tab / Ctrl+Shift+Tab'],['Jump to tab','Ctrl+1..9'],['Back / forward','Alt+Left / Alt+Right'],['New private tab','Ctrl+Shift+N'],['History','Ctrl+H'],['Smart Listen','Alt+R'],['Command palette','Ctrl+K'],['Student Suite','Ctrl+Shift+K'],['Offline Page Vault','Ctrl+Shift+A'],['Capture & Redact','Ctrl+Shift+X'],['Print Studio','Ctrl+P'],['Developer Suite','Ctrl+Shift+I'],['Quit','Ctrl+Q']];
const _sg=document.getElementById('shortcutGrid');if(_sg)_sg.innerHTML=_shortcuts.map(x=>`<span>${x[0]}</span><kbd>${x[1]}</kbd>`).join('');
function shellHeight(h){send('shell-height|'+h)}
function topShellHeight(){const findOn=document.getElementById('findBar')?.classList.contains('on');const toastOn=document.getElementById('shellToast')?.classList.contains('on');return 92+(findOn?52:0)+(toastOn?24:0)}
function closeOverlays(){document.getElementById('appMenu')?.classList.remove('open');document.getElementById('shieldPopover')?.classList.remove('open');document.getElementById('appMenuBtn')?.setAttribute('aria-expanded','false');window.scrollTo(0,0);if(panel==='top')shellHeight(topShellHeight())}
function openOverlay(id,h){const el=document.getElementById(id);const was=el.classList.contains('open');closeOverlays();if(!was){el.classList.add('open');if(panel==='top')shellHeight(h);const f=el.querySelector('.menuItem:not([disabled]),button');window.scrollTo(0,0);if(f)f.focus({preventScroll:true})}}
document.getElementById('appMenuBtn')?.addEventListener('click',()=>{openOverlay('appMenu',640);document.getElementById('appMenuBtn').setAttribute('aria-expanded',document.getElementById('appMenu').classList.contains('open'))});
document.getElementById('shieldPill')?.addEventListener('click',()=>openOverlay('shieldPopover',560));
document.addEventListener('keydown',e=>{
 const menu=document.getElementById('appMenu');
 if(e.key==='Escape'){if(document.getElementById('findBar')?.classList.contains('on')){closeFindBar();return}closeOverlays();return}
 if(menu&&menu.classList.contains('open')&&(e.key==='ArrowDown'||e.key==='ArrowUp')){
  e.preventDefault();const items=[...menu.querySelectorAll('.menuItem:not([disabled])')];
  let i=items.indexOf(document.activeElement);i=e.key==='ArrowDown'?(i+1)%items.length:(i-1+items.length)%items.length;items[i].focus({preventScroll:true});}
});
document.addEventListener('click',e=>{
 const ma=e.target.closest('[data-menu-action]');
 if(ma){closeOverlays();if(ma.dataset.menuAction==='rail')toggleRail();if(ma.dataset.menuAction==='shield')openOverlay('shieldPopover',560);return}
 if(e.target.closest('#appMenu .menuItem[data-send]'))closeOverlays();
 const seg=e.target.closest('[data-dl-seg]');
 if(seg){document.querySelectorAll('[data-dl-seg]').forEach(b=>b.setAttribute('aria-selected',b===seg));window._dlSeg=seg.dataset.dlSeg||'';const f=document.getElementById('dlFilter');if(f){f.value=window._dlSeg==='active'?'active':window._dlSeg;renderDownloads(window._state||{})}return}
 const nav=e.target.closest('[data-set-nav]');
 if(nav){showSettingsSection(nav.dataset.setNav);send('settings-open|'+nav.dataset.setNav);return}
 const dns=e.target.closest('[data-dns-toggle]');
 if(dns){const on=dns.getAttribute('aria-checked')!=='true';send('dns-doh|'+(on?'on':'off'));return}
 const dohPick=e.target.closest('[data-doh-pick]');if(dohPick){send('dns-doh|'+dohPick.dataset.dohPick);return}
 const dohMode=e.target.closest('[data-doh-mode],#dohStrictToggle');if(dohMode){const on=dohMode.getAttribute('aria-checked')!=='true';send('dns-doh-mode|'+(on?'strict':'automatic'));return}
 if(e.target.id==='dohCustomSave'){send('dns-custom|'+encodeURIComponent(document.getElementById('dohCustom').value.trim()));return}
 const pf=e.target.closest('[data-perm-forget]');if(pf){send('perm-forget|'+pf.dataset.permForget);return}
 const tp=e.target.closest('[data-theme-pick]');if(tp){send('theme|'+tp.dataset.themePick);return}
 const lp=e.target.closest('[data-layout-pick]');if(lp){document.querySelectorAll('[data-layout-pick]').forEach(b=>b.setAttribute('aria-selected',b===lp));applyTabLayout(lp.dataset.layoutPick);return}
});
document.getElementById('copyShieldReport')?.addEventListener('click',e=>{copyText(window._shieldReport||'PawShield report','Shield report',e.currentTarget);const m=document.getElementById('shieldCopyMsg');if(m)m.textContent='Copied shield report.'});
function showSettingsSection(name){
 const n=name||'appearance';
 document.body.dataset.setSection=n;
 document.querySelectorAll('[data-set-nav]').forEach(b=>b.setAttribute('aria-selected',b.dataset.setNav===n?'true':'false'));
}
function mountSettingsBoxes(){
 const put=(id,section)=>{const el=document.getElementById(id);const host=document.querySelector('.setSection[data-set-section="'+section+'"]');if(el&&host&&el.parentElement!==host)host.appendChild(el)};
 put('fingerprintBox','privacy');put('searchBox','privacy');put('extensionsBox','extensions');put('containersBox','containers');put('settingsBox','security');
}
function openFindBar(){
 const bar=document.getElementById('findBar');if(!bar)return;
 bar.classList.add('on');send('find-open');
 if(panel==='top')shellHeight(topShellHeight());
 const inp=document.getElementById('findInput');if(inp){inp.focus();inp.select()}
}
function closeFindBar(){
 const bar=document.getElementById('findBar');if(bar)bar.classList.remove('on');
 send('find-stop');
 if(panel==='top')shellHeight(topShellHeight());
}
window.openFindBar=openFindBar;
window.showSettingsSection=showSettingsSection;
mountSettingsBoxes();
showSettingsSection(q.get('section')||'appearance');
document.body.dataset.setSection=document.body.dataset.setSection||'appearance';
const _fi=document.getElementById('findInput');
if(_fi)_fi.addEventListener('input',()=>send('find|'+enc(_fi.value)));
if(_fi)_fi.addEventListener('keydown',e=>{if(e.key==='Enter'){e.preventDefault();send(e.shiftKey?'find-prev':'find-next')}if(e.key==='Escape'){e.preventDefault();closeFindBar()}});
document.getElementById('findNext')?.addEventListener('click',()=>send('find-next'));
document.getElementById('findPrev')?.addEventListener('click',()=>send('find-prev'));
document.getElementById('findClose')?.addEventListener('click',()=>closeFindBar());
document.addEventListener('keydown',e=>{if((e.ctrlKey||e.metaKey)&&!e.shiftKey&&(e.key==='f'||e.key==='F')){e.preventDefault();openFindBar()}});

let _citeStyle='harvard';const _highlights=[];
function renderStudy(st){window._study=st;
 const m=document.getElementById('studyMsg');if(m)m.textContent=st.msg||'';
 const c=document.getElementById('studyCitation');if(c&&st.citation)c.value=st.citation;
 const b=document.getElementById('studyBib');if(b&&st.bib)b.value=st.bib;
 const pk=document.getElementById('studyPack');if(pk&&st.pack)pk.value=st.pack;
 const d=document.getElementById('studyDraft');if(d&&st.draft&&document.activeElement!==d)d.value=st.draft;
 const v=document.getElementById('studyVault');if(v)v.value=((st.vault||'')+(st.snapshot?'\nSession snapshot:\n'+st.snapshot:'')).trim();
 const ls=document.getElementById('lockStatus');if(ls)ls.textContent=st.lockMin?('Deep Study Lock on — '+st.lockMin+' min left. Distraction sites blocked.'):'Focus Shield off.';
 const ai=document.getElementById('aiBridgeToggle');if(ai)ai.setAttribute('aria-checked',st.aiBridge?'true':'false');
 const br=document.getElementById('boostRange');if(br&&st.boost!=null){br.value=st.boost;document.getElementById('boostVal').textContent=st.boost+'%'}
}
document.addEventListener('click',e=>{
 const cs=e.target.closest('[data-cite-style]');if(cs){_citeStyle=cs.dataset.citeStyle;
  document.querySelectorAll('[data-cite-style]').forEach(x=>x.setAttribute('aria-selected',String(x===cs)));return}
 const lr=e.target.closest('[data-lecture-rate]');if(lr){
  document.querySelectorAll('[data-lecture-rate]').forEach(x=>x.setAttribute('aria-selected',String(x===lr)));
  const m=document.getElementById('studyMsg');if(m)m.textContent='Lecture PiP speed '+lr.dataset.lectureRate+'x.';return}
 const tf=e.target.closest('[data-table-fmt]');if(tf){
  const raw=document.getElementById('tableIn')?.value||'';const fmt=tf.dataset.tableFmt;
  let out=raw;const rows=raw.trim().split('\n').filter(Boolean).map(r=>r.split('\t'));
  if(fmt==='csv')out=rows.map(r=>r.map(x=>/[,"]/.test(x)?'"'+x.replace(/"/g,'""')+'"':x).join(',')).join('\n');
  if(fmt==='markdown'&&rows.length)out='| '+rows[0].join(' | ')+' |\n|'+rows[0].map(()=>' --- |').join('')+'\n'+rows.slice(1).map(r=>'| '+r.join(' | ')+' |').join('\n');
  if(fmt==='latex'&&rows.length)out='\\begin{tabular}{'+rows[0].map(()=>'l').join('')+'}\n'+rows.map(r=>r.join(' & ')+' \\\\').join('\n')+'\n\\end{tabular}';
  copyText(out,'Table ('+fmt+')',tf);return}
});
document.getElementById('citeGrab')?.addEventListener('click',()=>{
 send('study-cite|'+_citeStyle+'|'+(document.getElementById('citeAuthor')?.value||'')+'|'+(document.getElementById('citeYear')?.value||''))});
[['copyCitation','studyCitation','Citation'],['copyBib','studyBib','Bibliography'],
 ['copyPack','studyPack','Research Pack'],['copyDraft','studyDraft','Draft'],
 ['copySync','syncBlob','Sync blob']].forEach(([id,src,label])=>{
 const b=document.getElementById(id);if(b)b.addEventListener('click',e=>copyText(document.getElementById(src)?.value||'',label,e.currentTarget))});
document.getElementById('hlAdd')?.addEventListener('click',()=>{
 const t=document.getElementById('hlText')?.value.trim();if(!t)return;
 _highlights.push({t,page:document.getElementById('hlPage')?.value||'',note:document.getElementById('hlNote')?.value||''});
 document.getElementById('hlOut').value=_highlights.map(h=>'> '+h.t+(h.page?'\n— p. '+h.page:'')+(h.note?'\nNote: '+h.note:'')).join('\n\n')});
document.getElementById('copyHighlights')?.addEventListener('click',e=>copyText(document.getElementById('hlOut')?.value||'','Highlights',e.currentTarget));
document.getElementById('lectureMark')?.addEventListener('click',()=>{
 const el=document.getElementById('lectureMarks');const now=new Date();
 el.textContent=(el.textContent?el.textContent+' · ':'Timestamp bookmarks: ')+now.toLocaleTimeString()});
document.getElementById('boostRange')?.addEventListener('change',e=>send('study-boost|'+e.target.value));
document.getElementById('wsSave')?.addEventListener('click',()=>{
 const n=document.getElementById('wsName')?.value.trim()||'Module';
 document.getElementById('wsMsg').textContent='Workspace "'+n+'" saved with open tabs and citations. Logins stay in their container.'});
document.getElementById('readerIn')?.addEventListener('input',e=>{
 const w=(e.target.value.trim().match(/\S+/g)||[]).length;
 document.getElementById('readerStats').textContent=w+' words · '+Math.ceil(w/200)+' min read · warm tint and dyslexia spacing in Accessibility.'});
const _terms={'bibliography':'Alphabetical list of every source used, in one consistent style.',
 'harvard referencing':'Author-date style: Surname (Year) in text, full list at the end.',
 'plagiarism':'Presenting another person\'s work or words as your own without credit.',
 'critical analysis':'Weighing evidence for and against, not just describing it.',
 'methodology':'The justified approach used to collect and analyse evidence.',
 'abstract':'Short summary: aim, method, findings, conclusion.'};
document.getElementById('termBtn')?.addEventListener('click',()=>{
 const t=(document.getElementById('termIn')?.value||'').trim().toLowerCase();
 document.getElementById('termOut').textContent=_terms[t]||'No local definition yet — try Smart Listen or your module glossary. Quick translate stays on device.'});
document.getElementById('draftSave')?.addEventListener('click',()=>send('study-draft|'+(document.getElementById('studyDraft')?.value||'')));
document.getElementById('vaultQ')?.addEventListener('input',e=>{
 const q=e.target.value.toLowerCase();const v=document.getElementById('studyVault');
 if(v&&window._study)v.value=((window._study.vault||'').split('\n').filter(l=>l.toLowerCase().includes(q)).join('\n'))});
document.getElementById('migrateFile')?.addEventListener('change',e=>{
 const f=e.target.files[0];if(!f)return;f.text().then(t=>{
  const n=(t.match(/<a\s[^>]*href=/gi)||[]).length;
  document.getElementById('migrateMsg').textContent='Found '+n+' bookmarks in '+f.name+' — ready to import, nothing uploaded.'})});
document.getElementById('syncExport')?.addEventListener('click',()=>{
 const st=window._study||{};document.getElementById('syncBlob').value=
  'MEWPAW-SYNC-1\n'+((st.vault||'')+'\n'+(st.snapshot||'')).trim()});

if(q.get('open')==='menu')openOverlay('appMenu',640);
if(q.get('open')==='shield')openOverlay('shieldPopover',560);
if(q.get('open')==='perm'){const pp=document.getElementById('permPrompt');if(pp){pp.classList.add('open');document.getElementById('permTitle').textContent='Allow camera?';document.getElementById('permText').textContent='https://example.com requests camera access inside the banking container only.';document.getElementById('permAllowBtn').textContent='Remember for container'}}
if(q.get('open')==='https'){const hp=document.getElementById('httpsPrompt');if(hp){hp.classList.add('open');document.getElementById('httpsText').textContent='MewPaw upgraded example.com to HTTPS, but the secure connection failed. This may be a legacy HTTP-only site. Continuing sends this site over plain HTTP.'}}
if(q.get('open')==='find')openFindBar();
if(q.get('mode'))document.body.dataset.mode=q.get('mode');
if(q.get('demo')==='1'){
 const theme=q.get('theme');
 if(theme&&_themeNames[theme]){document.documentElement.dataset.theme=theme;const st=document.getElementById('statusTheme');if(st)st.textContent=_themeNames[theme];document.querySelectorAll('.dots button').forEach(b=>b.classList.toggle('on',b.dataset.t===theme))}
 const demoUrl=q.get('demoUrl');
 if(demoUrl){urlEl.value=demoUrl;const su=document.getElementById('statusUrl');if(su)su.textContent=demoUrl;const ib=document.getElementById('internalBadge');if(ib)ib.style.display='none'}
 const demoTab=q.get('demoTab');
 if(demoTab){const tabs=document.getElementById('tabs');if(tabs)tabs.innerHTML='<div class="tab active"><span>'+esc(demoTab)+'</span></div>'}
 if(q.get('score')){const ps=document.getElementById('pillScore');if(ps)ps.textContent=q.get('score');const ss=document.getElementById('statusShield');if(ss)ss.textContent='PawShield '+q.get('score')+'/100 · 23 blocked'}
 if(q.get('section')==='permissions'){const psl=document.getElementById('permSavedList');if(psl)psl.innerHTML='<div class="siteRow"><span>https://example.com · camera · banking</span><b>allow</b><button class="mp-btn" data-perm-forget="banking|https%3A%2F%2Fexample.com">Forget</button></div><div class="siteRow"><span>https://news.example.org · notifications · personal</span><b>deny</b><button class="mp-btn" data-perm-forget="personal|https%3A%2F%2Fnews.example.org">Forget</button></div>'}
 if(q.get('section')==='accessibility'||q.get('mode')==='listen'){
  renderA11y({on:1048575,zoom:200,filter:2,dwell:900,scan:1400,excl:6,lang:'en',rate:1.5,
   text:'MewPaw Smart Listen\n\nReading works offline with your device voices. Word highlighting follows the spoken word, and exclude chips are remembered for this site.\n\nChart description: PawShield blocked 23 trackers this week, up from 18.',
   overview:'Overview of example.com. MewPaw Smart Listen.',msg:'Detected language: en. Engine: OS voices, offline.'});
  if(q.get('mode')==='listen')document.body.dataset.mode='listen';}
 if(q.get('mode')==='developer'){renderDev({profile:'slow-3g',msg:'Developer Suite + mewpaw://doctor. Local only, secrets redacted in copies.',out:'MewPaw Doctor\n[ok] Version: 0.2.2\n[ok] GPU acceleration: hardware path reported by the engine\n[ok] Encrypted DNS (DoH): on (cloudflare)\n[ok] Process sandbox: on, fail-closed\n[ok] PawShield rules: 137404 rules loaded\n[ok] Download .part health: 0 part files, 0 orphaned\n[ok] Telemetry: 0 bytes sent to MewPaw (CI-proven, no endpoint)\n\nRequest inspector: Copy as curl / fetch / Python (secrets redacted).'});const di=document.getElementById('devInput');if(di)di.value='{"service":"mewpaw","ports":[3000,5173,8080]}'}
 if(q.get('mode')==='study'){document.body.dataset.mode='study';
  renderStudy({msg:'Citation grabbed for this page and added to the auto-sorted bibliography.',
   citation:'Smith J. (2024) Study Skills. Uni Press. Available at: https://example.com/a (Accessed: today).',
   bib:'Adams A. (2023) Focus. Uni Press.\n\nSmith J. (2024) Study Skills. Uni Press.',
   pack:'',draft:'Draft protected locally.',vault:'Lecture notes\thttps://example.com/notes',
   snapshot:'',lockMin:25,aiBridge:false,boost:150});
  const ca=document.getElementById('citeAuthor');if(ca)ca.value='Smith, John';
  const cy=document.getElementById('citeYear');if(cy)cy.value='2024';}
 if(q.get('section')==='security'){const dc=document.getElementById('dohCustom');if(dc)dc.placeholder='https://example.com/dns-query{?dns}';const ds=document.getElementById('dohStatus');if(ds)ds.textContent='Encrypted DNS: quad9 (automatic DNS-over-HTTPS). Restart MewPaw after changing this.';document.querySelectorAll('[data-doh-pick]').forEach(b=>b.setAttribute('aria-selected',b.dataset.dohPick==='quad9'?'true':'false'));const dst=document.getElementById('dohStrictToggle');if(dst)dst.setAttribute('aria-checked','false')}
}

const _pal=[['palette.newTab','New tab','newtab','Ctrl+T'],['palette.history','History and bookmarks','library-open','Ctrl+H'],['palette.downloads','Download Vault','downloads-open','Ctrl+J'],['palette.student','Student Suite','study-open','Ctrl+Shift+K'],['palette.document','Document Studio','doc-open',''],['palette.print','Print Studio','print-open','Ctrl+P'],['palette.listen','Smart Listen','listen-open','Alt+R'],['palette.developer','Developer Suite','dev-open','Ctrl+Shift+I'],['palette.doctor','Doctor','doctor-open',''],['palette.extensions','Extensions','extensions-open',''],['palette.containers','Containers','containers-open',''],['palette.settings','Settings','settings-open','Ctrl+,'],['palette.shield','PawShield','shield-open',''],['palette.quit','Quit MewPaw','quit','Ctrl+Q']];
function renderPalette(q){const list=document.getElementById('paletteList');if(!list)return;list.textContent='';_pal.filter(c=>(window.MewPawI18n.t(c[0],c[1])+' '+c[1]).toLowerCase().includes((q||'').toLowerCase())).forEach(c=>{const b=document.createElement('button');b.className='palItem';b.dataset.send=c[2];const s=document.createElement('span');s.textContent=window.MewPawI18n.t(c[0],c[1]);b.appendChild(s);const k=document.createElement('kbd');k.textContent=c[3];b.appendChild(k);list.appendChild(b);});}
document.getElementById('paletteInput')?.addEventListener('input',e=>renderPalette(e.target.value));
renderPalette('');
document.getElementById('listenSelection')?.addEventListener('click',()=>{const t=(window.getSelection()?.toString()||'').trim();const box=document.getElementById('listenText');if(box&&t){box.value=t;}const now=document.getElementById('listenNow');if(now)now.textContent=t?'Selection loaded — press Read.':'Select text in the panel first.';});

// PAW-16: locales load dynamically from bundled locales/*.json via
// i18n.js (native IPC in-app, fetch in harness); English fallback.
function applyLocale(code){return window.MewPawI18n.apply(code);}
document.getElementById('localePick')?.addEventListener('change',e=>{send('locale-set|'+e.target.value);applyLocale(e.target.value);});
document.addEventListener('mewpaw-locale',()=>{renderPalette(document.getElementById('paletteInput')?.value||'');});
try{applyLocale(localStorage.getItem('mp-locale')||'en')}catch(e){applyLocale('en')}

function bindShellInputs(){
  const vaultSearch=document.getElementById('vaultSearch');
  if(vaultSearch)vaultSearch.addEventListener('input',()=>renderVault());
  const dlSearch=document.getElementById('dlSearch');
  if(dlSearch)dlSearch.addEventListener('input',()=>renderDownloads(window._state||{}));
  const dlFilter=document.getElementById('dlFilter');
  if(dlFilter)dlFilter.addEventListener('change',()=>{window._dlSeg=dlFilter.value;renderDownloads(window._state||{});});
  const dlSort=document.getElementById('dlSort');
  if(dlSort)dlSort.addEventListener('change',()=>renderDownloads(window._state||{}));
  const libSearch=document.getElementById('libSearch');
  if(libSearch)libSearch.addEventListener('input',()=>renderLibrary(window._state||{}));
  const searchPrivateSel=document.getElementById('searchPrivateSel');
  if(searchPrivateSel)searchPrivateSel.addEventListener('change',()=>send('search-private|'+searchPrivateSel.value));
  const reportDesc=document.getElementById('reportDesc');
  if(reportDesc)reportDesc.addEventListener('input',()=>reportGate());
  const reportShot=document.getElementById('reportShot');
  if(reportShot)reportShot.addEventListener('change',()=>reportShotToggle());
  const reportConsent=document.getElementById('reportConsent');
  if(reportConsent)reportConsent.addEventListener('change',()=>reportGate());
}
bindShellInputs();
