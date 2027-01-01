#include <gtest/gtest.h>

#include "keyinput_compute.h"

using namespace zx::keyinput;

namespace {

const int kW = 0x11;
const int kE = 0x12;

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

TEST(KeyInput, UiNumbersAreFixed)
{
	EXPECT_EQ(kSetUiMode, 24138);
	EXPECT_EQ(kUiCursor, 24139);
	EXPECT_EQ(kKeyRepeat, 3);
	EXPECT_EQ(kKeyChar, 4);
	EXPECT_EQ(kMouseMove, 5);
	EXPECT_EQ(kFieldX, 2);
	EXPECT_EQ(kFieldY, 3);
	EXPECT_EQ(kFieldMods, 4);
	EXPECT_EQ(kUiOff, 0);
	EXPECT_EQ(kUiKeys, 1);
	EXPECT_EQ(kUiMouse, 2);
	EXPECT_EQ(kUiModKeys, 4);
}

TEST(KeyInput, GuiKeysAreTheRawKeysTheyCameFrom)
{
	// [Doruk-Aksoy] Letters either case, digits, punctuation and the GK_ codes land on the DIK codes the raw stream uses.
	EXPECT_EQ(ComputeGuiKey('J'), 0x24);
	EXPECT_EQ(ComputeGuiKey('j'), 0x24);
	EXPECT_EQ(ComputeGuiKey('Q'), 0x10);
	EXPECT_EQ(ComputeGuiKey('A'), 0x1E);
	EXPECT_EQ(ComputeGuiKey('M'), 0x32);
	EXPECT_EQ(ComputeGuiKey('1'), 0x02);
	EXPECT_EQ(ComputeGuiKey('0'), 0x0B);
	EXPECT_EQ(ComputeGuiKey('`'), 0x29);
	EXPECT_EQ(ComputeGuiKey(' '), 0x39);
	EXPECT_EQ(ComputeGuiKey('\''), 0x28);
	EXPECT_EQ(ComputeGuiKey('*'), 0x37);
	EXPECT_EQ(ComputeGuiKey('+'), 0x4E);
	EXPECT_EQ(ComputeGuiKey(','), 0x33);
	EXPECT_EQ(ComputeGuiKey('-'), 0x0C);
	EXPECT_EQ(ComputeGuiKey('.'), 0x34);
	EXPECT_EQ(ComputeGuiKey('/'), 0x35);
	EXPECT_EQ(ComputeGuiKey(';'), 0x27);
	EXPECT_EQ(ComputeGuiKey('='), 0x0D);
	EXPECT_EQ(ComputeGuiKey('['), 0x1A);
	EXPECT_EQ(ComputeGuiKey('\\'), 0x2B);
	EXPECT_EQ(ComputeGuiKey(']'), 0x1B);
	const int gk[][2] = {
		{ 1, 0xD1 }, { 2, 0xC9 }, { 3, 0xC7 }, { 4, 0xCF }, { 5, 0xCB }, { 6, 0xCD }, { 8, 0x0E }, { 9, 0x0F },
		{ 10, 0xD0 }, { 11, 0xC8 }, { 13, 0x1C }, { 14, 0x3B }, { 23, 0x44 }, { 24, 0x57 }, { 25, 0x58 },
		{ 26, 0xD3 }, { 27, kEscape }, { 30, 0xEA },
	};
	for (const auto &pair : gk)
		EXPECT_EQ(ComputeGuiKey(pair[0]), pair[1]) << pair[0];
	EXPECT_EQ(ComputeGuiKey(0), 0);
	EXPECT_EQ(ComputeGuiKey(7), 0);
	EXPECT_EQ(ComputeGuiKey('!'), 0);
	EXPECT_EQ(ComputeGuiKey(128 + 'J'), 0);
	EXPECT_EQ(ComputeGuiKey(-1), 0);
}

TEST(KeyInput, GuiEventsReadAsAScriptsEvents)
{
	UiEvent e = ComputeUiEvent(kGuiKeyDown, 'J');
	EXPECT_EQ(e.type, kKeyDown);
	EXPECT_EQ(e.key, 0x24);
	EXPECT_FALSE(e.positioned);
	EXPECT_EQ(ComputeUiEvent(kGuiKeyRepeat, 'J').type, kKeyRepeat);
	EXPECT_EQ(ComputeUiEvent(kGuiKeyUp, 'J').type, kKeyUp);
	EXPECT_EQ(ComputeUiEvent(kGuiKeyDown, 0).type, 0);
	e = ComputeUiEvent(kGuiChar, 'j');
	EXPECT_EQ(e.type, kKeyChar);
	EXPECT_EQ(e.key, 'j');
	EXPECT_EQ(ComputeUiEvent(kGuiChar, 0).type, 0);
	e = ComputeUiEvent(kGuiMouseMove, 0);
	EXPECT_EQ(e.type, kMouseMove);
	EXPECT_TRUE(e.positioned);
	EXPECT_EQ(ComputeUiEvent(5, 0).type, 0);
	EXPECT_EQ(ComputeUiEvent(0, 'J').type, 0);
	EXPECT_EQ(ComputeUiEvent(24, 0).type, 0);
}

TEST(KeyInput, MouseButtonsAreTheMouseKeys)
{
	// [Doruk-Aksoy] Left, middle, right in EV_GUI order (down, up, double-click), then back and forward (down, up).
	const int expected[][3] = {
		{ 7, kKeyDown, kMouse1 }, { 8, kKeyUp, kMouse1 }, { 9, kKeyDown, kMouse1 },
		{ 10, kKeyDown, kMouse3 }, { 11, kKeyUp, kMouse3 }, { 12, kKeyDown, kMouse3 },
		{ 13, kKeyDown, kMouse2 }, { 14, kKeyUp, kMouse2 }, { 15, kKeyDown, kMouse2 },
		{ 20, kKeyDown, kMouse4 }, { 21, kKeyUp, kMouse4 }, { 22, kKeyDown, kMouse5 }, { 23, kKeyUp, kMouse5 },
	};
	for (const auto &row : expected)
	{
		const UiEvent e = ComputeUiEvent(row[0], 0);
		EXPECT_EQ(e.type, row[1]) << row[0];
		EXPECT_EQ(e.key, row[2]) << row[0];
		EXPECT_TRUE(e.positioned) << row[0];
		EXPECT_FALSE(e.alsoUp) << row[0];
	}
	for (int step = 0; step < 4; step++)
	{
		const UiEvent e = ComputeUiEvent(kGuiWheelUp + step, 0);
		EXPECT_EQ(e.type, kKeyDown);
		EXPECT_EQ(e.key, kWheelUp + step);
		EXPECT_FALSE(e.positioned);
		EXPECT_TRUE(e.alsoUp);
	}
}

TEST(KeyInput, UiModesKeepKnownBitsAndTheCursorBringsTheKeys)
{
	EXPECT_EQ(ComputeUiMode(kUiOff, true), kUiOff);
	EXPECT_EQ(ComputeUiMode(kUiKeys, true), kUiKeys);
	EXPECT_EQ(ComputeUiMode(kUiMouse, true), kUiKeys | kUiMouse);
	EXPECT_EQ(ComputeUiMode(kUiKeys | kUiMouse | 16, true), kUiKeys | kUiMouse);
	EXPECT_EQ(ComputeUiMode(kUiModKeys, true), kUiKeys | kUiModKeys);
	EXPECT_EQ(ComputeUiMode(kUiMouse | kUiModKeys | 16, true), kUiKeys | kUiMouse | kUiModKeys);
	EXPECT_EQ(ComputeUiMode(16, true), kUiOff);
}

TEST(KeyInput, ThePointerModeComesAloneAndOnlyWhereThereIsAPointer)
{
	EXPECT_EQ(kUiPointer, 8);
	EXPECT_EQ(ComputeUiMode(kUiPointer, true), kUiPointer);
	EXPECT_EQ(ComputeUiMode(kUiPointer | 16, true), kUiPointer);
	EXPECT_EQ(ComputeUiMode(kUiPointer, false), kUiOff);
	EXPECT_EQ(ComputeUiMode(kUiPointer | kUiKeys, true), kUiKeys);
	EXPECT_EQ(ComputeUiMode(kUiPointer | kUiMouse, true), kUiKeys | kUiMouse);
	EXPECT_EQ(ComputeUiMode(kUiPointer | kUiModKeys, true), kUiKeys | kUiModKeys);
	EXPECT_EQ(ComputeUiMode(kUiPointer | kUiMouse, false), kUiKeys | kUiMouse);
}

TEST(KeyInput, ThePointerModeWantsNeitherGuiCaptureNorTheMousesClicks)
{
	KeyInputState s;
	EXPECT_FALSE(s.WantsPointer(true, true));
	EXPECT_EQ(s.SetUiMode(kUiPointer), kUiOff);
	EXPECT_TRUE(s.WantsPointer(true, true));
	EXPECT_FALSE(s.WantsPointer(false, true));
	EXPECT_FALSE(s.WantsPointer(true, false));
	EXPECT_FALSE(s.WantsGui(true, true));
	EXPECT_FALSE(s.WantsCursor(true, true));
	EXPECT_FALSE(s.WantsModKeys(true, true));
	s.SetUiMode(kUiMouse);
	EXPECT_FALSE(s.WantsPointer(true, true));
	EXPECT_TRUE(s.WantsCursor(true, true));
	s.SetPointerAllowed(false);
	s.SetUiMode(kUiPointer);
	EXPECT_EQ(s.UiMode(), kUiOff);
}

TEST(KeyInput, ThePointerModeLeavesHeldKeysAndTheBindingsAlone)
{
	// [Doruk-Aksoy] A wheel held open by a mouse button: its down turns the mode on, and its up comes once and still reaches the bindings.
	KeyInputState s;
	EXPECT_FALSE(s.Offer(kKeyDown, kW, false, true));
	EXPECT_FALSE(s.Offer(kKeyDown, kMouse2, false, true));
	s.TakeForTic();
	s.SetUiMode(kUiPointer);
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_TRUE(s.Held(kW));
	EXPECT_TRUE(s.Held(kMouse2));
	EXPECT_FALSE(s.Offer(kKeyDown, kMouse1, false, true));
	EXPECT_FALSE(s.Offer(kKeyUp, kMouse2, false, true));
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 2);
	EXPECT_EQ(s.EventField(1, kFieldType), kKeyUp);
	EXPECT_EQ(s.EventField(1, kFieldKey), kMouse2);
	s.SetUiMode(kUiOff);
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_TRUE(s.Held(kW));
	EXPECT_TRUE(s.Held(kMouse1));
	// [Doruk-Aksoy] A script that wants the click takes it, and its up with it.
	s.SetUiMode(kUiPointer);
	s.SetCaptureMode(kCaptureListed);
	s.SetKeyCaptured(kMouse3, true);
	EXPECT_TRUE(s.Offer(kKeyDown, kMouse3, false, true));
	EXPECT_TRUE(s.Offer(kKeyUp, kMouse3, false, true));
}

