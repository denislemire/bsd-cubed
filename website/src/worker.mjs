const headers = { 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff' };

export default {
  async fetch(request, env) {
    const { pathname } = new URL(request.url);
    if (!pathname.startsWith('/api/')) return env.ASSETS.fetch(request);
    if (pathname !== '/api/releases') return new Response(null, { status: 404, headers });

    const { method } = request;
    if (method !== 'GET' && method !== 'HEAD') {
      return new Response(null, { status: 405, headers: { ...headers, Allow: 'GET, HEAD' } });
    }

    try {
      const manifest = await env.PACKAGES.get('releases.json');
      const body = manifest ? manifest.body : '{"release":null}';
      return new Response(method === 'HEAD' ? null : body, {
        headers: { ...headers, 'Content-Type': 'application/json; charset=utf-8' },
      });
    } catch {
      return new Response(null, { status: 503, headers });
    }
  },
};
