// [rc4l] One use of each part of UZDoom's API that FUA stubs or ignores, each giving one load warning.
class TrialLoadShape : Shape2D
{
}

class TrialLoadStubs ui
{
	static int Width()
	{
		return Screen.GetWidth();
	}

	static uint Phase()
	{
		return gameaction;
	}

	static int Lump()
	{
		return Wads.FindLump("TRIAL");
	}
}
