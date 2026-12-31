#ifndef ZX_CONNECTCOOKIE_COMPUTE_H
#define ZX_CONNECTCOOKIE_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace joinadmission {

// [Doruk-Aksoy] The cookie's width on the wire, half of its SHA-256, where a forger has one try in 2^128.
constexpr size_t kCookieBytes = 16;
constexpr size_t kSecretBytes = 32;

// [Doruk-Aksoy] How long one time step lasts; a cookie of the step before is good too, so each lives 10 to 20 seconds.
constexpr uint64_t kCookieStepMs = 10000;

// [Doruk-Aksoy] The byte NETWORK_LaunchPacket may add when a packet does not compress.
constexpr size_t kUncompressedMarker = 1;

typedef std::vector<unsigned char> CookieBytes;

// [Doruk-Aksoy] A sender as the cookie names it.
struct CookieAddress
{
	bool isIPv6 = false;
	unsigned char ip4[4] = {};
	unsigned char ip6[16] = {};
	uint16_t port = 0;
};

// [Doruk-Aksoy] HMAC-SHA-256 (RFC 2104) of message under key.
CookieBytes ComputeHmacSha256(const CookieBytes &key, const CookieBytes &message);

// [Doruk-Aksoy] The cookie for this sender and nonce in one time step.
CookieBytes ComputeCookie(const CookieBytes &secret, const CookieAddress &from, const CookieBytes &nonce, uint64_t step);

uint64_t ComputeCookieStep(uint64_t nowMs);

// [Doruk-Aksoy] Whether two byte strings are equal, in a time that does not tell how much of them is.
bool ComputeSameBytes(const CookieBytes &a, const CookieBytes &b);

// [Doruk-Aksoy] Whether presented is this sender's cookie of the current or the previous step.
bool ComputeCookieValid(const CookieBytes &secret, const CookieAddress &from, const CookieBytes &nonce, uint64_t step, const CookieBytes &presented);

// [Doruk-Aksoy] Whether an answer to an unchecked address may go out, which must never be larger on the wire than what asked for it.
bool ComputeAnswerFits(size_t answerBytes, size_t requestWireBytes);

}} // namespace zx::joinadmission

#endif
