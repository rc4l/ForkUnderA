#ifndef ZX_JOINADMISSION_H
#define ZX_JOINADMISSION_H

#include "zstring.h"
#include "features/join-admission/computation/admission_compute.h"
#include "features/join-admission/computation/connectcookie_compute.h"

struct BYTESTREAM_s;
struct NETADDRESS_s;

namespace zx { namespace joinadmission {

// [Doruk-Aksoy] A whole CLCC_ATTEMPTCONNECTION, read before any of it is judged, so nothing of it is left to be read as commands.
struct ConnectRequest
{
	FString version;
	FString password;
	int connectFlags = 0;
	int revision = 0;
	FString lumpChecksum;
	unsigned int zstdDictId = 0;
	CookieBytes cookie;
	CookieBytes nonce;
	CookieBytes ephemeral;
	// [Doruk-Aksoy] Whether the packet held every field; another build's may not.
	bool whole = false;
};

// [Doruk-Aksoy] The random bytes this server's cookies are made with; without them no cookie is valid and nobody can join.
void SetSecret(const CookieBytes &secret);

ConnectRequest ReadRequest(BYTESTREAM_s *stream);

// [Doruk-Aksoy] Whether the request carries the cookie this server gave its sender.
bool CookieValid(const NETADDRESS_s &from, const ConnectRequest &request);

// [Doruk-Aksoy] The cookie a request without a valid one is answered with, keeping nothing of it; empty when the server has no secret.
CookieBytes CookieFor(const NETADDRESS_s &from, const ConnectRequest &request);

// [Doruk-Aksoy] What sv_maxclientsperip makes of a request, ownSlot being the slot it came in on or -1.
Admission Decide(const NETADDRESS_s &from, int ownSlot);

// [Doruk-Aksoy] The client dropped for a joiner who finds no free slot, or -1.
int WhoYields(bool joinerIsExtra);

// [Doruk-Aksoy] A slot takes an accepted request; fresh unless it only repeats one that is still pending.
void Accepted(int client, bool fresh, Admission admission);

void Proven(int client);

// [Doruk-Aksoy] The client is let in to play, so it is no extra any more.
void LetIn(int client);

void Left(int client);

// [Doruk-Aksoy] Whether an extra's address has no room for it, even without the connection it replaces (-1 for none); never so for others.
bool OverLimit(int client, int replaced);

bool ExtraExpired(int client);

// [Doruk-Aksoy] Whether it was let past the limit for a connection that only may be gone, and is refused without being ignored or sent to a spare account.
bool IsEarlyExtra(int client);

// [Doruk-Aksoy] The client's side: the cookie its server gave, on every request and empty until then.
void ClientForgetCookie();
void ClientWriteCookie(BYTESTREAM_s *stream);
// [Doruk-Aksoy] Reads a cookie; true when it is taken, which asks the server again at once.
bool ClientReadCookie(BYTESTREAM_s *stream, bool connecting);

}} // namespace zx::joinadmission

#endif
