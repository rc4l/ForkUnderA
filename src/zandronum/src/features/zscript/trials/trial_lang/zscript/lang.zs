// [rc4l] trial_lang: the language alone, no engine calls beyond Console.Printf; each check prints zstrial <name> pass|fail.

enum ELangColour
{
	LC_Red,
	LC_Green = 5,
	LC_Blue
}

const LANG_ANSWER = 42;

struct LangPoint
{
	int x, y;

	void Set(int nx, int ny) { x = nx; y = ny; }
	int Sum() { return x + y; }
}

struct LangBox
{
	LangPoint lo, hi;
	int tags[3];

	int Width() { return hi.x - lo.x; }
}

class LangShape
{
	int id;
	static const int SIDES[] = { 0, 3, 4 };

	virtual String Kind() { return "shape"; }
	virtual int Corners() { return 0; }
	int Twice() { return Corners() * 2; }
}

class LangTriangle : LangShape
{
	override String Kind() { return "triangle"; }
	override int Corners() { return SIDES[1]; }
}

class LangSquare : LangTriangle
{
	override String Kind() { return "square:" .. Super.Kind(); }
	override int Corners() { return Super.Corners() + 1; }
}

class LangCounter
{
	int count;

	void Add(int n = 1) { count += n; }
}

class TrialLang
{
	static void Check(String name, bool ok)
	{
		Console.Printf("zstrial %s %s", name, ok ? "pass" : "fail");
	}

	static int, int DivMod(int a, int b)
	{
		return a / b, a % b;
	}

	static void Bump(out int v, int by)
	{
		v += by;
	}

	static int Fib(int n)
	{
		return n < 2 ? n : Fib(n - 1) + Fib(n - 2);
	}

	static int Pick(int v)
	{
		int r = 0;
		switch (v)
		{
		case 1:
			r = 10;
			break;
		case 2:
		case 3:
			r = 20;
		case 4:
			r += 5;
			break;
		default:
			r = -1;
		}
		return r;
	}

