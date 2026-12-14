// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/config-merge/computation/configmerge_compute.h"

#include <cctype>
#include <cstddef>

namespace zx
{
namespace configmerge
{

namespace
{

// [Doruk-Aksoy] Section and key names match as FConfigFile finds them, ignoring ASCII case.
bool SameName(const std::string &a, const std::string &b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i)
	{
		if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i]))
			return false;
	}
	return true;
}

const ConfigSectionText *FindSection(const ConfigText &text, const std::string &name)
{
	for (const ConfigSectionText &section : text)
	{
		if (SameName(section.name, name))
			return &section;
	}
	return nullptr;
}

const ConfigEntryText *FindEntry(const std::vector<ConfigEntryText> &entries, const std::string &key)
{
	for (const ConfigEntryText &entry : entries)
	{
		if (SameName(entry.key, key))
			return &entry;
	}
	return nullptr;
}

bool SameEntries(const ConfigSectionText &a, const ConfigSectionText &b)
{
	if (a.entries.size() != b.entries.size())
		return false;
	for (size_t i = 0; i < a.entries.size(); ++i)
	{
		if (!SameName(a.entries[i].key, b.entries[i].key) || a.entries[i].value != b.entries[i].value)
			return false;
	}
	return true;
}

bool HasRepeatedKeys(const ConfigSectionText *section)
{
	if (section == nullptr)
		return false;
	for (size_t i = 0; i < section->entries.size(); ++i)
	{
		for (size_t j = i + 1; j < section->entries.size(); ++j)
		{
			if (SameName(section->entries[i].key, section->entries[j].key))
				return true;
		}
	}
	return false;
}

// [Doruk-Aksoy] Theirs with every key this run set or removed since base, for a section whose keys each appear once.
ConfigSectionText MergeKeys(const ConfigSectionText *base, const ConfigSectionText &ours, const ConfigSectionText &theirs)
{
	ConfigSectionText out = theirs;
	for (const ConfigEntryText &mine : ours.entries)
	{
		const ConfigEntryText *loaded = base != nullptr ? FindEntry(base->entries, mine.key) : nullptr;
		if (loaded != nullptr && loaded->value == mine.value)
			continue;
		bool found = false;
		for (ConfigEntryText &entry : out.entries)
		{
			if (SameName(entry.key, mine.key))
			{
				entry.value = mine.value;
				found = true;
				break;
			}
		}
		if (!found)
			out.entries.push_back(mine);
	}
	if (base != nullptr)
	{
		for (const ConfigEntryText &loaded : base->entries)
		{
			if (FindEntry(ours.entries, loaded.key) != nullptr)
				continue;
			for (size_t i = 0; i < out.entries.size(); ++i)
			{
				if (SameName(out.entries[i].key, loaded.key))
				{
					out.entries.erase(out.entries.begin() + i);
					break;
				}
			}
		}
	}
	return out;
}

// [Doruk-Aksoy] One section's merge, false when the merged file has no such section.
bool MergeSection(const ConfigSectionText *base, const ConfigSectionText *ours, const ConfigSectionText *theirs, ConfigSectionText &out)
{
	const bool untouched = (base == nullptr && ours == nullptr) || (base != nullptr && ours != nullptr && SameEntries(*base, *ours));
	if (untouched)
	{
		if (theirs == nullptr)
			return false;
		out = *theirs;
		return true;
	}
	if (theirs == nullptr)
	{
		// [Doruk-Aksoy] Gone from disk but changed by this run, which only ever asks with a section of its own here.
		out = *ours;
		return true;
	}
	if (ours == nullptr)
	{
		// [Doruk-Aksoy] This run deleted it, which stands unless the other run changed it since.
		if (SameEntries(*base, *theirs))
			return false;
		out = *theirs;
		return true;
	}
	if (HasRepeatedKeys(base) || HasRepeatedKeys(ours) || HasRepeatedKeys(theirs))
	{
		// [Doruk-Aksoy] A list of repeated keys (search paths, WAD folders) has no key to merge by, so this run's whole list stands.
		out = *ours;
		return true;
	}
	out = MergeKeys(base, *ours, *theirs);
	return true;
}

} // namespace

ConfigText ComputeConfigMerge(const ConfigText &base, const ConfigText &ours, const ConfigText &theirs)
{
	ConfigText result;
	ConfigSectionText merged;
	for (const ConfigSectionText &disk : theirs)
	{
		if (MergeSection(FindSection(base, disk.name), FindSection(ours, disk.name), &disk, merged))
			result.push_back(merged);
	}
	for (const ConfigSectionText &mine : ours)
	{
		if (FindSection(theirs, mine.name) == nullptr && MergeSection(FindSection(base, mine.name), &mine, nullptr, merged))
			result.push_back(merged);
	}
	return result;
}

} // namespace configmerge
} // namespace zx