TEST(KeyInput, ThePointerStartsInTheMiddleAndItsMovesCome)
{
	KeyInputState s;
	s.MoveCursor(100, 200);
	s.TakeForTic();
	s.SetUiMode(kUiPointer);
	EXPECT_EQ(s.PointerSession(), 1);
	EXPECT_EQ(s.Cursor(0), kCursorOne / 2);
	EXPECT_EQ(s.Cursor(1), kCursorOne / 2);
	s.TakeForTic();
	EXPECT_EQ(s.Cursor(0), kCursorOne / 2);
	s.Offer(kKeyDown, kRShift, false, true);
	s.Offer(kKeyDown, kLAlt, false, true);
	s.MoveCursor(300, 400);
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiMouseMove, 0), 0, true));
	EXPECT_FALSE(s.OfferUi(ComputeUiEvent(kGuiMouseMove, 0), 0, false));
	// [Doruk-Aksoy] No other GUI event is the mode's.
	EXPECT_FALSE(s.OfferUi(ComputeUiEvent(kGuiKeyDown, 'J'), 0, true));
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 3);
	EXPECT_EQ(s.EventField(2, kFieldType), kMouseMove);
	EXPECT_EQ(s.EventField(2, kFieldX), 300);
	EXPECT_EQ(s.EventField(2, kFieldY), 400);
	EXPECT_EQ(s.EventField(2, kFieldMods), 5);
	EXPECT_EQ(s.Cursor(1), 400);
	// [Doruk-Aksoy] Asking again for the mode it has moves nothing; turning it on anew starts in the middle.
	s.SetUiMode(kUiPointer);
	EXPECT_EQ(s.PointerSession(), 1);
	EXPECT_EQ(s.Cursor(0), 300);
	s.SetUiMode(kUiOff);
	s.SetUiMode(kUiPointer);
	EXPECT_EQ(s.PointerSession(), 2);
	EXPECT_EQ(s.Cursor(0), kCursorOne / 2);
	s.ResetForLevel();
	EXPECT_EQ(s.UiMode(), kUiOff);
}

