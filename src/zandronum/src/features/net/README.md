# net

Network helpers shared by the features that reach outside the game's own UDP:

- `zx_httpsget` and `zx_httpfile`: one HTTPS GET, as text or streamed to a file, each with its platform backends behind one call.
- `zx_netweb`: the browser build's answers, a file coming from the page's own site (`web/site.js`) or else from the fetcher `features/net-webrtc` installs.
- `zx_pagecopy`: a file the page is writing into the engine's file system (`web/copies.js`), waited for from a download's thread.
- `zx_resolve`: a host resolved to an IPv6 address, which `NETADDRESS_s::LoadFromString` can't do.
- `zx_curlexit`: the libcurl fetches on worker threads held against the exit. The exit closes the gate, curl's transfer-info callback stops each running fetch, and the exit waits up to 2 s for them before OpenSSL's own exit cleanup runs; a Linux update check crashed in `RAND_status` when exit cleaned OpenSSL up mid-handshake.
- `zx_offline`: `OfflineLaunch()`, true for a launch given `-offline`, which the browser build always is (`features/web`). Such a launch opens no socket, asks no server registry and checks for no update.
- `computation/`: the address arithmetic behind them (`hostliteral`, `v6mapped`, `v6prefix`) and the fetch counting and exit wait (`fetchgate`), tested.

## In-engine hooks

- `network.cpp`: `NETWORK_Construct` skips `network_OpenSockets` for an offline launch, and every send and receive then finds no socket.
- `features/server-browser/browser.cpp`: the background registry query is skipped offline.
- `features/updater/zx_updater.cpp`: the update check is skipped offline.
