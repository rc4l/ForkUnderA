version "4.15.1"

#include "zscript/lang.zs"

// [rc4l] Runs the language checks once the level is up; the headless harness calls TrialLang.Run itself.
class TrialLangHandler : StaticEventHandler
{
	override void WorldLoaded(WorldEvent e)
	{
		TrialLang.Run();
	}
}