TEST(KeyInput, TakingTheKeysFromThePointerModeLetsGoOfThem)
{
	KeyInputState s;
	s.SetUiMode(kUiPointer);
	s.Offer(kKeyDown, kW, false, true);
	s.SetUiMode(kUiMouse);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 2);
	EXPECT_EQ(s.EventField(1, kFieldType), kKeyUp);
	EXPECT_FALSE(s.Held(kW));
}

TEST(KeyInput, CursorFractionsSpanTheScreen)
{
	EXPECT_EQ(ComputeCursorFraction(0, 640), 0);
	EXPECT_EQ(ComputeCursorFraction(-5, 640), 0);
	EXPECT_EQ(ComputeCursorFraction(320, 640), kCursorOne / 2);
	EXPECT_EQ(ComputeCursorFraction(160, 640), kCursorOne / 4);
	EXPECT_EQ(ComputeCursorFraction(640, 640), kCursorOne);
	EXPECT_EQ(ComputeCursorFraction(900, 640), kCursorOne);
	EXPECT_EQ(ComputeCursorFraction(10, 0), kCursorOne / 2);
}

TEST(KeyInput, TheNativeMouseFollowsTheEngineOrTheScriptsCursor)
{
	EXPECT_TRUE(ComputeNativeMouseGui(true, false, false));
	EXPECT_FALSE(ComputeNativeMouseGui(true, true, false));
	EXPECT_TRUE(ComputeNativeMouseGui(true, true, true));
	EXPECT_FALSE(ComputeNativeMouseGui(false, false, false));
	EXPECT_TRUE(ComputeNativeMouseGui(false, false, true));
}

