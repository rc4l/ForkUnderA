version "4.15.1"

// [rc4l] Replaces DoomImp from its defaults, then fails in a function's parameter list, which compiles after the replacement is made.
class BadReplacer : Actor replaces DoomImp
{
	void Broken(NoSuchType thing) {}
}
