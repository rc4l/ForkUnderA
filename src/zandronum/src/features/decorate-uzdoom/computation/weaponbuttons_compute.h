#pragma once

// [Doruk-Aksoy] One button A_WeaponReady can allow: its WRF_ flag, the WeaponState bit it sets, and the ticcmd button that then jumps to its state.
struct WeaponButtonCheck
{
	int readyFlag;
	int stateFlag;
	int button;
};

// [Doruk-Aksoy] The WeaponState bits an A_WeaponReady flags value allows.
int ComputeReadyButtonStates(const WeaponButtonCheck *checks, int count, int readyFlags);

// [Doruk-Aksoy] Every WeaponState bit a check can set, which the next weapon state clears.
int ComputeAllButtonStates(const WeaponButtonCheck *checks, int count);

// [Doruk-Aksoy] The first check at or past from whose button is held while its state is allowed, in precedence order, or -1.
int ComputeNextButtonCheck(const WeaponButtonCheck *checks, int count, int from, int weaponState, int buttons);