TEST(KeyInput, OnlyAReservedKeyGoingDownGoesOnFromUiMode)
{
	EXPECT_TRUE(ComputeUiReplay(kKeyDown, true));
	EXPECT_FALSE(ComputeUiReplay(kKeyUp, true));
	EXPECT_FALSE(ComputeUiReplay(kKeyRepeat, true));
	EXPECT_FALSE(ComputeUiReplay(kKeyDown, false));
}

TEST(KeyInput, UiEventsAreTheScriptsOnlyInUiModeInALevel)
{
	KeyInputState s;
	const UiEvent down = ComputeUiEvent(kGuiKeyDown, 'J');
	EXPECT_FALSE(s.OfferUi(down, 0, true));
	EXPECT_FALSE(s.WantsGui(true, true));
	EXPECT_EQ(s.SetUiMode(kUiKeys), kUiOff);
	EXPECT_TRUE(s.WantsGui(true, true));
	EXPECT_FALSE(s.WantsGui(false, true));
	EXPECT_FALSE(s.WantsGui(true, false));
	EXPECT_FALSE(s.WantsCursor(true, true));
	EXPECT_FALSE(s.OfferUi(down, 0, false));
	EXPECT_TRUE(s.OfferUi(down, 31, true));
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 1);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyDown);
	EXPECT_EQ(s.EventField(0, kFieldKey), 0x24);
	EXPECT_EQ(s.EventField(0, kFieldMods), kModsMask);
	EXPECT_TRUE(s.Held(0x24));
	EXPECT_EQ(s.SetUiMode(kUiMouse), kUiKeys);
	EXPECT_TRUE(s.WantsCursor(true, true));
	EXPECT_FALSE(s.WantsCursor(true, false));
	EXPECT_EQ(s.UiMode(), kUiKeys | kUiMouse);
}

TEST(KeyInput, UiKeysRepeatTypeAndGoUpOnlyOnce)
{
	KeyInputState s;
	s.SetUiMode(kUiKeys);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, 'J'), 0, true);
	s.OfferUi(ComputeUiEvent(kGuiChar, 'j'), 0, true);
	s.OfferUi(ComputeUiEvent(kGuiKeyRepeat, 'J'), 0, true);
	s.OfferUi(ComputeUiEvent(kGuiKeyUp, 'J'), 0, true);
	s.OfferUi(ComputeUiEvent(kGuiKeyUp, 'J'), 0, true);
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiKeyDown, 0), 0, true));
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 4);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyDown);
	EXPECT_EQ(s.EventField(1, kFieldType), kKeyChar);
	EXPECT_EQ(s.EventField(1, kFieldKey), 'j');
	EXPECT_EQ(s.EventField(2, kFieldType), kKeyRepeat);
	EXPECT_EQ(s.EventField(3, kFieldType), kKeyUp);
	EXPECT_FALSE(s.Held(0x24));
}

TEST(KeyInput, AUiDownsRawUpStaysFromTheBindings)
{
	// [Doruk-Aksoy] The bindings never saw the down, so the up that comes raw once UI mode ends is kept from them too.
	KeyInputState s;
	s.SetUiMode(kUiKeys);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, 'J'), 0, true);
	s.SetUiMode(kUiOff);
	EXPECT_TRUE(s.Offer(kKeyUp, 0x24, false, true));
	EXPECT_FALSE(s.Offer(kKeyUp, 0x24, false, true));
}

