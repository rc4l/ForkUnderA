/*
#include "a_pickups.h"
#include "a_strifeglobal.h"
#include "gstrings.h"
*/

// Coin ---------------------------------------------------------------------

IMPLEMENT_CLASS (ACoin)

const char *ACoin::PickupMessage ()
{
	if (Amount == 1)
	{
		return Super::PickupMessage();
	}
	else
	{
		static char msg[64];

		mysnprintf (msg, countof(msg), GStrings("TXT_XGOLD"), Amount);
		return msg;
	}
}

bool ACoin::HandlePickup (AInventory *item)
{
	if (item->IsKindOf (RUNTIME_CLASS(ACoin)))
	{
		if (Amount < MaxAmount)
		{
			if (MaxAmount - Amount < item->Amount)
			{
				Amount = MaxAmount;
			}
			else
			{
				Amount += item->Amount;
			}
			item->ItemFlags |= IF_PICKUPGOOD;
		}
		return true;
	}
	if (Inventory != NULL && zs::ChainContinues (this))	// [rc4l] features/zscript
	{
		return Inventory->HandlePickup (item);
	}
	return false;
}

AInventory *ACoin::CreateCopy (AActor *other)
{
	if (GetClass() == RUNTIME_CLASS(ACoin))
	{
		return Super::CreateCopy (other);
	}
	AInventory *copy = Spawn<ACoin> (0,0,0, NO_REPLACE);
	copy->Amount = Amount;
	copy->BecomeItem ();
	GoAwayAndDie ();
	return copy;
}

//===========================================================================
//
// ACoin :: CreateTossable
//
// Gold drops in increments of 50 if you have that much, less if you don't.
//
//===========================================================================

AInventory *ACoin::CreateTossable (int amt)
{
	ACoin *tossed;

	// [Doruk-Aksoy] uzdoom@e2d5a708f8: the piece and what it takes come from ComputeCoinToss.
	const CoinToss toss = ComputeCoinToss (Amount, amt, (ItemFlags & IF_KEEPDEPLETED) != 0);
	if ((ItemFlags & IF_UNDROPPABLE) || Owner == NULL || toss.kind == kCoinTossNone)
	{
		return NULL;
	}
	if (toss.kind == kCoinTossSelf)
	{
		BecomePickup ();
		tossed = this;
	}
	else
	{
		static const char *const pieces[] = { NULL, "Gold50", "Gold25", "Gold10", "Coin" };
		Amount -= toss.taken;
		tossed = static_cast<ACoin*>(Spawn(pieces[toss.kind], Owner->x, Owner->y, Owner->z, NO_REPLACE));
		if (toss.carried > 0)
		{
			tossed->Amount = toss.carried;
		}
	}
	tossed->flags &= ~(MF_SPECIAL|MF_SOLID);
	tossed->DropTime = 30;
	if (tossed != this && Amount <= 0)
	{
		Destroy ();
	}
	return tossed;
}
