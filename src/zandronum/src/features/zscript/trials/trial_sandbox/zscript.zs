version "4.15.1"

// [rc4l] A call to each surface of UZDoom's engine library that NetsafeZScript refuses, so each gives a load warning and the mod still loads.
class TrialSandbox ui
{
	static void Config()
	{
		CVar.SaveConfig();
	}

	static void Keys()
	{
		Bindings.SetBind(1, "+use");
		Bindings.UnbindACommand("+use");
	}

	static void Joystick(JoystickConfig joy)
	{
		joy.SetSensitivity(1);
		joy.SetAxisScale(0, 1);
		joy.Reset();
	}

	static void Saves()
	{
		let saves = SavegameManager.GetManager();
		saves.DoSave(0, "trial");
	}

	static void Movie()
	{
		Array<int> sounds;
		let movie = MoviePlayer.Create("TRIAL", sounds, 0, 0, 0, 0);
		movie.Start();
	}
}
