// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] DeHackEd thing fields MBF21 added: the "Blood color" table (uzdoom@dfd51ec6d).

#ifndef ZX_DEHTHING_COMPUTE_H
#define ZX_DEHTHING_COMPUTE_H

#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace mbf21 {

// [Doruk-Aksoy] uzdoom@26a377c00: a patch value read as signed 64-bit, so "-1" is -1 everywhere; false when it lies outside every signed and unsigned int.
bool ComputeDehNumber(const char *text, int64_t &value, char **end);

// [Doruk-Aksoy] A "Blood color" number's colour as 0xAARRGGBB: 0 for 0 (Doom's red) or any number past the table's nine.
unsigned ComputeDehBloodColor(long value);

// [Doruk-Aksoy] uzdoom@3f05f38a6: a health bonus's cap, whose -1 a [MISC] patch leaves for run time: DeHackEd's max health, doubled unless compat_dehhealth.
int ComputeHealthBonusMax(int maxAmount, int dehMaxHealth, bool dehHealthCompat);

// [Doruk-Aksoy] uzdoom@7b30f9350: whether the automap draws an inventory item as a key, a DeHackEd pickup counting by the key it replaces.
bool ComputeAutomapDrawsKey(bool isKey, bool isDehackedPickup, bool replaceeIsKey);

// [Doruk-Aksoy] Whether a death drops the class's items: a DeHackEd thing's only once however often its frames call A_Fall, as Doom drops them at the kill, any other's at every call.
bool ComputeDropsItems(bool dehackedThing, bool alreadyDropped);

// [Doruk-Aksoy] ID24's "Pickup message" names a LANGUAGE string, kept as a class's PickupMessage keeps one ("$NAME").
std::string ComputeDehPickupMessage(const char *mnemonic);

// [Doruk-Aksoy] A weapon class's pickup message and tag, a candidate a patched weapon takes its tag from.
struct DehTagDonor
{
	std::string pickupMessage;
	std::string tag;
};

// [Doruk-Aksoy] The tag of the one weapon whose pickup message the patch gave, so Legacy of Rust's re-skinned plasma rifle is the Incinerator; empty for none or a disagreement.
std::string ComputeDehPickupTag(const std::vector<DehTagDonor> &donors, const std::string &pickupMessage);

// [Doruk-Aksoy] What an inventory item is, as a stand-in must be the same; NONE for a thing that is no inventory.
enum DehItemKind { DEH_ITEM_NONE, DEH_ITEM_WEAPON, DEH_ITEM_AMMO, DEH_ITEM_OTHER };

// [Doruk-Aksoy] An item class no thing number reaches (the ID24 weapons and fuel), which a patched item may name by its pickup message.
struct DehStandIn
{
	std::string pickupMessage;
	DehItemKind kind;
};

// [Doruk-Aksoy] The index of the one item of `kind` whose pickup message the patch gave a re-skinned item, which then replaces it as DECORATE would; -1 for none or several.
int ComputeDehStandIn(const std::vector<DehStandIn> &items, DehItemKind kind, const std::string &pickupMessage);

// [Doruk-Aksoy] One DECORATE flag a "FUA Bits" line names, its class before a dot if it gave one, and whether it is set or cleared.
struct DehFlagName
{
	std::string group;
	std::string name;
	bool set;
};

// [Doruk-Aksoy] The flags of a "FUA Bits" line, parted as "Bits" parts its own and cleared by a leading '-'.
std::vector<DehFlagName> ComputeDehFlagNames(const char *text);

}} // namespace zx::mbf21

#endif
