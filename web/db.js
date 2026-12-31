// [rc4l] One of the page's databases in IndexedDB, opened for each use of it.
'use strict';

(function (root) {
  // [rc4l] stores maps each store's name to its createObjectStore options. The database is run(names, mode, body): body gets the stores named, and the promise settles with what the request it returns answered, once everything it asked for is stored.
  function database(name, stores, idb = () => root.indexedDB) {
    const open = () => new Promise((resolve, reject) => {
      const req = idb().open(name, 1);
      req.onupgradeneeded = () => { for (const [store, options] of Object.entries(stores)) req.result.createObjectStore(store, options); };
      req.onsuccess = () => resolve(req.result);
      req.onerror = () => reject(req.error);
    });
    return (names, mode, body) => open().then((db) => new Promise((resolve, reject) => {
      const tx = db.transaction(names, mode);
      const asked = body(...[names].flat().map((n) => tx.objectStore(n)));
      tx.oncomplete = () => resolve(asked && asked.result);
      tx.onerror = () => reject(tx.error);
      // [rc4l] A full disk aborts the transaction as it commits, with no error event before it.
      tx.onabort = () => reject(tx.error);
    }));
  }

  const api = { database };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.FuaDb = api;
})(typeof window !== 'undefined' ? window : globalThis);