	static void Run()
	{
		// Integers.
		int i = 7;
		Check("int_arith", i * 3 - 4 == 17 && -7 / 2 == -3 && -7 % 2 == -1 && 7 / 2 == 3);
		Check("int_bits", (0xF0 | 0x0F) == 255 && (0xFF & 0x0F) == 15 && (5 ^ 3) == 6 && ~0 == -1 && (1 << 10) == 1024 && (-16 >> 2) == -4 && (-16 >>> 28) == 15);
		int big = 0x7FFFFFFF;
		big += 1;
		Check("int_wrap", big == -2147483647 - 1);
		uint u = 3000000000u;
		Check("uint", u > 2000000000u && u / 2 == 1500000000u);
		Check("int_compare", 3 < 4 && 4 <= 4 && 5 > 4 && 4 >= 4 && 4 != 5 && (3 <=> 4) == -1 && (4 <=> 4) == 0);
		Check("enum_const", LC_Red == 0 && LC_Green == 5 && LC_Blue == 6 && LANG_ANSWER == 42);
		int a = 5;
		a += 3; a -= 1; a *= 2; a /= 7; a %= 5; a <<= 3; a |= 1; a &= 13; a ^= 4;
		Check("int_assignops", a == 5);
		int pre = 5;
		int post = pre++;
		Check("incdec", post == 5 && pre == 6 && --pre == 5 && pre-- == 5 && pre == 4);

		// Floating point.
		double d = 1.5;
		Check("double_arith", d * 4 == 6.0 && 10.0 / 4 == 2.5 && 7.5 % 2.0 == 1.5 && -d == -1.5);
		Check("double_int", int(3.99) == 3 && int(-3.99) == -3 && double(7) / 2 == 3.5);
		Check("math", abs(-5) == 5 && abs(-2.5) == 2.5 && min(3, 9) == 3 && max(3.0, 9.0) == 9.0 && clamp(15, 0, 10) == 10 && sqrt(81.0) == 9.0);
		Check("math_rounding", floor(2.7) == 2.0 && ceil(2.2) == 3.0 && round(2.5) == 3.0 && floor(-2.5) == -3.0);
		Check("trig_degrees", abs(sin(30) - 0.5) < 1e-6 && abs(cos(60) - 0.5) < 1e-6 && abs(atan2(1, 1) - 45) < 1e-9 && abs(tan(45) - 1) < 1e-9);
		Check("exp_log", abs(exp(1) - 2.718281828459045) < 1e-12 && abs(log(exp(2)) - 2) < 1e-12 && abs(log10(1000) - 3) < 1e-12 && 2 ** 10 == 1024);

		// Booleans and control flow.
		bool t = true, f = false;
		Check("bool_logic", (t && !f) && (f || t) && !(t && f) && (t ? 1 : 2) == 1);
		int sum = 0;
		for (int k = 0; k < 10; k++)
		{
			if (k == 3) continue;
			if (k == 8) break;
			sum += k;
		}
		Check("for_loop", sum == 25);
		int w = 0, n = 0;
		while (w < 100) { w += 7; n++; }
		Check("while_loop", w == 105 && n == 15);
		int dn = 0;
		do { dn++; } while (dn < 0);
		int du = 0;
		do { du += 2; } until (du >= 9);
		Check("do_loops", dn == 1 && du == 10);
		Check("switch", Pick(1) == 10 && Pick(2) == 25 && Pick(3) == 25 && Pick(4) == 5 && Pick(9) == -1);
		Check("recursion", Fib(15) == 610);

		// Functions.
		int q, r;
		[q, r] = DivMod(17, 5);
		Check("multi_return", q == 3 && r == 2);
		int bumped = 10;
		Bump(bumped, 5);
		Check("out_param", bumped == 15);
		let counter = new("LangCounter");
		counter.Add();
		counter.Add(4);
		Check("default_arg", counter.count == 5);

		// Structs.
		LangPoint p;
		p.Set(3, 4);
		LangBox box;
		box.lo.Set(1, 1);
		box.hi.Set(p.x, p.y);
		box.tags[2] = 9;
		Check("struct", p.Sum() == 7 && box.Width() == 2 && box.hi.y == 4 && box.tags[2] == 9 && box.tags[0] == 0);

		// Classes.
		LangShape s1 = new("LangTriangle");
		LangShape s2 = new("LangSquare");
		Check("virtual", s1.Kind() == "triangle" && s1.Corners() == 3 && s1.Twice() == 6);
		Check("super_call", s2.Kind() == "square:triangle" && s2.Corners() == 4 && s2.Twice() == 8);
		Check("is_cast", (s2 is "LangTriangle") && !(s1 is "LangSquare") && LangSquare(s2) != null && LangSquare(s1) == null);
		class<LangShape> cls = "LangSquare";
		LangShape made = LangShape(new(cls));
		Check("class_type", made != null && made.GetClassName() == 'LangSquare' && made is "LangShape");
		LangShape none = null;
		Check("null", none == null && s1 != null);
		Check("static_array_const", LangShape.SIDES[2] == 4 && LangShape.SIDES.Size() == 3);

		// Arrays.
		int fixed[4];
		fixed[1] = 5;
		Check("static_array", fixed[1] == 5 && fixed[0] == 0 && fixed.Size() == 4);
		Array<int> arr;
		for (int k = 0; k < 5; k++) arr.Push(k * k);
		arr.Delete(1);
		arr.Insert(0, -1);
		int last = arr[arr.Size() - 1];
		bool popped = arr.Pop();
		Check("dyn_array", arr.Size() == 4 && arr[0] == -1 && arr[1] == 0 && arr[2] == 4 && arr[3] == 9 && last == 16 && popped && arr.Find(4) == 2 && arr.Find(99) == arr.Size());
		Array<String> words;
		words.Push("b");
		words.Push("a");
		Array<String> copy;
		copy.Copy(words);
		words.Clear();
		Check("dyn_array_copy", copy.Size() == 2 && copy[1] == "a" && words.Size() == 0);
		int total = 0;
		foreach (v : arr) total += v;
		Check("foreach", total == 12);

		// Maps.
		Map<String, int> ages;
		ages.Insert("ann", 30);
		ages.Insert("bob", 41);
		ages.Insert("ann", 31);
		Check("map", ages.CountUsed() == 2 && ages.Get("ann") == 31 && ages.CheckKey("bob") && !ages.CheckKey("cy"));
		ages.Remove("bob");
		Map<int, String> names;
		names.Insert(1, "one");
		names.Insert(2, "two");
		int keys = 0;
		String joined;
		MapIterator<int, String> it;
		it.Init(names);
		while (it.Next())
		{
			keys += it.GetKey();
			joined = joined .. it.GetValue();
		}
		Check("map_iterate", ages.CountUsed() == 1 && keys == 3 && joined.Length() == 6);

		// Strings and names.
		String str = "Hello";
		str = str .. ", " .. "world";
		Check("string_concat", str == "Hello, world" && str.Length() == 12);
		Check("string_methods", str.Left(5) == "Hello" && str.Mid(7, 5) == "world" && str.IndexOf("o") == 4 && str.RightIndexOf("o") == 8 && str.MakeUpper() == "HELLO, WORLD");
		String abc = "abc";
		Check("string_compare", abc ~== "ABC" && abc != "ABC" && abc < "abd" && abc.Compare("abd") < 0);
		Check("string_format", String.Format("%d-%s-%.2f-%x", 42, "z", 1.5, 255) == "42-z-1.50-ff");
		String n123 = "123", hex = "0x10", half = "2.5", one = "1x";
		Check("string_convert", n123.ToInt() == 123 && hex.ToInt() == 16 && half.ToDouble() == 2.5 && n123.IsInt() && !one.IsInt());
		Array<String> parts;
		String csv = "a,b,,c";
		csv.Split(parts, ",");
		String rep = "aXbXc";
		rep.Replace("X", "--");
		Check("string_split_replace", parts.Size() == 4 && parts[3] == "c" && rep == "a--b--c");
		Name nm = 'Imp';
		Name nm2 = "IMP";
		// [rc4l] A name prints the spelling the name table met first, which anything loaded before may have chosen, so both spellings must print alike.
		Check("name", nm == nm2 && nm != 'Demon' && ("" .. nm) ~== "imp" && ("" .. nm) == ("" .. nm2));
		int interp = 3;
		Check("string_from_int", String.Format("%d", interp) == "3" && ("n" .. interp) == "n3");

		// Vectors.
		Vector2 v2 = (3, 4);
		Vector3 v3 = (1, 2, 2);
		Check("vector_length", v2.Length() == 5 && v3.Length() == 3);
		Vector3 sumv = v3 + (1, 1, 1);
		Check("vector_arith", sumv == (2, 3, 3) && v3 * 2 == (2, 4, 4) && (v3 - v3).Length() == 0 && v3.xy == (1, 2));
		Check("vector_dot_cross", ((1, 0, 0) dot (0, 1, 0)) == 0 && ((1, 0, 0) cross (0, 1, 0)) == (0, 0, 1) && (v2 dot v2) == 25);
		Vector2 unit = v2.Unit();
		Check("vector_unit", abs(unit.x - 0.6) < 1e-12 && abs(unit.y - 0.8) < 1e-12);

		// Version gates: an older lump may use a newer keyword as a name.
		Check("version_gate", LangOldLump.ForeachValue() == 3);

		Console.Printf("zstrial done");
	}
}
