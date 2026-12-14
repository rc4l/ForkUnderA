#include <gtest/gtest.h>

#include "keyinput_compute.h"

using namespace zx::keyinput;

namespace {

const int kW = 0x11;
const int kE = 0x12;
const int kMouse1 = 0x100;

// [Doruk-Aksoy] A key table with names at W, E and mouse1 only, standing in for the engine's KeyNames.
struct Names
{
	const char *table[kNumKeys] = {};
	Names()
	{
		table[kW] = "w";
		table[kE] = "e";
		table[kMouse1] = "mouse1";
	}
};

TEST(KeyInput, NumbersAreFixed)
{
	// [Doruk-Aksoy] Mods compile these numbers in, so they never move.
	EXPECT_EQ(kKeyEventCount, 24130);
	EXPECT_EQ(kKeyEvent, 24131);
	EXPECT_EQ(kKeyHeld, 24132);
	EXPECT_EQ(kCaptureKeys, 24133);
	EXPECT_EQ(kCaptureKey, 24134);
	EXPECT_EQ(kKeyName, 24135);
	EXPECT_EQ(kKeyFromName, 24136);
	EXPECT_EQ(kKeyForCommand, 24137);
	EXPECT_EQ(kKeyDown, 1);
	EXPECT_EQ(kKeyUp, 2);
	EXPECT_EQ(kFieldType, 0);
	EXPECT_EQ(kFieldKey, 1);
	EXPECT_EQ(kCapturePass, 0);
	EXPECT_EQ(kCaptureListed, 1);
	EXPECT_EQ(kCaptureAll, 2);
}

TEST(KeyInput, KeysInRangeAreTheEnginesCodes)
{
	EXPECT_FALSE(ComputeKeyInRange(0));
	EXPECT_FALSE(ComputeKeyInRange(-1));
	EXPECT_TRUE(ComputeKeyInRange(1));
	EXPECT_TRUE(ComputeKeyInRange(kNumKeys - 1));
	EXPECT_FALSE(ComputeKeyInRange(kNumKeys));
}

TEST(KeyInput, UnknownCaptureModesPassEveryKey)
{
	EXPECT_EQ(ComputeCaptureMode(kCapturePass), kCapturePass);
	EXPECT_EQ(ComputeCaptureMode(kCaptureListed), kCaptureListed);
	EXPECT_EQ(ComputeCaptureMode(kCaptureAll), kCaptureAll);
	EXPECT_EQ(ComputeCaptureMode(3), kCapturePass);
	EXPECT_EQ(ComputeCaptureMode(-1), kCapturePass);
}

TEST(KeyInput, CaptureTakesKeysOnlyInALevelAndNeverAReservedOne)
{
	EXPECT_TRUE(ComputeDownCaptured(kCaptureAll, false, false, true));
	EXPECT_TRUE(ComputeDownCaptured(kCaptureListed, true, false, true));
	EXPECT_FALSE(ComputeDownCaptured(kCaptureListed, false, false, true));
	EXPECT_FALSE(ComputeDownCaptured(kCapturePass, true, false, true));
	// [Doruk-Aksoy] The console's key always reaches it, so capture can never lock a player out.
	EXPECT_FALSE(ComputeDownCaptured(kCaptureAll, true, true, true));
	// [Doruk-Aksoy] An intermission's keys stay the bindings', or no one could go on.
	EXPECT_FALSE(ComputeDownCaptured(kCaptureAll, true, false, false));
}

TEST(KeyInput, EscapeAndTheConsolesKeyAreReserved)
{
	EXPECT_TRUE(ComputeKeyReserved(kEscape, nullptr));
	EXPECT_TRUE(ComputeKeyReserved(0x29, "toggleconsole"));
	EXPECT_TRUE(ComputeKeyReserved(0x29, "ToggleConsole"));
	EXPECT_FALSE(ComputeKeyReserved(kW, "+forward"));
	EXPECT_FALSE(ComputeKeyReserved(kW, nullptr));
	EXPECT_FALSE(ComputeKeyReserved(kW, "toggleconsolex"));
}

TEST(KeyInput, OnlyClientsideScriptsOffTheServerReadKeys)
{
	EXPECT_TRUE(ComputeKeyInputAllowed(false, true));
	EXPECT_FALSE(ComputeKeyInputAllowed(false, false));
	EXPECT_FALSE(ComputeKeyInputAllowed(true, true));
	EXPECT_FALSE(ComputeKeyInputAllowed(true, false));
}

TEST(KeyInput, TheConsoleAMenuOrChatTakeTheKeyboard)
{
	EXPECT_TRUE(ComputeGameHasKeys(false, false, false));
	EXPECT_FALSE(ComputeGameHasKeys(true, false, false));
	EXPECT_FALSE(ComputeGameHasKeys(false, true, false));
	EXPECT_FALSE(ComputeGameHasKeys(false, false, true));
}

TEST(KeyInput, KeyNamesComeFromTheTable)
{
	Names n;
	EXPECT_EQ(ComputeKeyName(n.table, kW), "w");
	EXPECT_EQ(ComputeKeyName(n.table, kMouse1), "mouse1");
	EXPECT_EQ(ComputeKeyName(n.table, 0x30), "#48");
	EXPECT_EQ(ComputeKeyName(n.table, 0), "");
	EXPECT_EQ(ComputeKeyName(n.table, kNumKeys), "");
}

TEST(KeyInput, NamesFindTheirKeysWithCaseIgnored)
{
	Names n;
	EXPECT_EQ(ComputeKeyFromName(n.table, "w"), kW);
	EXPECT_EQ(ComputeKeyFromName(n.table, "MOUSE1"), kMouse1);
	EXPECT_EQ(ComputeKeyFromName(n.table, "mouse"), 0);
	EXPECT_EQ(ComputeKeyFromName(n.table, "mouse12"), 0);
	EXPECT_EQ(ComputeKeyFromName(n.table, "nothing"), 0);
	EXPECT_EQ(ComputeKeyFromName(n.table, ""), 0);
	EXPECT_EQ(ComputeKeyFromName(n.table, nullptr), 0);
	EXPECT_EQ(ComputeKeyFromName(n.table, "#48"), 48);
	EXPECT_EQ(ComputeKeyFromName(n.table, "#0"), 0);
	EXPECT_EQ(ComputeKeyFromName(n.table, "#9999"), 0);
}

TEST(KeyInput, BoundKeysAreTheFirstAndSecondFound)
{
	EXPECT_EQ(ComputeBoundKey(2, kW, kE, 0), kW);
	EXPECT_EQ(ComputeBoundKey(2, kW, kE, 1), kE);
	EXPECT_EQ(ComputeBoundKey(1, kW, 0, 0), kW);
	EXPECT_EQ(ComputeBoundKey(1, kW, 0, 1), 0);
	EXPECT_EQ(ComputeBoundKey(0, 0, 0, 0), 0);
	EXPECT_EQ(ComputeBoundKey(2, kW, kE, 2), 0);
	EXPECT_EQ(ComputeBoundKey(2, kW, kE, -1), 0);
}

TEST(KeyInput, ATicSeesTheEventsSinceTheLastInOrder)
{
	KeyInputState s;
	EXPECT_FALSE(s.Offer(kKeyDown, kW, false, true));
	EXPECT_FALSE(s.Offer(kKeyDown, kMouse1, false, true));
	EXPECT_FALSE(s.Offer(kKeyUp, kW, false, true));
	// [Doruk-Aksoy] Nothing shows until the tic takes it.
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_FALSE(s.Held(kMouse1));
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 3);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyDown);
	EXPECT_EQ(s.EventField(0, kFieldKey), kW);
	EXPECT_EQ(s.EventField(1, kFieldKey), kMouse1);
	EXPECT_EQ(s.EventField(2, kFieldType), kKeyUp);
	EXPECT_EQ(s.EventField(2, kFieldKey), kW);
	EXPECT_FALSE(s.Held(kW));
	EXPECT_TRUE(s.Held(kMouse1));
	// [Doruk-Aksoy] The next tic sees only its own events, and the key still held.
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_TRUE(s.Held(kMouse1));
}