TEST(KeyInput, WithoutTheCursorTheMouseIsNobodys)
{
	KeyInputState s;
	s.SetUiMode(kUiKeys);
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiLButtonDown, 0), 0, true));
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiWheelUp, 0), 0, true));
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiMouseMove, 0), 0, true));
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_FALSE(s.Held(kMouse1));
}

TEST(KeyInput, TheWheelPressesAndReleasesAtOnce)
{
	KeyInputState s;
	s.SetUiMode(kUiMouse);
	s.OfferUi(ComputeUiEvent(kGuiWheelUp + 1, 0), 0, true);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 2);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyDown);
	EXPECT_EQ(s.EventField(0, kFieldKey), kWheelUp + 1);
	EXPECT_EQ(s.EventField(1, kFieldType), kKeyUp);
	EXPECT_FALSE(s.Held(kWheelUp + 1));
	EXPECT_FALSE(s.Offer(kKeyUp, kWheelUp + 1, false, true));
}

TEST(KeyInput, EventsCarryTheCursorAndMovesFoldTogether)
{
	KeyInputState s;
	s.SetUiMode(kUiMouse);
	s.MoveCursor(100, 200);
	s.OfferUi(ComputeUiEvent(kGuiMouseMove, 0), 0, true);
	s.MoveCursor(300, 400);
	s.OfferUi(ComputeUiEvent(kGuiMouseMove, 0), 0, true);
	s.OfferUi(ComputeUiEvent(kGuiLButtonDown, 0), 0, true);
	s.MoveCursor(500, 600);
	s.OfferUi(ComputeUiEvent(kGuiMouseMove, 0), 0, true);
	EXPECT_EQ(s.Cursor(0), kCursorOne / 2);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 3);
	EXPECT_EQ(s.EventField(0, kFieldType), kMouseMove);
	EXPECT_EQ(s.EventField(0, kFieldX), 300);
	EXPECT_EQ(s.EventField(0, kFieldY), 400);
	EXPECT_EQ(s.EventField(1, kFieldKey), kMouse1);
	EXPECT_EQ(s.EventField(1, kFieldX), 300);
	EXPECT_EQ(s.EventField(2, kFieldX), 500);
	EXPECT_EQ(s.Cursor(0), 500);
	EXPECT_EQ(s.Cursor(1), 600);
	EXPECT_EQ(s.Cursor(2), 0);
	EXPECT_TRUE(s.Held(kMouse1));
}

TEST(KeyInput, SwitchingUiModeLetsGoOfHeldKeys)
{
	KeyInputState s;
	s.Offer(kKeyDown, kW, false, true);
	EXPECT_EQ(s.SetUiMode(kUiKeys), kUiOff);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, 'J'), 0, true);
	// [Doruk-Aksoy] Adding the cursor keeps the keys on, so J stays held.
	s.SetUiMode(kUiMouse);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 3);
	EXPECT_EQ(s.EventField(1, kFieldType), kKeyUp);
	EXPECT_EQ(s.EventField(1, kFieldKey), kW);
	EXPECT_TRUE(s.Held(0x24));
	s.SetUiMode(kUiOff);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 1);
	EXPECT_EQ(s.EventField(0, kFieldKey), 0x24);
	EXPECT_FALSE(s.Held(0x24));
}

TEST(KeyInput, ALevelsSetupEndsUiModeAndCentresTheCursor)
{
	KeyInputState s;
	s.SetUiMode(kUiMouse);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, 'J'), 0, true);
	s.MoveCursor(1, 2);
	s.TakeForTic();
	s.ResetForLevel();
	EXPECT_EQ(s.UiMode(), kUiOff);
	EXPECT_EQ(s.Cursor(0), kCursorOne / 2);
	EXPECT_EQ(s.Cursor(1), kCursorOne / 2);
	EXPECT_EQ(s.EventCount(), 0);
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_FALSE(s.Held(0x24));
}

