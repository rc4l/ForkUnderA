#include "weaponbuttons_compute.h"

int ComputeReadyButtonStates(const WeaponButtonCheck *checks, int count, int readyFlags)
{
	int states = 0;
	for (int i = 0; i < count; ++i)
	{
		if (readyFlags & checks[i].readyFlag)
			states |= checks[i].stateFlag;
	}
	return states;
}

int ComputeAllButtonStates(const WeaponButtonCheck *checks, int count)
{
	int states = 0;
	for (int i = 0; i < count; ++i)
		states |= checks[i].stateFlag;
	return states;
}

int ComputeNextButtonCheck(const WeaponButtonCheck *checks, int count, int from, int weaponState, int buttons)
{
	for (int i = from < 0 ? 0 : from; i < count; ++i)
	{
		if ((weaponState & checks[i].stateFlag) && (buttons & checks[i].button))
			return i;
	}
	return -1;
}
