/* MewPaw fingerprint test logic (shell v1): what sites see + bucketing demo. */
(function (root, factory) {
  const api = factory();
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  root.MewPawFingerprint = api;
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';
  function bucketCores(n) { if(!n) return 'hidden'; return n<=2?'≤2':n<=4?'4':n<=8?'8':'16+'; }
  function bucketMemory(gb) { if(!gb) return 'hidden'; return gb<=2?'≤2 GB':gb<=4?'4 GB':gb<=8?'8 GB':'16+ GB'; }
  function letterbox(w, h) { // round to a 200x100 grid
    return { width: Math.max(200, Math.floor(w/200)*200), height: Math.max(100, Math.floor(h/100)*100) };
  }
  function hashString(s) { let h=5381; for(let i=0;i<s.length;i++) h=((h<<5)+h+s.charCodeAt(i))>>>0; return h.toString(16); }
  function assess(signals) {
    // signals: {ua, language, languages, screenW, screenH, cores, memoryGB, timezone, canvasHash, dpr, touch}
    const rows = [], deductions = [];
    const add=(label,value,points,note)=>{rows.push({label,value}); if(points>0)deductions.push({label,points,note});};
    add('User agent', signals.ua||'—', signals.ua&&signals.ua.length>60?5:2, 'Long UA narrows you down; MewPaw freezes/reduces it');
    add('Language', signals.language||'—', (signals.languages||[]).length>1?4:1, 'Full language list is identifying; MewPaw trims to one');
    add('Screen', `${signals.screenW}×${signals.screenH}`, 6, 'Exact size is rare; Maximum letterboxes it');
    const lb = letterbox(signals.screenW||0, signals.screenH||0);
    add('Letterboxed (Maximum)', `${lb.width}×${lb.height}`, 0, '');
    add('CPU cores', String(signals.cores??'hidden'), signals.cores?4:0, `Bucketed to ${bucketCores(signals.cores)} in Strong/Maximum`);
    add('Device memory', signals.memoryGB?signals.memoryGB+' GB':'hidden', signals.memoryGB?4:0, `Bucketed to ${bucketMemory(signals.memoryGB)}`);
    add('Timezone', signals.timezone||'—', signals.timezone&&signals.timezone!=='UTC'?5:0, 'Maximum reports UTC');
    add('Canvas hash', signals.canvasHash||'—', signals.canvasHash?8:0, 'Canvas rendering is highly identifying; noise/block by level');
    add('Pixel ratio', String(signals.dpr??'—'), signals.dpr&&signals.dpr!==1?2:0, 'Rounded in Maximum');
    add('Touch points', String(signals.touch??0), signals.touch?2:0, '');
    const total = deductions.reduce((a,d)=>a+d.points,0);
    return { rows, deductions, score: Math.max(0, 100-total),
      note: 'Estimate from visible signals only — real fingerprinting uses far more. Shell shows your real browser values; MewPaw levels reduce them.' };
  }
  return { bucketCores, bucketMemory, letterbox, hashString, assess };
});