TEST(KeyInput, FieldsOutOfRangeReadZero)
{
	KeyInputState s;
	s.Offer(kKeyDown, kW, false, true);
	s.TakeForTic();
	EXPECT_EQ(s.EventField(-1, kFieldKey), 0);
	EXPECT_EQ(s.EventField(1, kFieldKey), 0);
	EXPECT_EQ(s.EventField(0, 7), 0);
	EXPECT_FALSE(s.Held(0));
	EXPECT_FALSE(s.Held(kNumKeys));
}

TEST(KeyInput, KeysOutOfRangeAndOtherTypesAreIgnored)
{
	KeyInputState s;
	s.SetCaptureMode(kCaptureAll);
	EXPECT_FALSE(s.Offer(kKeyDown, 0, false, true));
	EXPECT_FALSE(s.Offer(kKeyDown, kNumKeys, false, true));
	EXPECT_FALSE(s.Offer(7, kW, false, true));
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
}

TEST(KeyInput, AnUpWithNoDownSeenMakesNoEvent)
{
	KeyInputState s;
	EXPECT_FALSE(s.Offer(kKeyUp, kW, false, true));
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
}

TEST(KeyInput, EventsPastATicsRoomAreDroppedAndCounted)
{
	KeyInputState s;
	for (int i = 0; i < kMaxEvents + 3; i++)
		s.Offer(i % 2 == 0 ? kKeyDown : kKeyUp, kW, false, true);
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), kMaxEvents);
	EXPECT_EQ(s.Dropped(), 3);
	// [Doruk-Aksoy] Held keys stay right even when events are dropped.
	EXPECT_TRUE(s.Held(kW));
}

