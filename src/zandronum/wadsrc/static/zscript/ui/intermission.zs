// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: wadsrc/static/zscript/ui/intermission.zs, the ScreenJobRunner extension engine/screenjob.zs calls; DrawReadiedPlayers draws nothing until the game's ui library comes, since it reads player and network state.
/*
** intermission.zs
**
**
**
**---------------------------------------------------------------------------
**
** Copyright 1993-1996 id Software
** Copyright 1999-2016 Marisa Heit
** Copyright 2006-2016 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

extend class ScreenJobRunner
{
	protected native static void ReadyPlayer();
	protected native static void ResetReadyTimer();

	native static int GetReadyTimer();
	native static bool IsPlayerReady(int pNum);

	bool ConsumedInput(InputEvent evt)
	{
		if (netgame && evt.type == InputEvent.Type_KeyDown
			&& (evt.KeyScan == InputEvent.Key_Space || evt.KeyScan == InputEvent.Key_Mouse1
				|| evt.KeyScan == InputEvent.Key_Pad_A || evt.KeyScan == InputEvent.Key_Joy1))
		{
			ReadyPlayer();
			return true;
		}

		return false;
	}

	void DrawReadiedPlayers(double smoothratio)
	{
	}
}
