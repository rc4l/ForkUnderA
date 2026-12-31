#include "features/join-admission/computation/connectcookie_compute.h"

#include "features/wad-download/computation/digest_compute.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace joinadmission {

namespace
{

constexpr size_t kDigestBytes = 32;
constexpr size_t kBlockBytes = 64;

CookieBytes Sha256(const CookieBytes &first, const CookieBytes &second)
{
	Sha256State state;
	ComputeSha256Init(state);
	ComputeSha256Update(state, first.data(), first.size());
	ComputeSha256Update(state, second.data(), second.size());
	CookieBytes digest(kDigestBytes);
	ComputeSha256Final(state, digest.data());
	return digest;
}

CookieBytes Padded(const CookieBytes &key, unsigned char pad)
{
	CookieBytes block = key;
	block.resize(kBlockBytes, 0);
	for (unsigned char &byte : block)
		byte ^= pad;
	return block;
}

void AppendNumber(CookieBytes &out, uint64_t value, int bytes)
{
	for (int i = 0; i < bytes; ++i)
		out.push_back(static_cast<unsigned char>(value >> (8 * i)));
}

}

CookieBytes ComputeHmacSha256(const CookieBytes &key, const CookieBytes &message)
{
	const CookieBytes shortKey = key.size() > kBlockBytes ? Sha256(key, CookieBytes()) : key;
	return Sha256(Padded(shortKey, 0x5c), Sha256(Padded(shortKey, 0x36), message));
}

CookieBytes ComputeCookie(const CookieBytes &secret, const CookieAddress &from, const CookieBytes &nonce, uint64_t step)
{
	// [Doruk-Aksoy] Every field but the last is of a fixed width, so no two senders spell the same message.
	CookieBytes message;
	message.push_back(from.isIPv6 ? 6 : 4);
	if (from.isIPv6)
		message.insert(message.end(), from.ip6, from.ip6 + sizeof from.ip6);
	else
		message.insert(message.end(), from.ip4, from.ip4 + sizeof from.ip4);
	AppendNumber(message, from.port, 2);
	AppendNumber(message, step, 8);
	message.insert(message.end(), nonce.begin(), nonce.end());
	CookieBytes cookie = ComputeHmacSha256(secret, message);
	cookie.resize(kCookieBytes);
	return cookie;
}

uint64_t ComputeCookieStep(uint64_t nowMs)
{
	return nowMs / kCookieStepMs;
}

bool ComputeSameBytes(const CookieBytes &a, const CookieBytes &b)
{
	if (a.size() != b.size())
		return false;
	unsigned char difference = 0;
	for (size_t i = 0; i < a.size(); ++i)
		difference |= a[i] ^ b[i];
	return difference == 0;
}

bool ComputeCookieValid(const CookieBytes &secret, const CookieAddress &from, const CookieBytes &nonce, uint64_t step, const CookieBytes &presented)
{
	if (secret.empty())
		return false;
	if (ComputeSameBytes(ComputeCookie(secret, from, nonce, step), presented))
		return true;
	return step > 0 && ComputeSameBytes(ComputeCookie(secret, from, nonce, step - 1), presented);
}

bool ComputeAnswerFits(size_t answerBytes, size_t requestWireBytes)
{
	return answerBytes + kUncompressedMarker <= requestWireBytes;
}

}} // namespace zx::joinadmission
