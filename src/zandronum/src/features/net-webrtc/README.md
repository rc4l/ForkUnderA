# net-webrtc

Browser players on the same servers as desktop players. A browser cannot open a UDP socket, so it reaches a
server over a WebRTC data channel, and the server list and the offer that opens that channel over the
registry's WebSocket.

- **A browser** (`zx_webrtcbrowser.cpp`, datachannel-wasm) sends every datagram through `NETWORK_LaunchPacket`
  as before. To a registry, and launcher queries to listed servers, it goes over that registry's WebSocket
  (`ComputeRegistrySocketUrl`: `wss://<name>/` behind a TLS proxy). To the server it is joining, it goes over an
  unordered, unretransmitted `game` channel, opened on first use with an offer the registry passes on.
  Datagrams that arrive join the receive queue (`QueueDatagram`) as from the address they came from, so the
  netcode above sees a socket. The page's WebRTC objects live on the browser's main thread; a send from
  another thread runs there (`RunOnMain`).
- **A server** (`zx_webrtcserver.cpp`, libdatachannel) answers an offer the registry passes on
  (`SERVERREGISTRY_WEBRTCOFFER`) with one on UDP game port + 10000 (`ComputeWebRtcPort`), sent back as
  `SERVER_SERVERREGISTRY_WEBRTCANSWER`. ICE asks the registry's STUN for its public address. A browser is
  known by its real address once its `game` channel opens, and its packets are capped at 1200 bytes
  (`ComputeClientPacketSize`), under what a data channel carries whole; `sv_maxpacketsize` is unchanged.
- **WAD downloads** reuse wad-serve: the browser opens a reliable `wad` channel and sends the same HTTP GET,
  and the server pipes the channel to wad-serve over a loopback socket (`ServeAdopted`), counted against the
  browser's own address. `BROWSER_GetDirectDownloadURL` gives the server's game address in a browser build,
  and `HttpGetToFile` (`features/net/zx_netweb.cpp`) fetches over that server's connection.
- **The registry** (`server-registry/browserrelay.cpp`) answers STUN on its UDP port and takes browsers'
  WebSockets on the same TCP port. A browser may only ask it for the list and ask listed servers for their
  launcher details (`ComputeBrowserRoute`), within per-browser and per-server rate windows; each browser has a
  stand-in address in 100::/64 so the registry's replies reach its socket. It never carries game traffic.
- A desktop host's router mapping also maps the browser port, when the router allows it.

## Hooks

- `network.cpp`: `NETWORK_Construct` opens no socket in a browser build (`CarriesEverything`),
  `network_ReceiveRaw` reads the receive queue first, `NETWORK_LaunchPacket` hands a packet to `Send` before the
  socket, and `NETWORK_Destruct` calls `Shutdown`.
- `sv_main.cpp`: the `SERVERREGISTRY_WEBRTCOFFER` case, the per-client packet size (`ulMaxPacketSize`,
  `SERVER_GetClientMaxPacketSize`) and its use in `SERVER_CheckClientBuffer`.
- `features/net-snapshot/capture.cpp`: chunk and room limits per client.
- `features/federated-server-registry/sv_serverregistry.cpp`: `Tick` each server tick, and a launcher query
  limit for the registry of its own (`kRegistryQueriesAnswered`), since it asks on browsers' behalf.
- `features/net-transport/recvthread.cpp`: `QueueDatagram`.
- `features/server-browser/browser.cpp`: `BROWSER_GetServerRegistryHost`, and the download address above.
- `features/wad-serve/zx_wadserve.cpp`: `ServeAdopted`.
- `features/port-mapping/zx_portmap.cpp`: the browser port's mapping.
- `features/web/webdriver.cpp`: the page no longer passes `-offline`.
- `features/offline/hoststubs.cpp`: what a browser build answers for hosting, the updater and the rest it
  cannot do; `offlinestubs.cpp` stubs this feature for an offline build.

## Files

- `computation/signal_compute.{h,cpp}`: the WebSocket framing between browser and registry.
- `computation/stun_compute.{h,cpp}`: the registry's STUN binding answer.
- `computation/webrtcpolicy_compute.{h,cpp}`: ports, packet cap, socket URL, routing, stand-in addresses,
  rate windows, address keys and offer trimming.
- `computation/httpresponse_compute.{h,cpp}`: reading wad-serve's answer in a browser, step by step.
- Each is tested by its `_test.cpp`. libdatachannel and datachannel-wasm are submodules in `deps/`
  (`src/zandronum/ZxWebRtc.cmake`); the browser build's OpenSSL comes from `tools/web/openssl.sh`.