TEST(KeyInput, CaptureAllKeepsEveryDownAndItsUpFromTheBindings)
{
	KeyInputState s;
	EXPECT_EQ(s.SetCaptureMode(kCaptureAll), kCapturePass);
	EXPECT_TRUE(s.Offer(kKeyDown, kW, false, true));
	EXPECT_TRUE(s.Offer(kKeyUp, kW, false, true));
	// [Doruk-Aksoy] Scripts still see captured keys.
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 2);
}

TEST(KeyInput, ListedCaptureTakesOnlyTheListedKeys)
{
	KeyInputState s;
	s.SetCaptureMode(kCaptureListed);
	EXPECT_FALSE(s.SetKeyCaptured(kE, true));
	EXPECT_TRUE(s.Offer(kKeyDown, kE, false, true));
	EXPECT_FALSE(s.Offer(kKeyDown, kW, false, true));
	EXPECT_TRUE(s.SetKeyCaptured(kE, false));
	EXPECT_FALSE(s.SetKeyCaptured(0, true));
}

TEST(KeyInput, AnUpGoesWhereItsDownWent)
{
	KeyInputState s;
	// [Doruk-Aksoy] Down to the bindings, then capture: the up still reaches them, or +attack would stick.
	EXPECT_FALSE(s.Offer(kKeyDown, kW, false, true));
	s.SetCaptureMode(kCaptureAll);
	EXPECT_FALSE(s.Offer(kKeyUp, kW, false, true));
	// [Doruk-Aksoy] Down captured, then capture off: the bindings never see the stray up.
	EXPECT_TRUE(s.Offer(kKeyDown, kE, false, true));
	s.SetCaptureMode(kCapturePass);
	EXPECT_TRUE(s.Offer(kKeyUp, kE, false, true));
}

TEST(KeyInput, ReservedKeysAndOtherStatesAreNeverCaptured)
{
	KeyInputState s;
	s.SetCaptureMode(kCaptureAll);
	EXPECT_FALSE(s.Offer(kKeyDown, kW, true, true));
	EXPECT_FALSE(s.Offer(kKeyDown, kE, false, false));
}