TEST(KeyInput, CallsSetUiModeAndReadTheCursor)
{
	KeyInputState s;
	const int none[1] = { 0 };
	const int mouse[1] = { kUiMouse };
	EXPECT_EQ(ComputeKeyCall(s, kSetUiMode, mouse, 1, true), kUiOff);
	EXPECT_EQ(ComputeKeyCall(s, kSetUiMode, none, 0, true), kUiKeys | kUiMouse);
	s.MoveCursor(7, 9);
	s.TakeForTic();
	const int y[1] = { 1 };
	EXPECT_EQ(ComputeKeyCall(s, kUiCursor, y, 1, true), 9);
	EXPECT_EQ(ComputeKeyCall(s, kUiCursor, y, 0, true), 0);
	EXPECT_EQ(ComputeKeyCall(s, kKeyHeld, y, 0, true), 0);
	EXPECT_EQ(ComputeKeyCall(s, kKeyHeld, y, 1, true), 0);
	EXPECT_EQ(ComputeKeyCall(s, kSetUiMode, none, 1, false), 0);
	EXPECT_EQ(s.UiMode(), kUiKeys | kUiMouse);
}

TEST(KeyInput, ModifierKeysAreTheirBindingNamesKeys)
{
	EXPECT_EQ(ComputeModifierBit(kLShift), 1);
	EXPECT_EQ(ComputeModifierBit(kRShift), 1);
	EXPECT_EQ(ComputeModifierBit(kLCtrl), 2);
	EXPECT_EQ(ComputeModifierBit(kRCtrl), 2);
	EXPECT_EQ(ComputeModifierBit(kLAlt), 4);
	EXPECT_EQ(ComputeModifierBit(kRAlt), 4);
	EXPECT_EQ(ComputeModifierBit(0x24), 0);
	EXPECT_EQ(ComputeModifierTwin(kLShift), kRShift);
	EXPECT_EQ(ComputeModifierTwin(kRShift), kLShift);
	EXPECT_EQ(ComputeModifierTwin(kLCtrl), kRCtrl);
	EXPECT_EQ(ComputeModifierTwin(kRCtrl), kLCtrl);
	EXPECT_EQ(ComputeModifierTwin(kLAlt), kRAlt);
	EXPECT_EQ(ComputeModifierTwin(kRAlt), kLAlt);
	EXPECT_EQ(ComputeModifierTwin(0x24), 0);
}

TEST(KeyInput, WindowsModifierMessagesTellLeftFromRight)
{
	// [Doruk-Aksoy] VK_SHIFT by its scan code, VK_CONTROL and VK_MENU by the extended bit, VK_LSHIFT-VK_RMENU directly.
	EXPECT_EQ(ComputeWinModifierKey(0x10, 0x2A, false), kLShift);
	EXPECT_EQ(ComputeWinModifierKey(0x10, 0x36, false), kRShift);
	EXPECT_EQ(ComputeWinModifierKey(0x11, 0x1D, false), kLCtrl);
	EXPECT_EQ(ComputeWinModifierKey(0x11, 0x1D, true), kRCtrl);
	EXPECT_EQ(ComputeWinModifierKey(0x12, 0x38, false), kLAlt);
	EXPECT_EQ(ComputeWinModifierKey(0x12, 0x38, true), kRAlt);
	EXPECT_EQ(ComputeWinModifierKey(0xA0, 0, false), kLShift);
	EXPECT_EQ(ComputeWinModifierKey(0xA1, 0, false), kRShift);
	EXPECT_EQ(ComputeWinModifierKey(0xA2, 0, false), kLCtrl);
	EXPECT_EQ(ComputeWinModifierKey(0xA3, 0, false), kRCtrl);
	EXPECT_EQ(ComputeWinModifierKey(0xA4, 0, false), kLAlt);
	EXPECT_EQ(ComputeWinModifierKey(0xA5, 0, false), kRAlt);
	EXPECT_EQ(ComputeWinModifierKey('J', 0x24, false), 0);
}

TEST(KeyInput, SdlModifierScancodesTellLeftFromRight)
{
	EXPECT_EQ(ComputeSdlModifierKey(224), kLCtrl);
	EXPECT_EQ(ComputeSdlModifierKey(225), kLShift);
	EXPECT_EQ(ComputeSdlModifierKey(226), kLAlt);
	EXPECT_EQ(ComputeSdlModifierKey(227), 0);
	EXPECT_EQ(ComputeSdlModifierKey(228), kRCtrl);
	EXPECT_EQ(ComputeSdlModifierKey(229), kRShift);
	EXPECT_EQ(ComputeSdlModifierKey(230), kRAlt);
	EXPECT_EQ(ComputeSdlModifierKey(4), 0);
}

