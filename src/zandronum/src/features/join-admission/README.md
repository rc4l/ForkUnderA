# join-admission

Who a server takes in: only an address that has answered it, and a crashed player at once, without waiting for their
old connection to time out.

## The address check

A sender can write any address on a request, so the first one gets no slot, no signature and no account lookup. It
gets a cookie, 16 bytes only this server can make, and the client asks again with it at once.

- The cookie is an HMAC-SHA256 over the sender's address and port, the client's nonce and a 10 second time step, with a
  secret made when the server starts. The current and the previous step are taken, so one lasts 10 to 20 seconds.
- The server keeps nothing for it: a request without a valid cookie only costs that HMAC and one small packet.
- No answer to an unchecked address is larger than what it sent, so a forged address cannot be flooded through a server.
- A request that arrives in a playing client's name (same address and port) needs a cookie too. Without one the client
  plays on, and the request does not count as a sign of life.
- The version is compared before the cookie, since another version could not read one. That refusal takes no slot.
- Nothing before the cookie adds to the flood queue (`SERVER_IgnoreIP`), and a full queue only stops new entries: forged
  addresses could otherwise shut out the players who have them. The console shows at most ten lines about unchecked
  addresses in ten seconds.
- When no slot is free, the oldest connection that has not proven its account within 10 seconds is dropped for a joiner
  with a valid cookie. One that has proven it, or plays, never is.

The cookie travels as `SVC2_FUACONNECTCOOKIE` and not as a new `SVCC_` command: that would move `SVC_HEADER`, by which a
client of another version reads "wrong version".

## A crashed player

`sv_maxclientsperip` counted the crashed player's own dead connection, which takes `CLIENT_TIMEOUT` (40 seconds) to go.
`ComputeAdmission` counts now:

1. The connection a request came in on does not count.
2. Below the limit the joiner is let in as before.
3. Exactly at it, where a proven connection of that address has been silent for 2 seconds (`kMaybeGoneTics`), the joiner
   is let in as an **extra**, only as far as proving their account.
4. Otherwise they are refused as before.

Once an extra has proven its account, `features/account-sessions` decides. The silent connection's own account replaces
it once silent for 5 seconds (`kGoneTics`), and the joiner waits until then. If that connection is sending again, the
joiner is refused and it plays on. Another account is refused with "too many connections" for as long as the address is
over its limit.

An extra let in between 2 and 5 seconds is an early one. Refused, it is told "too many connections" as anybody at the
limit is, its address is not ignored, and it is not sent to a spare account: a lag spike must not move a joiner to
another account, nor a second player's try have the crashed one ignored.

An address has one extra at a time. It has 10 seconds from its first accepted request, however often it asks again,
and it gives way at once to another joiner when no slot is free. It cannot play, chat or vote, and scripts do not see
it. One dropped for its time or for another joiner is not ignored, so its player can try again at once.

## Files

- `computation/connectcookie_compute.{h,cpp}`: the HMAC, the cookie, its time step, its check and the size rule.
- `computation/admission_compute.{h,cpp}`: the count, who gives way, an extra's time.
- `joinadmission.{h,cpp}`: the request, the cookie, each slot's state, and the client's cookie.

## In-engine hooks

- `sv_main.cpp`: `SERVER_Construct` calls `SetSecret`; `SERVER_SetupNewConnection` calls `ReadRequest`, `CookieValid`,
  `CookieFor` (sent by `server_SendCookie`), `Decide`, `WhoYields` and `Accepted`; `SERVER_CheckTimeouts` calls
  `ExtraExpired`; `SERVER_DisconnectClient` calls `Left`; `SERVER_DetermineConnectionType` and `SERVER_IgnoreIP` hold
  the flood queue's rules.
- `network.cpp`: `NETWORK_GetReceivedWireSize`, a request's size as it was sent.
- `features/account-sessions/accountsessions.cpp`: `Proven`, `LetIn`, `OverLimit` and `IsEarlyExtra`.
- `cl_main.cpp`: `CLIENT_AttemptConnection` writes the cookie, `CLIENT_ProcessCommand` reads it, and
  `client_ResetValuesOnConnection` forgets it.

## Limits

- With every slot taken by players, a crashed player still waits for their old connection to time out.
- A joiner back within 2 seconds of the crash is refused at the limit and has to try again.
- Only the connection request is checked. Other packets sent in a playing client's name, `CLC_QUIT` among them, are
  taken at their word as before.
- IPv6 addresses are counted one by one, and a home usually has a whole /64 of them.

## Testing

`fuactl scenarios netjoinadmission` joins real clients through relays and sends raw requests from many loopback
addresses: a killed client back from another port and from the same one, one that recovers while its copy waits, both
within 5 seconds of silence, an extra that proves nothing, lost and repeated packets, 10,000 requests without a cookie,
bad cookies, forged packets, a server full of connections that prove nothing, and the refusals.