TEST(KeyInput, TakingTheKeyboardLetsGoOfEveryHeldKey)
{
	KeyInputState s;
	s.Offer(kKeyDown, kW, false, true);
	s.Offer(kKeyDown, kMouse1, false, true);
	s.SetGameHasKeys(true);
	s.TakeForTic();
	EXPECT_TRUE(s.Held(kW));
	s.SetGameHasKeys(false);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 2);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyUp);
	EXPECT_EQ(s.EventField(0, kFieldKey), kW);
	EXPECT_EQ(s.EventField(1, kFieldKey), kMouse1);
	EXPECT_FALSE(s.Held(kW));
	// [Doruk-Aksoy] Asking again while it stays taken makes no more events.
	s.SetGameHasKeys(false);
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
}

TEST(KeyInput, AUpAfterTheKeyboardWasTakenStillGoesWhereItsDownWent)
{
	KeyInputState s;
	s.SetCaptureMode(kCaptureAll);
	EXPECT_TRUE(s.Offer(kKeyDown, kW, false, true));
	s.SetGameHasKeys(false);
	EXPECT_TRUE(s.Offer(kKeyUp, kW, false, true));
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 2);
}

TEST(KeyInput, ALevelsSetupDropsCaptureAndWaitingEvents)
{
	KeyInputState s;
	s.SetCaptureMode(kCaptureListed);
	s.SetKeyCaptured(kE, true);
	s.Offer(kKeyDown, kW, false, true);
	s.TakeForTic();
	s.Offer(kKeyDown, kE, false, true);
	s.ResetForLevel();
	EXPECT_EQ(s.CaptureMode(), kCapturePass);
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_FALSE(s.Held(kW));
	s.SetCaptureMode(kCaptureListed);
	EXPECT_FALSE(s.Offer(kKeyDown, kE, false, true));
	// [Doruk-Aksoy] The hands still hold W, so the next tic says so.
	s.TakeForTic();
	EXPECT_TRUE(s.Held(kW));
	EXPECT_EQ(s.EventCount(), 1);
}

TEST(KeyInput, CallsRunTheFunctionsForAllowedScripts)
{
	KeyInputState s;
	const int none[1] = { 0 };
	const int listed[1] = { kCaptureListed };
	EXPECT_EQ(ComputeKeyCall(s, kCaptureKeys, listed, 1, true), kCapturePass);
	EXPECT_EQ(ComputeKeyCall(s, kCaptureKeys, none, 0, true), kCaptureListed);
	const int captureE[2] = { kE, 1 };
	EXPECT_EQ(ComputeKeyCall(s, kCaptureKey, captureE, 2, true), 0);
	EXPECT_EQ(ComputeKeyCall(s, kCaptureKey, captureE, 2, true), 1);
	EXPECT_EQ(ComputeKeyCall(s, kCaptureKey, captureE, 1, true), 0);
	EXPECT_TRUE(s.Offer(kKeyDown, kE, false, true));
	s.TakeForTic();
	EXPECT_EQ(ComputeKeyCall(s, kKeyEventCount, none, 0, true), 1);
	const int firstKey[2] = { 0, kFieldKey };
	EXPECT_EQ(ComputeKeyCall(s, kKeyEvent, firstKey, 2, true), kE);
	EXPECT_EQ(ComputeKeyCall(s, kKeyEvent, firstKey, 1, true), 0);
	const int e[1] = { kE };
	EXPECT_EQ(ComputeKeyCall(s, kKeyHeld, e, 1, true), 1);
	EXPECT_EQ(ComputeKeyCall(s, kKeyHeld, e, 0, true), 0);
	EXPECT_EQ(ComputeKeyCall(s, kKeyName, e, 1, true), 0);
}

TEST(KeyInput, ScriptsNotAllowedReadNothingAndCaptureNothing)
{
	KeyInputState s;
	s.Offer(kKeyDown, kW, false, true);
	s.TakeForTic();
	const int none[1] = { 0 };
	const int all[1] = { kCaptureAll };
	EXPECT_EQ(ComputeKeyCall(s, kKeyEventCount, none, 0, false), 0);
	EXPECT_EQ(ComputeKeyCall(s, kCaptureKeys, all, 1, false), 0);
	EXPECT_EQ(s.CaptureMode(), kCapturePass);
}

} // namespace
