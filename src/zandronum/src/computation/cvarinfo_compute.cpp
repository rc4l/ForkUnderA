// [Doruk-Aksoy] CVARINFO's attribute words; see cvarinfo_compute.h.
#include "cvarinfo_compute.h"

#include <cctype>

namespace zx
{

static bool SameWord(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; ++a, ++b)
		if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
			return false;
	return *a == *b;
}

int ComputeCVarInfoAttribute(const char *word)
{
	static const struct { const char *name; int attribute; } kWords[] = {
		{ "server", kCVarInfoServer }, { "user", kCVarInfoUser }, { "noarchive", kCVarInfoNoArchive }, { "local", kCVarInfoLocal },
		{ "nosave", kCVarInfoNoSave }, { "cheat", kCVarInfoCheat }, { "latch", kCVarInfoLatch },
	};
	if (word == nullptr)
		return 0;
	for (const auto &w : kWords)
		if (SameWord(word, w.name))
			return w.attribute;
	return 0;
}

CVarInfoKind ComputeCVarInfoKind(int attributes)
{
	CVarInfoKind kind;
	const bool configOnly = (attributes & kCVarInfoNoSave) != 0;
	kind.server = !configOnly && (attributes & kCVarInfoServer) != 0;
	kind.user = !configOnly && (attributes & kCVarInfoUser) != 0;
	kind.archive = (attributes & kCVarInfoNoArchive) == 0;
	kind.cheat = (attributes & kCVarInfoCheat) != 0;
	kind.latch = (attributes & kCVarInfoLatch) != 0;
	kind.valid = configOnly || (attributes & kCVarInfoLocal) != 0 || kind.server != kind.user;
	return kind;
}

} // namespace zx
