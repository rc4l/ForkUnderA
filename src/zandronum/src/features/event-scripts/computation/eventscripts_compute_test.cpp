// [Doruk-Aksoy] features/event-scripts: a module's scripts listed by type, and which events each EVENT script handles.
#include "features/event-scripts/computation/eventscripts_compute.h"

#include <cstdint>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "gamemode_enums.h"

using namespace zx::eventscripts;

namespace {

const int kClosed = 0, kOpen = 1, kEnter = 4, kEvent = 16, kKill = 17;
const int kTypeCount = kKill + 1;
using Indices = std::vector<int>;

Indices OfType(const std::vector<int> &types, int type)
{
	const TypedScripts typed = ComputeTypedScripts(types, kTypeCount);
	const ScriptRange range = ComputeScriptsOfType(typed, type);
	const Indices found(range.begin(), range.end());
	EXPECT_EQ((int)found.size(), range.size());
	return found;
}

struct Named { const char *desc; int type; };

}

TEST(EventScripts, EachTypeKeepsTheModulesOrder)
{
	const std::vector<int> types = { kEvent, kClosed, kOpen, kEvent, kKill, kOpen, kClosed, kEvent, kEnter };
	EXPECT_EQ((Indices{ 0, 3, 7 }), OfType(types, kEvent));
	EXPECT_EQ((Indices{ 2, 5 }), OfType(types, kOpen));
	EXPECT_EQ((Indices{ 8 }), OfType(types, kEnter));
	EXPECT_EQ((Indices{ 4 }), OfType(types, kKill));
	EXPECT_EQ(Indices{}, OfType(types, 2));
}

TEST(EventScripts, ASwappedOldFormatPairIsListedWhereItEndsUp)
{
	std::vector<int> types = { kOpen, kOpen, kClosed, kOpen };
	std::swap(types[1], types[2]);
	EXPECT_EQ((Indices{ 0, 2, 3 }), OfType(types, kOpen));
}

TEST(EventScripts, ClosedScriptsAndTypesPastTheLastAreLeftOut)
{
	const std::vector<int> types = { kClosed, 18, 255, kKill, -1 };
	const TypedScripts typed = ComputeTypedScripts(types, kTypeCount);
	EXPECT_EQ((std::vector<int>{ 3 }), typed.scripts);
	EXPECT_EQ(0, ComputeScriptsOfType(typed, kClosed).size());
	EXPECT_EQ(0, ComputeScriptsOfType(typed, 18).size());
	EXPECT_EQ(0, ComputeScriptsOfType(typed, 255).size());
	EXPECT_EQ(0, ComputeScriptsOfType(typed, -1).size());
}

TEST(EventScripts, AModuleWithoutScriptsHasNone)
{
	EXPECT_EQ(Indices{}, OfType({}, kEvent));
	EXPECT_EQ(0, ComputeScriptsOfType(TypedScripts(), kEvent).size());
}

TEST(EventScripts, ZandronumsEventsAndFuasEachHaveABit)
{
	EXPECT_EQ(uint64_t(1), ComputeEventBit(GAMEEVENT_PLAYERFRAGS));
	EXPECT_EQ(uint64_t(1) << 11, ComputeEventBit(GAMEEVENT_ACTOR_DAMAGED));
	EXPECT_EQ(uint64_t(1) << 47, ComputeEventBit(47));
	EXPECT_EQ(uint64_t(1) << 48, ComputeEventBit(1000));
	EXPECT_EQ(uint64_t(1) << 63, ComputeEventBit(1015));
	for (int event : { -1, 48, 999, 1016 })
		EXPECT_EQ(uint64_t(0), ComputeEventBit(event)) << event;
}

TEST(EventScripts, AMaskHoldsItsOwnEventsAndAnyWithoutABit)
{
	const uint64_t damaged = ComputeEventBit(GAMEEVENT_ACTOR_DAMAGED);
	EXPECT_TRUE(ComputeHandlesEvent(damaged, GAMEEVENT_ACTOR_DAMAGED));
	EXPECT_FALSE(ComputeHandlesEvent(damaged, GAMEEVENT_ACTOR_DAMAGED_PREMOD));
	EXPECT_FALSE(ComputeHandlesEvent(damaged, 1000));
	EXPECT_FALSE(ComputeHandlesEvent(0, GAMEEVENT_PLAYERFRAGS));
	EXPECT_TRUE(ComputeHandlesEvent(kAllEvents, 1000));
	EXPECT_TRUE(ComputeHandlesEvent(0, 5000));
}

TEST(EventScripts, AnEnumPastTheBitsOrWithATwinIsRefused)
{
	// [Doruk-Aksoy] All of one size, since llvm-cov wants every line of the template covered by a single instantiation.
	const Named good[] = { { "A", 47 }, { "B", 1000 } };
	const Named tooMany[] = { { "A", 0 }, { "B", 48 } };
	const Named twins[] = { { "A", 3 }, { "B", 3 } };
	EXPECT_TRUE(ComputeEventsHaveOwnBits(good));
	EXPECT_FALSE(ComputeEventsHaveOwnBits(tooMany));
	EXPECT_FALSE(ComputeEventsHaveOwnBits(twins));
}

TEST(EventScripts, AScriptGoesByItsNameWithoutCaseOrItsNumber)
{
	EXPECT_EQ("dnd event handler", ComputeScriptKey("DnD Event Handler"));
	EXPECT_EQ("az[@ 12", ComputeScriptKey("AZ[@ 12"));
	EXPECT_EQ("12", ComputeScriptKey("12"));
	EXPECT_EQ("", ComputeScriptKey(""));
}

TEST(EventScripts, AnUnlistedScriptHandlesEveryEvent)
{
	std::vector<EventScriptRule> rules;
	EXPECT_EQ(kAllEvents, ComputeScriptEvents(rules, "one"));
	ComputeAddRule(rules, "one", 5);
	EXPECT_EQ(uint64_t(5), ComputeScriptEvents(rules, "one"));
	EXPECT_EQ(kAllEvents, ComputeScriptEvents(rules, "two"));
}

TEST(EventScripts, AScriptListedTwiceKeepsItsLastList)
{
	std::vector<EventScriptRule> rules;
	ComputeAddRule(rules, "7", 1);
	ComputeAddRule(rules, "one", 2);
	ComputeAddRule(rules, "7", 4);
	EXPECT_EQ(2u, rules.size());
	EXPECT_EQ(uint64_t(4), ComputeScriptEvents(rules, "7"));
	EXPECT_EQ(uint64_t(2), ComputeScriptEvents(rules, "one"));
}

TEST(EventScripts, AListOfUnknownEventsAloneHandlesNothing)
{
	std::vector<EventScriptRule> rules;
	ComputeAddRule(rules, "7", 0);
	EXPECT_FALSE(ComputeHandlesEvent(ComputeScriptEvents(rules, "7"), GAMEEVENT_CHAT));
}
