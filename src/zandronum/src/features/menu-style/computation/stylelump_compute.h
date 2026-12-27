// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The tokens and values every menu style lump (FUAHEADR, FUABROWS) is written in, read with no engine types.

#ifndef ZX_STYLELUMP_COMPUTE_H
#define ZX_STYLELUMP_COMPUTE_H

#include "features/menu-style/computation/skinpicture_compute.h"
#include "features/updater/computation/promptpanel_compute.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace zx
{

// [Doruk-Aksoy] Where a lump stopped parsing, with the 1-based line it stopped on.
struct StyleLumpError
{
	int line;
	std::string message;

	StyleLumpError() : line(0) {}
};

struct StyleToken
{
	std::string text;
	bool symbol;  // a brace, never a value even when its text matches one
	int line;
};

// [Doruk-Aksoy] A flat colour and how solid it is, from 0 to 1.
struct StyleTint
{
	int r, g, b;
	float a;
};

// [Doruk-Aksoy] Whether two keywords match, ignoring case.
bool ComputeStyleWordsMatch(const std::string &a, const char *b);

// [Doruk-Aksoy] Splits a lump into words, quoted strings and braces, dropping comments, or fills `err`.
bool ComputeStyleTokens(const std::string &text, std::vector<StyleToken> &out, StyleLumpError &err);

// [Doruk-Aksoy] A recursive-descent reader over the tokens; a lump's own parser derives from it and answers TopLevel.
class StyleLumpReader
{
public:
	StyleLumpReader(const std::vector<StyleToken> &tokens, StyleLumpError &err) : m_Tokens(tokens), m_Pos(0), m_Err(err) {}
	virtual ~StyleLumpReader() {}

	// [Doruk-Aksoy] Hands every top-level keyword to TopLevel until the lump ends or one fails.
	bool Run();

protected:
	typedef std::function<bool(const std::string &)> KeyHandler;

	virtual bool TopLevel(const std::string &key) = 0;

	bool Fail(const std::string &message);
	bool Unknown(const std::string &key, const std::string &where);

	// [Doruk-Aksoy] Consumes the next token when it is the word `w`, so a value can take an optional trailing word.
	bool TakeWord(const char *w);

	// [Doruk-Aksoy] The next token as a value, refusing a brace or the end of the lump.
	bool Word(std::string &out, const char *what);

	// [Doruk-Aksoy] `{ key value ... }`, each key handed to `handler`, which fails on one it does not know.
	bool Block(const std::string &name, const KeyHandler &handler);

	bool Number(double &out);

	// [Doruk-Aksoy] A whole number from `low` to `high`, named `what` when it is not.
	bool WholeNumber(int &out, int low, int high, const char *what);

	bool Text(std::string &out, const char *what);
	bool Bool(bool &out);

	// [Doruk-Aksoy] "RRGGBB" or "#RRGGBB", then an optional alpha from 0 to 1 when `alpha` allows one.
	bool Color(PanelColor &out, bool alpha);

	// [Doruk-Aksoy] The same colour and alpha, keeping the alpha as it was written.
	bool Tint(StyleTint &out);

	// [Doruk-Aksoy] `"NAME" [border N | border LEFT TOP RIGHT BOTTOM] [tile | stretch]`, replacing the whole picture; the name `none` takes it away.
	bool Picture(StylePicture &out);

	// [Doruk-Aksoy] A picture with nothing after its name, or `none`.
	bool PictureName(std::string &out);

private:
	int Line() const;
	bool PeekSymbol(char c) const;
	bool NextIsNumber() const;
	bool Channels(int (&out)[3]);
	bool Border(StylePicture &out);
	bool OptionalAlpha(double &out, bool &given);

	const std::vector<StyleToken> &m_Tokens;
	std::size_t m_Pos;
	StyleLumpError &m_Err;
};

} // namespace zx

#endif // ZX_STYLELUMP_COMPUTE_H
