// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/fuzzmutate_compute.h"

#include <algorithm>
#include <iterator>

namespace zs {

namespace {

// [rc4l] Pieces of ZScript's grammar, so an insertion opens a construct the parser must then recover from.
const char *const Tokens[] = {
	"{", "}", "(", ")", "[", "]", ";", ",", ".", "=", "<", ">", "\"", "'", "#", ":", "::", "?", "~", "+", "-", "*",
	"/", "/*", "*/", "//", "\n", "\\", "class ", "struct ", "extend ", "mixin ", "enum ", "const ", "native ",
	"static ", "virtual ", "override ", "action ", "default ", "states ", "property ", "flagdef ", "version \"",
	"#include \"", "Array<", "Map<", "MapIterator<", "Class<", "out ", "let ", "return ", "if ", "else ", "for ",
	"foreach ", "switch ", "case ", "goto ", "loop", "stop", "0x", "1e999", "4294967296", "Super.", "self.",
};

// [rc4l] Moves len characters from at to a random place in what remains.
void MovePiece(std::string &s, size_t at, size_t len, FuzzRng &rng)
{
	const std::string piece = s.substr(at, len);
	s.erase(at, len);
	s.insert(std::min<size_t>(rng.Below(unsigned(s.size()) + 1), s.size()), piece);
}

} // namespace

uint64_t FuzzRng::Next()
{
	uint64_t z = (state += 0x9E3779B97F4A7C15ull);
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return z ^ (z >> 31);
}

unsigned FuzzRng::Below(unsigned n)
{
	return n == 0 ? 0 : unsigned(Next() % n);
}

std::string ComputeFuzzMutation(const std::string &text, FuzzRng &rng)
{
	std::string s = text;
	const unsigned edits = 1 + rng.Below(4);
	for (unsigned e = 0; e < edits; e++)
	{
		const size_t at = rng.Below(unsigned(s.size()) + 1);
		const size_t len = std::min<size_t>(1 + rng.Below(16), s.size() - at);
		switch (rng.Below(6))
		{
		case 0:
			s.erase(at, len);
			break;
		case 1:
			s.insert(at, s.substr(at, len));
			break;
		case 2:
			s.insert(at, Tokens[rng.Below(unsigned(std::size(Tokens)))]);
			break;
		case 3:
			s.replace(at, std::min<size_t>(len, 1), 1, char(rng.Below(128)));
			break;
		case 4:
			s.resize(at);
			break;
		default:
			MovePiece(s, at, len, rng);
			break;
		}
	}
	return s;
}

} // namespace zs
