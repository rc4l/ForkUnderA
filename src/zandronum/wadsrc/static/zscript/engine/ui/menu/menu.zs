// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: wadsrc/static/zscript/engine/ui/menu/menu.zs, the structs before class Menu; the menu classes come with script menus.
/*
** menu.zs
**
** The menu engine core
**
**---------------------------------------------------------------------------
**
** Copyright 2010-2020 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Code written prior to 2026 is also licensed under:
**
** SPDX-License-Identifier: BSD-3-Clause
**
**---------------------------------------------------------------------------
**
*/

struct KeyBindings native version("2.4")
{
	native static String NameKeys(int k1, int k2, bool colors = true);
	native static String NameAllKeys(array<int> list, bool colors = true);

	native int, int GetKeysForCommand(String cmd);
	native void GetAllKeysForCommand(out array<int> list, String cmd);
	native String GetBinding(int key);

	native void SetBind(int key, String cmd);
	native void UnbindACommand (String str);
}

struct OptionValues native version("2.4")
{
	native static int GetCount(Name group);
	native static String GetText(Name group, int index);
	native static double GetValue(Name group, int index);
	native static String GetTextValue(Name group, int index);
	native static String GetTooltip(Name group, int index);
}

struct JoystickConfig native version("2.4")
{
	enum EJoyAxis
	{
		JOYAXIS_None = -1,
		JOYAXIS_Yaw,
		JOYAXIS_Pitch,
		JOYAXIS_Forward,
		JOYAXIS_Side,
		JOYAXIS_Up,
	//	JOYAXIS_Roll,		// Ha ha. No roll for you.
		NUM_JOYAXIS,
	};

	enum EJoyCurve {
		JOYCURVE_CUSTOM = -1,
		JOYCURVE_DEFAULT,
		JOYCURVE_LINEAR,
		JOYCURVE_QUADRATIC,
		JOYCURVE_CUBIC,

		NUM_JOYCURVE
	};

	native float GetSensitivity();
	native void SetSensitivity(float scale);

	native bool HasHaptics();
	native float GetHapticsStrength();
	native void SetHapticsStrength(float strength);

	native float GetAxisScale(int axis);
	native void SetAxisScale(int axis, float scale);

	native float GetAxisDeadZone(int axis);
	native void SetAxisDeadZone(int axis, float zone);

	native float GetAxisDigitalThreshold(int axis);
	native void SetAxisDigitalThreshold(int axis, float thresh);

	native int GetAxisResponseCurve(int axis);
	native void SetAxisResponseCurve(int axis, int preset);

	native float GetAxisResponseCurvePoint(int axis, int point);
	native void SetAxisResponseCurvePoint(int axis, int point, float value);

	deprecated("4.15.1", "Axis mapping was replaced with binds; remove this menu item") int GetAxisMap(int axis)
	{
		return JOYAXIS_None;
	}

	deprecated("4.15.1", "Axis mapping was replaced with binds; remove this menu item") void SetAxisMap(int axis, int gameaxis)
	{
		// NOP
	}

	native String GetName();
	native int GetNumAxes();
	native String GetAxisName(int axis);

	native bool GetEnabled();
	native void SetEnabled(bool enabled);

	native bool AllowsEnabledInBackground();
	native bool GetEnabledInBackground();
	native void SetEnabledInBackground(bool enabled);

	native void Reset();
}

struct ScreenArea
{
	int x, y;
	int width, height;

	void SetArea(int xPos, int yPos, int w, int h)
	{
		x = xPos;
		y = yPos;
		width = w;
		height = h;
	}
}
