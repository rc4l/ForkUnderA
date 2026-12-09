version "4.15.1"

// [rc4l] The interpreter's benchmarks: each prints zsbench <name> <milliseconds>, timed in ui scope, where MSTimeF reads the wall clock on every engine.

class ZsBenchShape
{
	int hits;
	double weight;

	virtual int Area(int n) { return n; }
}

class ZsBenchSquare : ZsBenchShape
{
	override int Area(int n) { return n * n; }
}

class ZsBench ui
{
	static int Add(int a, int b) { return a + b; }

	static double Loop(int n)
	{
		double t = MSTimeF();
		int sum = 0;
		for (int i = 0; i < n; i++) sum += i & 7;
		double ms = MSTimeF() - t;
		return sum < 0 ? -ms : ms;
	}

	static double Maths(int n)
	{
		double t = MSTimeF();
		double acc = 0;
		for (int i = 0; i < n; i++) acc += sqrt(i * 0.5) * 1.25 - acc * 0.001;
		double ms = MSTimeF() - t;
		return acc < -1 ? -ms : ms;
	}

	static double Fields(int n)
	{
		let s = new("ZsBenchShape");
		double t = MSTimeF();
		for (int i = 0; i < n; i++)
		{
			s.hits++;
			s.weight += 0.5;
		}
		double ms = MSTimeF() - t;
		return s.hits != n ? -ms : ms;
	}

	static double Calls(int n)
	{
		double t = MSTimeF();
		int sum = 0;
		for (int i = 0; i < n; i++) sum = Add(sum, i & 3);
		double ms = MSTimeF() - t;
		return sum < 0 ? -ms : ms;
	}

	static double Virtuals(int n)
	{
		ZsBenchShape s = new("ZsBenchSquare");
		double t = MSTimeF();
		int sum = 0;
		for (int i = 0; i < n; i++) sum += s.Area(i & 15);
		double ms = MSTimeF() - t;
		return sum < 0 ? -ms : ms;
	}

	static double Strings(int n)
	{
		double t = MSTimeF();
		int len = 0;
		for (int i = 0; i < n; i++)
		{
			String s = String.Format("item %d", i);
			s = s .. "-" .. "x";
			len += s.Length();
		}
		double ms = MSTimeF() - t;
		return len < 0 ? -ms : ms;
	}

	static double Arrays(int n)
	{
		double t = MSTimeF();
		Array<int> a;
		for (int i = 0; i < n; i++) a.Push(i);
		int sum = 0;
		for (int r = 0; r < 10; r++)
			for (int i = 0; i < a.Size(); i++) sum += a[i] & 1;
		double ms = MSTimeF() - t;
		return sum < 0 ? -ms : ms;
	}

	static double Maps(int n)
	{
		double t = MSTimeF();
		Map<int, int> m;
		for (int i = 0; i < n; i++) m.Insert(i, i * 2);
		int sum = 0;
		for (int i = 0; i < n; i++) sum += m.Get(i) & 1;
		double ms = MSTimeF() - t;
		return sum < 0 ? -ms : ms;
	}

	static void Report(String name, double ms)
	{
		Console.Printf("zsbench %s %.3f", name, ms);
	}

	static void Run()
	{
		Report("loop", Loop(5000000));
		Report("maths", Maths(2000000));
		Report("fields", Fields(2000000));
		Report("calls", Calls(1000000));
		Report("virtuals", Virtuals(1000000));
		Report("strings", Strings(100000));
		Report("arrays", Arrays(200000));
		Report("maps", Maps(100000));
		Console.Printf("zsbench done");
	}
}

// [rc4l] Runs the benchmarks once, from the first ui tic; the headless harness calls ZsBench.Run itself.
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
