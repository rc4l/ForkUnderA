// [Doruk-Aksoy] Who may take a player slot: an address that answered once, and a crashed player past their address's limit (README.md).

#include "features/join-admission/joinadmission.h"

#include "features/account-sessions/computation/accountsessions_compute.h"
#include "features/identity/computation/connectchallenge_compute.h"

#include "c_cvars.h"
#include "doomstat.h"
#include "doomtype.h"
#include "i_system.h"
#include "network.h"
#include "sv_main.h"

#include <cstddef>
#include <cstring>
#include <vector>

EXTERN_CVAR(Int, sv_maxclientsperip)

namespace zx { namespace joinadmission {

namespace
{

struct Slot
{
	int acceptedAt = 0;
	bool proven = false;
	bool extra = false;
	bool early = false;
};

Slot g_slots[MAXPLAYERS];
CookieBytes g_secret;
CookieBytes g_clientCookie;

CookieAddress AddressOf(const NETADDRESS_s &address)
{
	CookieAddress out;
	out.isIPv6 = address.bIsIPv6;
	memcpy(out.ip4, address.abIP, sizeof out.ip4);
	memcpy(out.ip6, address.abIP6, sizeof out.ip6);
	out.port = address.usPort;
	return out;
}

CookieBytes ReadBytes(BYTESTREAM_s *stream, size_t count)
{
	CookieBytes out;
	for (size_t i = 0; i < count; ++i)
		out.push_back(static_cast<unsigned char>(stream->ReadByte()));
	return out;
}

void WriteBytes(BYTESTREAM_s *stream, const CookieBytes &bytes)
{
	for (unsigned char byte : bytes)
		stream->WriteByte(byte);
}

SlotFacts FactsOf(int client, const NETADDRESS_s &from, int ownSlot)
{
	const CLIENT_s &there = *SERVER_GetClient(client);
	SlotFacts facts;
	facts.taken = there.State != CLS_FREE;
	facts.sameHost = there.Address.CompareNoPort(from);
	facts.own = client == ownSlot;
	facts.proven = g_slots[client].proven;
	facts.extra = g_slots[client].extra;
	facts.silentTics = gametic - static_cast<int>(there.ulLastCommandTic);
	facts.waitedTics = gametic - g_slots[client].acceptedAt;
	return facts;
}

std::vector<SlotFacts> AllFacts(const NETADDRESS_s &from, int ownSlot)
{
	std::vector<SlotFacts> facts;
	for (int i = 0; i < MAXPLAYERS; ++i)
		facts.push_back(FactsOf(i, from, ownSlot));
	return facts;
}

}

void SetSecret(const CookieBytes &secret)
{
	g_secret = secret;
}

ConnectRequest ReadRequest(BYTESTREAM_s *stream)
{
	ConnectRequest request;
	request.version = stream->ReadString();
	request.password = stream->ReadString();
	request.connectFlags = stream->ReadByte();
	request.revision = stream->ReadLong();
	request.lumpChecksum = stream->ReadString();
	request.zstdDictId = static_cast<unsigned int>(stream->ReadLong());
	request.cookie = ReadBytes(stream, kCookieBytes);
	request.nonce = ReadBytes(stream, kNonceBytes);
	request.ephemeral = ReadBytes(stream, kKeyBytes);
	request.whole = stream->pbStream <= stream->pbStreamEnd;
	return request;
}

bool CookieValid(const NETADDRESS_s &from, const ConnectRequest &request)
{
	return ComputeCookieValid(g_secret, AddressOf(from), request.nonce, ComputeCookieStep(I_MSTime()), request.cookie);
}

CookieBytes CookieFor(const NETADDRESS_s &from, const ConnectRequest &request)
{
	if (g_secret.empty())
		return CookieBytes();
	return ComputeCookie(g_secret, AddressOf(from), request.nonce, ComputeCookieStep(I_MSTime()));
}

Admission Decide(const NETADDRESS_s &from, int ownSlot)
{
	return ComputeAdmission(AllFacts(from, ownSlot), sv_maxclientsperip, accounts::kMaybeGoneTics, accounts::kGoneTics);
}

int WhoYields(bool joinerIsExtra)
{
	return ComputeWhoYields(AllFacts(NETADDRESS_s(), -1), joinerIsExtra);
}

void Accepted(int client, bool fresh, Admission admission)
{
	Slot &slot = g_slots[client];
	if (fresh)
		slot.acceptedAt = gametic;
	slot.proven = false;
	slot.early = admission == Admission::EarlyExtra;
	slot.extra = slot.early || admission == Admission::Extra;
}

void Proven(int client)
{
	g_slots[client].proven = true;
}

void LetIn(int client)
{
	g_slots[client].extra = g_slots[client].early = false;
}

void Left(int client)
{
	g_slots[client] = Slot();
}

bool OverLimit(int client, int replaced)
{
	return g_slots[client].extra
		&& ComputeOverLimit(AllFacts(SERVER_GetClient(client)->Address, -1), client, replaced, sv_maxclientsperip);
}

bool ExtraExpired(int client)
{
	return ComputeExtraExpired(FactsOf(client, NETADDRESS_s(), -1));
}

bool IsEarlyExtra(int client)
{
	return g_slots[client].early;
}

void ClientForgetCookie()
{
	g_clientCookie.clear();
}

void ClientWriteCookie(BYTESTREAM_s *stream)
{
	CookieBytes cookie = g_clientCookie;
	cookie.resize(kCookieBytes, 0);
	WriteBytes(stream, cookie);
}

bool ClientReadCookie(BYTESTREAM_s *stream, bool connecting)
{
	const CookieBytes cookie = ReadBytes(stream, kCookieBytes);
	// [Doruk-Aksoy] The same cookie again answers a request that crossed it, and asking once more for each would never end.
	if (!connecting || cookie == g_clientCookie)
		return false;
	g_clientCookie = cookie;
	return true;
}

}} // namespace zx::joinadmission
