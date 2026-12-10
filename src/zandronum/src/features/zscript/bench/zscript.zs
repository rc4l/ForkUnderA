version "4.15.1"
#include "zscript/bench.zs"

// [rc4l] Runs the benchmarks once, from the first ui tic; the headless benchmark compiles bench.zs alone and calls ZsBench.Run itself.
class ZsBenchHandler : StaticEventHandler
{
	ui bool ran;

	override void UiTick()
	{
		if (ran) return;
		ran = true;
		ZsBench.Run();
	}
}