TEST(KeyInput, GuiModifierCodesAreTheirKeysAndDropRepeats)
{
	EXPECT_EQ(ComputeGuiKey(kGuiKeyBase + kLAlt), kLAlt);
	EXPECT_EQ(ComputeGuiKey(kGuiKeyBase + kRCtrl), kRCtrl);
	// [Doruk-Aksoy] Only the six modifiers ride on the base; any other key there is nothing.
	EXPECT_EQ(ComputeGuiKey(kGuiKeyBase + 0x24), 0x24);
	EXPECT_EQ(ComputeGuiKey(kGuiKeyBase + kNumKeys), 0);
	EXPECT_LE(kGuiKeyBase + kNumKeys, 0x7FFF);
	const UiEvent down = ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kRShift);
	EXPECT_EQ(down.type, kKeyDown);
	EXPECT_EQ(down.key, kRShift);
	EXPECT_EQ(ComputeUiEvent(kGuiKeyUp, kGuiKeyBase + kRShift).type, kKeyUp);
	EXPECT_EQ(ComputeUiEvent(kGuiKeyRepeat, kGuiKeyBase + kRShift).type, 0);
}

TEST(KeyInput, ModifiersReachTheScriptOnlyWithTheFlag)
{
	KeyInputState s;
	s.SetUiMode(kUiKeys);
	EXPECT_FALSE(s.WantsModKeys(true, true));
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kLAlt), 0, true));
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_FALSE(s.Held(kLAlt));
	EXPECT_EQ(s.SetUiMode(kUiModKeys), kUiKeys);
	EXPECT_TRUE(s.WantsModKeys(true, true));
	EXPECT_FALSE(s.WantsModKeys(false, true));
	EXPECT_FALSE(s.WantsModKeys(true, false));
	// [Doruk-Aksoy] The bit is set on the down and clear on the up, as a script reading only the event expects.
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kLAlt), 0, true));
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 1);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyDown);
	EXPECT_EQ(s.EventField(0, kFieldKey), kLAlt);
	EXPECT_EQ(s.EventField(0, kFieldMods), 4);
	EXPECT_TRUE(s.Held(kLAlt));
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiKeyUp, kGuiKeyBase + kLAlt), 4, true));
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 1);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyUp);
	EXPECT_EQ(s.EventField(0, kFieldKey), kLAlt);
	EXPECT_EQ(s.EventField(0, kFieldMods), 0);
	EXPECT_FALSE(s.Held(kLAlt));
}

TEST(KeyInput, AModifiersBitStaysWhileItsTwinIsDown)
{
	KeyInputState s;
	s.SetUiMode(kUiModKeys);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kLShift), 0, true);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kRShift), 1, true);
	s.OfferUi(ComputeUiEvent(kGuiKeyUp, kGuiKeyBase + kLShift), 1, true);
	s.OfferUi(ComputeUiEvent(kGuiKeyUp, kGuiKeyBase + kRShift), 1, true);
	// [Doruk-Aksoy] An up of a key never seen down says nothing.
	s.OfferUi(ComputeUiEvent(kGuiKeyUp, kGuiKeyBase + kRShift), 0, true);
	// [Doruk-Aksoy] AltGr comes as left Ctrl with right Alt, each its own key.
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kLCtrl), 0, true);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kRAlt), 2, true);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 6);
	EXPECT_EQ(s.EventField(0, kFieldMods), 1);
	EXPECT_EQ(s.EventField(1, kFieldMods), 1);
	EXPECT_EQ(s.EventField(2, kFieldKey), kLShift);
	EXPECT_EQ(s.EventField(2, kFieldMods), 1);
	EXPECT_EQ(s.EventField(3, kFieldKey), kRShift);
	EXPECT_EQ(s.EventField(3, kFieldMods), 0);
	EXPECT_EQ(s.EventField(4, kFieldMods), 2);
	EXPECT_EQ(s.EventField(5, kFieldKey), kRAlt);
	EXPECT_EQ(s.EventField(5, kFieldMods), 6);
	EXPECT_TRUE(s.Held(kLCtrl));
	EXPECT_TRUE(s.Held(kRAlt));
}

TEST(KeyInput, DroppingTheFlagLetsGoOfModifiersOnly)
{
	KeyInputState s;
	s.SetUiMode(kUiModKeys);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kLCtrl), 0, true);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, 'J'), 2, true);
	s.TakeForTic();
	EXPECT_EQ(s.SetUiMode(kUiKeys), kUiKeys | kUiModKeys);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 1);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyUp);
	EXPECT_EQ(s.EventField(0, kFieldKey), kLCtrl);
	EXPECT_TRUE(s.Held(0x24));
	// [Doruk-Aksoy] Asking again for what it already has lets go of nothing.
	s.SetUiMode(kUiKeys);
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
	// [Doruk-Aksoy] Ending UI mode lets go of the modifiers along with every other key.
	s.SetUiMode(kUiModKeys);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kLCtrl), 0, true);
	s.SetUiMode(kUiOff);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 3);
	EXPECT_FALSE(s.Held(kLCtrl));
	EXPECT_FALSE(s.Held(0x24));
}

