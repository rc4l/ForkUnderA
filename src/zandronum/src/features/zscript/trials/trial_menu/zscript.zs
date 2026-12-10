version "4.15.1"

// [rc4l] A menu item of the mod's own, MENUDEF's TrialCounter: Enter adds one to its cvar.
class OptionMenuItemTrialCounter : OptionMenuItem
{
	CVar mCounter;

	OptionMenuItemTrialCounter Init(String label, CVar counter)
	{
		Super.Init(label, "");
		mCounter = counter;
		return self;
	}

	override bool Selectable()
	{
		return true;
	}

	override bool Activate()
	{
		if (mCounter) mCounter.SetInt(mCounter.GetInt() + 1);
		Menu.MenuSound("menu/choose");
		return true;
	}

	override int Draw(OptionMenuDescriptor desc, int y, int indent, bool selected)
	{
		drawLabel(indent, y, selected ? OptionMenuSettings.mFontColorSelection : OptionMenuSettings.mFontColor);
		drawValue(indent, y, OptionMenuSettings.mFontColorValue, String.Format("%d", mCounter ? mCounter.GetInt() : 0));
		return indent;
	}
}

// [rc4l] The trial's menu, which works its own items from its ticker: the counter, the option, the slider, then the submenu, staying open until the trial has read it.
class TrialOptionMenu : OptionMenu
{
	int ticks;
	int drawn;
	int returnTick;

	override void Init(Menu parent, OptionMenuDescriptor desc)
	{
		Super.Init(parent, desc);
		Verdict("open", parent == null && mDesc.mTitle == "TRIAL MENU" && mDesc.mItems.Size() == 5 && mDesc.mSelectedItem == 0);
	}

	override void Drawer()
	{
		Super.Drawer();
		drawn++;
	}

	override void OnReturn()
	{
		returnTick = ticks;
	}

	override void Ticker()
	{
		Super.Ticker();
		ticks++;
		if (ticks == 10) MenuEvent(MKEY_Enter, false);
		if (ticks == 13)
		{
			Verdict("item", mDesc.mItems[0] is "OptionMenuItemTrialCounter" && Read("trial_menu_taps") == 1);
			MenuEvent(MKEY_Down, false);
			MenuEvent(MKEY_Right, false);
		}
		if (ticks == 16)
		{
			Verdict("option", mDesc.mSelectedItem == 1 && Read("trial_menu_lamp") == 1);
			MenuEvent(MKEY_Down, false);
			MenuEvent(MKEY_Right, false);
		}
		if (ticks == 19)
		{
			Verdict("slider", mDesc.mSelectedItem == 2 && Read("trial_menu_level") == 1);
			Verdict("draw", drawn > 0);
			MenuEvent(MKEY_Down, false);
			MenuEvent(MKEY_Enter, false);
		}
		if (returnTick > 0 && ticks == returnTick + 3)
		{
			Verdict("return", GetCurrentMenu() == self && mDesc.mSelectedItem == 4);
			let blocks = CVar.FindCVar("screenblocks");
			Verdict("cvars", blocks && blocks.GetInt() > 0 && !CVar.FindCVar("cl_password") && !CVar.FindCVar("trial_menu_nothing"));
		}
		if (returnTick > 0 && ticks > returnTick + 3 && Read("trial_menu_done") == 1) MenuEvent(MKEY_Back, false);
	}

	static int Read(Name name)
	{
		let cv = CVar.FindCVar(name);
		return cv ? int(cv.GetFloat()) : -1;
	}

	static void Verdict(String check, bool passed)
	{
		Console.Printf("zstrial %s %s", check, passed ? "pass" : "fail");
	}
}

// [rc4l] The submenu the trial's menu opens, which checks it sits on its parent and goes back to it.
class TrialSubOptionMenu : OptionMenu
{
	int ticks;

	override void Ticker()
	{
		Super.Ticker();
		ticks++;
		if (ticks == 5)
		{
			TrialOptionMenu.Verdict("submenu", GetCurrentMenu() == self && mParentMenu is "TrialOptionMenu" && mDesc.mTitle == "DEEPER");
			MenuEvent(MKEY_Back, false);
		}
	}
}

// [rc4l] Opens the trial's menu from its ui tic and, once it closed after its counter counted, checks what its items left in their cvars.
class TrialMenuHandler : StaticEventHandler
{
	ui int uiTicks;
	ui bool ended;

	override void UiTick()
	{
		if (gamestate != GS_LEVEL || ended) return;
		uiTicks++;
		if (uiTicks == 10) Menu.SetMenu('TrialMenu');
		if (Menu.GetCurrentMenu() == null && TrialOptionMenu.Read("trial_menu_taps") == 1)
		{
			ended = true;
			TrialOptionMenu.Verdict("closed", TrialOptionMenu.Read("trial_menu_taps") == 1 && TrialOptionMenu.Read("trial_menu_lamp") == 1 && TrialOptionMenu.Read("trial_menu_level") == 1);
			Console.Printf("zstrial done");
		}
	}
}
