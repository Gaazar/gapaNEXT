// Service worker for gapaNEXT PWA
const CACHE = 'gapanext-v1';
const PRE_CACHE = ['/', '/index.html', '/icon-192.png', '/manifest.json'];

// Extract asset URLs from an HTML page
async function extractAssets(html) {
  const assets = new Set();
  const re = /(?:src|href)="(\/_app\/[^"]+)"/g;
  let m;
  while ((m = re.exec(html)) !== null) assets.add(m[1]);
  return [...assets];
}

self.addEventListener('install', (event) => {
  event.waitUntil(
    caches.open(CACHE).then(async (cache) => {
      // Pre-cache critical app shell
      await cache.addAll(PRE_CACHE);

      // If server is reachable, extract and pre-cache all hashed assets
      try {
        const res = await fetch('/index.html', { cache: 'no-cache' });
        if (res.ok) {
          const html = await res.text();
          const assets = await extractAssets(html);
          if (assets.length > 0) await cache.addAll(assets);
          // Also cache the fresh index.html
          await cache.put('/', res.clone());
          await cache.put('/index.html', res);
        }
      } catch (_) {
        // Server not reachable — rely on previously cached assets
      }
    })
  );
  self.skipWaiting();
});

self.addEventListener('activate', (event) => {
  event.waitUntil(
    caches.keys().then((keys) => {
      return Promise.all(
        keys.filter((k) => k !== CACHE).map((k) => caches.delete(k))
      );
    })
  );
  self.clients.claim();
});

self.addEventListener('fetch', (event) => {
  const url = new URL(event.request.url);

  // Bypass cache for API calls
  if (url.pathname.startsWith('/api/')) return;

  // Cache-first for static assets
  event.respondWith(
    caches.match(event.request).then((cached) => {
      // Update cache from network in background
      const fetchPromise = fetch(event.request).then((response) => {
        if (response.ok && response.type === 'basic') {
          const clone = response.clone();
          caches.open(CACHE).then((cache) => cache.put(event.request, clone));
        }
        return response;
      }).catch(() => null);

      return cached || fetchPromise;
    })
  );
});
