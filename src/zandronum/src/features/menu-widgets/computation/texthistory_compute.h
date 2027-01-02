// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Undo and redo for a text field, with a run of typing undone a word at a time.
#ifndef ZX_TEXTHISTORY_COMPUTE_H
#define ZX_TEXTHISTORY_COMPUTE_H

#include "features/menu-widgets/computation/textinput_compute.h"

#include <cstddef>
#include <string>
#include <vector>

namespace zx
{

const size_t kTextHistoryMax = 100;

struct TextHistory
{
	std::vector<TextInput> undo;
	std::vector<TextInput> redo;
	std::string seen;	// [rc4l] The text this history leads up to, so one set from outside starts it afresh.
	bool typing;		// [rc4l] Whether the last edit was a typed character another one may join.

	TextHistory() : typing(false) {}
};

// [rc4l] Records that `before` became `after`; `typed` is a single character typed, which joins the one before it unless it starts a word.
void RecordTextEdit( TextHistory &history, const TextInput &before, const TextInput &after, bool typed );

// [rc4l] Ends a run of typing, as moving the caret does.
void EndTextRun( TextHistory &history );

// [rc4l] The field one edit back or forward, or unchanged with nothing to go to.
TextInput UndoText( TextHistory &history, const TextInput &now );
TextInput RedoText( TextHistory &history, const TextInput &now );

} // namespace zx

#endif // ZX_TEXTHISTORY_COMPUTE_H
