// [rc4l] Code that uses only what FUA has, so it gives no warning.
class TrialLoad
{
	static int Answer()
	{
		Array<int> parts;
		parts.Push(6);
		parts.Push(7);
		return parts[0] * parts[1];
	}
}
