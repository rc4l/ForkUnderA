// [rc4l] WADs from the page's own site for the engine's downloads (Module.fuaSite, zx_netweb.cpp), since a browser lets a page read little from any other.
'use strict';

(function (root) {
  const { COPY } = typeof require === 'function' ? require('./copies.js') : root.FuaCopies;
  // [rc4l] How long a fetch may go with nothing arriving before the next source is tried, as a server's own download may.
  const IDLE_MS = 30000;

  // [rc4l] Starts copying url to dest, of at most most bytes when that is above 0, and gives the copy's number, or 0 when url is not on this site.
  function site({ copies, FS, log, location = root.location, fetch = (url, options) => root.fetch(url, options), idleMs = IDLE_MS }) {
    async function read(copy, url, dest, most) {
      let idle, out, quiet = false;
      const heard = () => {
        clearTimeout(idle);
        idle = setTimeout(() => {
          quiet = true;
          copy.stop();
        }, idleMs);
      };
      const tooLarge = (size) => most > 0 && size > most;
      try {
        heard();
        // [rc4l] Checked with the site each time, since a WAD replaced there keeps its name.
        const res = await fetch(url, { signal: copy.signal, cache: 'no-cache' });
        if (res.status === 404 || res.status === 410) return COPY.notThere;
        if (!res.ok) throw new Error('the site answered ' + res.status);
        // [rc4l] A site that answers any path with a page of its own does not have the file.
        if ((res.headers.get('content-type') || '').startsWith('text/html')) return COPY.notThere;
        // [rc4l] A compressed answer's length is not the file's.
        if (!res.headers.get('content-encoding')) copy.total = Number(res.headers.get('content-length') ?? -1);
        if (tooLarge(copy.total)) return COPY.tooLarge;
        out = FS.open(dest, 'w');
        const reader = res.body.getReader();
        for (;;) {
          const { done, value } = await reader.read();
          if (done) return COPY.copied;
          heard();
          copy.at += value.length;
          if (tooLarge(copy.at)) return COPY.tooLarge;
          FS.write(out, value, 0, value.length);
        }
      } catch (e) {
        if (!copy.dropped) log(`${url.split('/').pop()} could not be fetched from this site: ${quiet ? 'nothing arrived for too long' : e.message || e}`);
        return COPY.failed;
      } finally {
        clearTimeout(idle);
        copy.stop();
        if (out) FS.close(out);
      }
    }
    return (url, dest, most) => {
      const asked = URL.canParse(url) ? new URL(url) : null;
      if (!asked || asked.host !== location.host) return 0;
      return copies.start((copy) => read(copy, location.origin + asked.pathname + asked.search, dest, most));
    };
  }

  const api = { IDLE_MS, site };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaSite = api;
})(typeof window !== 'undefined' ? window : globalThis);
