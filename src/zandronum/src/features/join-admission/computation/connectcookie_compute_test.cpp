#include "features/join-admission/computation/connectcookie_compute.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <string>

using namespace zx::joinadmission;

namespace
{

CookieBytes Text(const std::string &text)
{
	return CookieBytes(text.begin(), text.end());
}

std::string Hex(const CookieBytes &bytes)
{
	static const char digits[] = "0123456789abcdef";
	std::string out;
	for (unsigned char byte : bytes)
	{
		out += digits[byte >> 4];
		out += digits[byte & 15];
	}
	return out;
}

CookieAddress Address4(unsigned char last, uint16_t port)
{
	CookieAddress address;
	const unsigned char ip[4] = {203, 0, 113, last};
	memcpy(address.ip4, ip, sizeof ip);
	address.port = port;
	return address;
}

const CookieBytes kSecret(kSecretBytes, 7);
const CookieBytes kNonce(16, 9);

}

TEST(ComputeHmacSha256, MatchesRfc4231)
{
	EXPECT_EQ(Hex(ComputeHmacSha256(CookieBytes(20, 0x0b), Text("Hi There"))), "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
	EXPECT_EQ(Hex(ComputeHmacSha256(Text("Jefe"), Text("what do ya want for nothing?"))), "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
	EXPECT_EQ(Hex(ComputeHmacSha256(CookieBytes(131, 0xaa), Text("Test Using Larger Than Block-Size Key - Hash Key First"))),
		"60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
}

TEST(ComputeCookie, NamesTheSenderTheNonceAndTheStep)
{
	const CookieBytes cookie = ComputeCookie(kSecret, Address4(1, 10667), kNonce, 5);
	EXPECT_EQ(cookie.size(), kCookieBytes);
	EXPECT_EQ(cookie, ComputeCookie(kSecret, Address4(1, 10667), kNonce, 5));
	EXPECT_NE(cookie, ComputeCookie(kSecret, Address4(2, 10667), kNonce, 5));
	EXPECT_NE(cookie, ComputeCookie(kSecret, Address4(1, 10668), kNonce, 5));
	EXPECT_NE(cookie, ComputeCookie(kSecret, Address4(1, 10667), CookieBytes(16, 8), 5));
	EXPECT_NE(cookie, ComputeCookie(kSecret, Address4(1, 10667), kNonce, 6));
	EXPECT_NE(cookie, ComputeCookie(CookieBytes(kSecretBytes, 8), Address4(1, 10667), kNonce, 5));
}

TEST(ComputeCookie, TellsIPv6SendersApart)
{
	CookieAddress one;
	one.isIPv6 = true;
	one.port = 10667;
	CookieAddress other = one;
	other.ip6[15] = 1;
	CookieAddress four = one;
	four.isIPv6 = false;
	const CookieBytes cookie = ComputeCookie(kSecret, one, kNonce, 0);
	EXPECT_NE(cookie, ComputeCookie(kSecret, other, kNonce, 0));
	EXPECT_NE(cookie, ComputeCookie(kSecret, four, kNonce, 0));
}

TEST(ComputeCookieStep, LastsTenSeconds)
{
	EXPECT_EQ(ComputeCookieStep(0), 0u);
	EXPECT_EQ(ComputeCookieStep(9999), 0u);
	EXPECT_EQ(ComputeCookieStep(10000), 1u);
}

TEST(ComputeSameBytes, WantsEveryByteAndTheLength)
{
	EXPECT_TRUE(ComputeSameBytes(Text("cookie"), Text("cookie")));
	EXPECT_FALSE(ComputeSameBytes(Text("cookie"), Text("cookiE")));
	EXPECT_FALSE(ComputeSameBytes(Text("cookie"), Text("Cookie")));
	EXPECT_FALSE(ComputeSameBytes(Text("cookie"), Text("cook")));
}

TEST(ComputeCookieValid, TakesThisStepsAndTheLastOnly)
{
	const CookieAddress from = Address4(1, 10667);
	const CookieBytes cookie = ComputeCookie(kSecret, from, kNonce, 5);
	EXPECT_TRUE(ComputeCookieValid(kSecret, from, kNonce, 5, cookie));
	EXPECT_TRUE(ComputeCookieValid(kSecret, from, kNonce, 6, cookie));
	EXPECT_FALSE(ComputeCookieValid(kSecret, from, kNonce, 7, cookie));
	EXPECT_FALSE(ComputeCookieValid(kSecret, from, kNonce, 4, cookie));
}

TEST(ComputeCookieValid, RefusesAnotherSendersAndNone)
{
	const CookieBytes cookie = ComputeCookie(kSecret, Address4(1, 10667), kNonce, 0);
	EXPECT_TRUE(ComputeCookieValid(kSecret, Address4(1, 10667), kNonce, 0, cookie));
	EXPECT_FALSE(ComputeCookieValid(kSecret, Address4(2, 10667), kNonce, 0, cookie));
	EXPECT_FALSE(ComputeCookieValid(kSecret, Address4(1, 1), kNonce, 0, cookie));
	EXPECT_FALSE(ComputeCookieValid(kSecret, Address4(1, 10667), kNonce, 0, CookieBytes(kCookieBytes, 0)));
	EXPECT_FALSE(ComputeCookieValid(kSecret, Address4(1, 10667), kNonce, 0, CookieBytes()));
}

TEST(ComputeCookieValid, WithoutASecretNothingIsValid)
{
	const CookieAddress from = Address4(1, 10667);
	EXPECT_FALSE(ComputeCookieValid(CookieBytes(), from, kNonce, 0, ComputeCookie(CookieBytes(), from, kNonce, 0)));
}

TEST(ComputeAnswerFits, NeverSendsMoreThanItGot)
{
	EXPECT_TRUE(ComputeAnswerFits(19, 20));
	EXPECT_FALSE(ComputeAnswerFits(20, 20));
}
