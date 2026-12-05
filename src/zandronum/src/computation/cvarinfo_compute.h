// [Doruk-Aksoy] CVARINFO's attribute words and the kind of cvar they make, apart from the engine's cvar flags.
#ifndef ZX_CVARINFO_COMPUTE_H
#define ZX_CVARINFO_COMPUTE_H

namespace zx
{

// [Doruk-Aksoy] Each attribute word as a bit, so a cvar's words gather into one int.
enum CVarInfoAttribute
{
	kCVarInfoServer = 1 << 0,
	kCVarInfoUser = 1 << 1,
	kCVarInfoNoArchive = 1 << 2,
	kCVarInfoLocal = 1 << 3,
	kCVarInfoNoSave = 1 << 4,
	kCVarInfoCheat = 1 << 5,
	kCVarInfoLatch = 1 << 6,
};

// [Doruk-Aksoy] The attribute a word names, case ignored, or 0 when it names none.
int ComputeCVarInfoAttribute(const char *word);

// [Doruk-Aksoy] What a cvar's gathered attributes make it.
struct CVarInfoKind
{
	bool valid;
	bool server;
	bool user;
	bool archive;
	bool cheat;
	bool latch;
};

// [Doruk-Aksoy] nosave keeps a cvar in the config alone, dropping server and user as uzdoom@7973ab9c6b does; otherwise exactly one of server and user is needed unless the cvar is local.
CVarInfoKind ComputeCVarInfoKind(int attributes);

} // namespace zx

#endif
