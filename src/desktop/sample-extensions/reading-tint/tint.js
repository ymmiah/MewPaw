// Sample content script: badge + storage counter.
(() => {
  if (document.getElementById('mewpaw-reading-tint')) return;
  const badge = document.createElement('div');
  badge.id = 'mewpaw-reading-tint';
  badge.textContent = 'Reading Tint on';
  document.body.appendChild(badge);
  chrome.storage.local.get('visits').then(r => {
    chrome.storage.local.set({visits: (r.visits || 0) + 1});
  });
})();
