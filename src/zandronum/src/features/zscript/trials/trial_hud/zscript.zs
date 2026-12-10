version "4.15.1"

// [rc4l] A script status bar: a panel, an image and the watched player's health in its own font, with a script message attached on its first tic, as a level's start drops the messages its Init attached.
class TrialHudBar : BaseStatusBar
{
	HUDFont mFont;
	bool told;
	bool messageUp;

	override void Init()
	{
		Super.Init();
		SetSize(0, 320, 200);
		mFont = HUDFont.Create(smallfont);
	}

	override void Tick()
	{
		Super.Tick();
		if (!messageUp)
		{
			messageUp = true;
			let msg = new("TrialHudMessage");
			msg.label = "kept";
			AttachMessage(msg, 0x7A11);
		}
	}

	override void Draw(int state, double TicFrac)
	{
		Super.Draw(state, TicFrac);
		BeginHUD();
		Fill(Color(160, 32, 16, 64), 8, -40, 96, 32, DI_SCREEN_LEFT_BOTTOM);
		DrawImage("MEDIA0", (24, -12), DI_SCREEN_LEFT_BOTTOM | DI_ITEM_OFFSETS);
		DrawString(mFont, FormatNumber(CPlayer ? CPlayer.health : 0, 3), (96, -30), DI_SCREEN_LEFT_BOTTOM | DI_TEXT_ALIGN_RIGHT, Font.CR_GOLD);
		if (!told)
		{
			told = true;
			Console.Printf("zstrial bar pass");
		}
	}
}

// [rc4l] A script HUD message that stays up, drawing a line and a box below the top of the screen, and says each second it is still there with its fields, through a save and load.
class TrialHudMessage : HUDMessageBase
{
	bool told;
	String label;
	int ticks;

	override bool Tick()
	{
		if (++ticks % 35 == 0)
		{
			Console.Printf("zstrial state message %s", label);
		}
		return false;
	}

	override void Draw(int bottom, int visibility)
	{
		Screen.Dim(Color(0, 96, 0), 0.5, 40, 40, 200, 24);
		Screen.DrawText(smallfont, Font.CR_GREEN, 48, 46, "message", DTA_CleanNoMove, true);
		if (!told)
		{
			told = true;
			Console.Printf("zstrial message pass");
		}
	}
}

// [rc4l] Readies a phase where play code runs, which the overlay shows once a client holds it, and ends the trial.
class TrialHudHandler : EventHandler
{
	String phase;
	int ticks;

	override void WorldTick()
	{
		if (++ticks == 10)
		{
			phase = "ready";
		}
		if (ticks == 20)
		{
			Console.Printf("zstrial done");
		}
	}

	override void RenderOverlay(RenderEvent e)
	{
		if (phase != "ready")
		{
			return;
		}
		Screen.DrawText(bigfont, Font.CR_RED, 320, 40, "overlay", DTA_VirtualWidth, 640, DTA_VirtualHeight, 400);
		if (!ui_told)
		{
			ui_told = true;
			Console.Printf("zstrial overlay pass");
		}
	}

	ui bool ui_told;
}
