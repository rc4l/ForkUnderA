// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Where script ui code may draw: the HUD's render events and status bar open a scope, and Screen's natives draw only inside one.
#ifndef ZS_ENGINE_SCREEN_H
#define ZS_ENGINE_SCREEN_H

namespace zs {

// [rc4l] While one lives, script ui code may draw, and what it draws is marked as a script's (features/draw2d); scopes nest, and the outermost starts with no clip rectangle.
class ScriptDrawScope
{
public:
	ScriptDrawScope();
	~ScriptDrawScope();
	ScriptDrawScope(const ScriptDrawScope &) = delete;
	ScriptDrawScope &operator=(const ScriptDrawScope &) = delete;
};

// [rc4l] Ends the script call with an abort unless script ui code may draw now.
void RequireDrawScope();

} // namespace zs

#endif // ZS_ENGINE_SCREEN_H
