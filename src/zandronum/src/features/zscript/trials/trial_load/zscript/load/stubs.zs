// [rc4l] One use of each part of UZDoom's API that FUA stubs or ignores, each giving one load warning.
class TrialLoadShape : Shape2D
{
}

class TrialLoadStubs ui
{
	static void Stencil()
	{
		Screen.ClearStencil();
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
