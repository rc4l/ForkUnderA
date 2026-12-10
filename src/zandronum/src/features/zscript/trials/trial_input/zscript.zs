version "4.15.1"

// [rc4l] A key reaches a handler's InputProcess before its binding, which does not run for a key the handler takes; once the server's play code makes the handler a UI processor, typed text comes to its UiProcess as GUI events.
class TrialInputHandler : EventHandler
{
	ui int kDowns, kUps, kScan, jDowns, bound, passed;
	ui String typed;

	override bool InputProcess(InputEvent e)
	{
		// [rc4l] DIK_K and DIK_J, the scan codes a pressed letter key carries.
		if (e.KeyScan == 0x25)
		{
			if (e.Type == InputEvent.Type_KeyDown)
			{
				kDowns++;
				kScan = e.KeyScan;
			}
			else if (e.Type == InputEvent.Type_KeyUp)
			{
				kUps++;
			}
			return true;
		}
		if (e.KeyScan == 0x24 && e.Type == InputEvent.Type_KeyDown)
		{
			jDowns++;
		}
		return false;
	}

	override bool UiProcess(UiEvent e)
	{
		if (e.Type != UiEvent.Type_Char)
		{
			return false;
		}
		typed = typed .. e.KeyString;
		if (typed == "zs")
		{
			EventHandler.SendNetworkEvent("uioff", typed.Length());
		}
		return true;
	}

	override void NetworkProcess(ConsoleEvent e)
	{
		if (e.Name == "uion")
		{
			IsUiProcessor = true;
		}
		else if (e.Name == "uioff")
		{
			IsUiProcessor = false;
			Console.Printf("zstrial uioff %s", e.Args[0] == 2 ? "pass" : "fail");
			Console.Printf("zstrial done");
		}
	}

	override void ConsoleProcess(ConsoleEvent e)
	{
		if (e.Name == "bound")
		{
			bound++;
		}
		else if (e.Name == "menu")
		{
			Menu.SetMenu('TrialKeyMenu');
		}
		else if (e.Name == "passed")
		{
			passed++;
		}
		else if (e.Name == "done")
		{
			Console.Printf("zstrial key %s", kDowns == 1 && kUps == 1 && kScan == 0x25 ? "pass" : "fail");
			Console.Printf("zstrial taken %s", bound == 0 ? "pass" : "fail");
			Console.Printf("zstrial passed %s", jDowns == 1 && passed == 1 ? "pass" : "fail");
			Console.Printf("zstrial ui %s", typed == "zs" ? "pass" : "fail");
			Console.Printf("zstrial done");
		}
	}
}

// [rc4l] A script menu whose OnInputEvent a key reaches while it is open, which it takes and closes on.
class TrialKeyMenu : GenericMenu
{
	override bool OnInputEvent(InputEvent e)
	{
		if (e.Type != InputEvent.Type_KeyDown || e.KeyScan != 0x24)
		{
			return false;
		}
		Console.Printf("zstrial menukey pass");
		Close();
		return true;
	}
}
