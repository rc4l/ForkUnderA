#include <gtest/gtest.h>

#include "hudlayer_compute.h"

using namespace zx::hudlayers;

namespace {

// [Doruk-Aksoy] HUDMSG_LAYER_* as ACS writes them, and HUDMSG_VISIBILITY_MASK's network bits, which a layer must never reach.
constexpr unsigned kOverHud = 0x0000, kUnderHud = 0x1000, kOverMap = 0x2000, kFuaTop = 0x3000;
constexpr unsigned kNetVisibleMask = 0x0000E000u;

TEST(HudLayer, KnownLayersAreTheirOwnLists)
{
	for (int layer = 0; layer < kLayerCount; layer++) EXPECT_EQ(ComputeHudLayer(layer), layer);
}

TEST(HudLayer, UnknownLayersMergeIntoTheDefault)
{
	EXPECT_EQ(ComputeHudLayer(kLayerCount), kLayerDefault);
	EXPECT_EQ(ComputeHudLayer(15), kLayerDefault);
	EXPECT_EQ(ComputeHudLayer(-1), kLayerDefault);
}

TEST(HudLayer, TypeNamesItsLayer)
{
	EXPECT_EQ(ComputeHudLayerOfType(kOverHud), kLayerOverHud);
	EXPECT_EQ(ComputeHudLayerOfType(kUnderHud), kLayerUnderHud);
	EXPECT_EQ(ComputeHudLayerOfType(kOverMap), kLayerOverMap);
	EXPECT_EQ(ComputeHudLayerOfType(kFuaTop), kLayerFuaTop);
	// [Doruk-Aksoy] The other type bits leave the layer alone.
	EXPECT_EQ(ComputeHudLayerOfType(kFuaTop | 0x90070003u), kLayerFuaTop);
	EXPECT_EQ(ComputeHudLayerOfType(0x4000), kLayerDefault);
}

TEST(HudLayer, EveryLayerSurvivesTheWire)
{
	for (unsigned layer = 0; layer < (unsigned)kLayerCount; layer++)
	{
		const unsigned bits = ComputeHudNetLayerBits(layer << 12);
		EXPECT_EQ(bits & ~kNetLayerMask, 0u) << layer;
		EXPECT_EQ(ComputeHudLayerOfNetType(bits), (int)layer) << layer;
	}
	// [Doruk-Aksoy] The top layer's golden bits: both of the two the server sends.
	EXPECT_EQ(ComputeHudNetLayerBits(kFuaTop), 0x1800u);
}

TEST(HudLayer, AnUnknownLayerTravelsAsTheDefaultWithoutTouchingVisibility)
{
	for (unsigned layer = kLayerCount; layer < 16; layer++)
	{
		const unsigned bits = ComputeHudNetLayerBits(layer << 12);
		EXPECT_EQ(bits & kNetVisibleMask, 0u) << layer;
		EXPECT_EQ(ComputeHudLayerOfNetType(bits), kLayerDefault) << layer;
	}
}

TEST(HudLayer, NetTypeReadsOnlyItsLayerBits)
{
	EXPECT_EQ(ComputeHudLayerOfNetType(0xFFFFu), kLayerFuaTop);
	EXPECT_EQ(ComputeHudLayerOfNetType(0xE7FFu), kLayerOverHud);
	EXPECT_EQ(ComputeHudLayerOfNetType(0x0800u), kLayerUnderHud);
	EXPECT_EQ(ComputeHudLayerOfNetType(0x1000u), kLayerOverMap);
}

} // namespace