TEST(KeyInput, LosingFocusTheConsoleOrTheLevelLetsGoOfModifiers)
{
	KeyInputState s;
	s.SetUiMode(kUiModKeys);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kLAlt), 0, true);
	s.SetWindowActive(true);
	s.TakeForTic();
	EXPECT_TRUE(s.Held(kLAlt));
	// [Doruk-Aksoy] Alt-Tab: the Alt went down here, its up goes to the window Tab brought forward.
	s.SetWindowActive(false);
	s.SetWindowActive(false);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 1);
	EXPECT_EQ(s.EventField(0, kFieldType), kKeyUp);
	EXPECT_EQ(s.EventField(0, kFieldKey), kLAlt);
	EXPECT_FALSE(s.Held(kLAlt));
	s.SetWindowActive(true);
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kRAlt), 0, true);
	s.SetGameHasKeys(false);
	s.TakeForTic();
	ASSERT_EQ(s.EventCount(), 2);
	EXPECT_EQ(s.EventField(1, kFieldType), kKeyUp);
	EXPECT_FALSE(s.Held(kRAlt));
	s.OfferUi(ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + kRAlt), 0, true);
	s.ResetForLevel();
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 0);
	EXPECT_FALSE(s.Held(kRAlt));
	EXPECT_EQ(s.UiMode(), kUiOff);
	EXPECT_FALSE(s.WantsModKeys(true, true));
}

} // namespace

// [Doruk-Aksoy] A UI mode takes every key by its own code: the numpad apart from the digits, with Num Lock on or off.
TEST(KeyInput, WinKeyIsTheRawKeyboardsCode)
{
	EXPECT_EQ(ComputeWinKey(0x65, 0x4C, false), 0x4C);   // VK_NUMPAD5: kp5, not 5
	EXPECT_EQ(ComputeWinKey(0x0C, 0x4C, false), 0x4C);   // VK_CLEAR, kp5 with Num Lock off
	EXPECT_EQ(ComputeWinKey(0x35, 0x06, false), 0x06);   // the digit row's 5
	EXPECT_EQ(ComputeWinKey(0x0D, 0x1C, false), 0x1C);   // Enter
	EXPECT_EQ(ComputeWinKey(0x0D, 0x1C, true), 0x9C);    // the numpad's Enter
	EXPECT_EQ(ComputeWinKey(0x2D, 0x52, true), 0xD2);    // Insert
	EXPECT_EQ(ComputeWinKey(0x2D, 0x52, false), 0x52);   // kp0 with Num Lock off
	EXPECT_EQ(ComputeWinKey(0x13, 0x45, false), 0xC5);   // Pause
	EXPECT_EQ(ComputeWinKey(0x90, 0x45, true), 0x45);    // Num Lock
	EXPECT_EQ(ComputeWinKey(0x11, 0x1D, true), kRCtrl);
	EXPECT_EQ(ComputeWinKey('J', 0x24, false), 0x24);
	EXPECT_EQ(ComputeWinKey(0xFF, 0, false), 0);
	EXPECT_EQ(ComputeWinKey(0xFF, 0x80, false), 0);
}

TEST(KeyInput, UiModeHoldsANumpadKeyByItsOwnCode)
{
	KeyInputState s;
	s.SetUiMode(kUiKeys);
	const UiEvent down = ComputeUiEvent(kGuiKeyDown, kGuiKeyBase + 0x4C);
	EXPECT_EQ(down.type, kKeyDown);
	EXPECT_EQ(down.key, 0x4C);
	EXPECT_TRUE(s.OfferUi(down, 0, true));
	s.TakeForTic();
	EXPECT_EQ(s.EventCount(), 1);
	EXPECT_EQ(s.EventField(0, kFieldKey), 0x4C);
	EXPECT_TRUE(s.Held(0x4C));
	EXPECT_FALSE(s.Held(0x06));
	EXPECT_EQ(ComputeUiEvent(kGuiKeyRepeat, kGuiKeyBase + 0x4C).type, kKeyRepeat);
	EXPECT_TRUE(s.OfferUi(ComputeUiEvent(kGuiKeyUp, kGuiKeyBase + 0x4C), 0, true));
	s.TakeForTic();
	EXPECT_FALSE(s.Held(0x4C));
}
