// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

#include "features/portals/computation/portalgroups_compute.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace zx { namespace portaltable {

void GroupTable::Create(int groups)
{
	m_size = groups > 0 ? groups : 1;
	m_data.assign(size_t(m_size) * size_t(m_size), Entry{ { 0, 0 }, false });
}

GroupOffset GroupTable::Offset(int from, int to) const
{
	if (from == to || !Valid(from) || !Valid(to)) return { 0, 0 };
	return At(from, to).offset;
}

GroupLink GroupTable::Add(int from, int to, GroupOffset offset)
{
	if (from == to) return GroupLink::kSameGroup;
	if (from <= 0 || to <= 0 || !Valid(from) || !Valid(to)) return GroupLink::kInvalidGroup;
	Entry &e = At(from, to);
	if (e.isSet) return e.offset == offset ? GroupLink::kAdded : GroupLink::kMismatch;
	e.offset = offset;
	e.isSet = true;
	return GroupLink::kAdded;
}

bool GroupTable::Connect()
{
	bool bogus = false, changed;
	do
	{
		changed = false;
		for (int x = 1; x < m_size; x++)
		{
			for (int y = 1; y < m_size; y++)
			{
				if (!At(x, y).isSet) continue;
				const GroupOffset first = At(x, y).offset;
				for (int z = 1; z < m_size; z++)
				{
					const Entry &rest = At(y, z);
					if (!rest.isSet) continue;
					const GroupOffset sum = { first.x + rest.offset.x, first.y + rest.offset.y };
					Entry &whole = At(x, z);
					if (!whole.isSet)
					{
						whole.offset = sum;
						whole.isSet = true;
						changed = true;
					}
					else if (!(whole.offset == sum)) bogus = true;
				}
			}
		}
	} while (changed);
	return bogus;
}

bool GroupTable::Mismatched(int a, int b) const
{
	if (!IsSet(a, b) || !IsSet(b, a)) return false;
	const GroupOffset there = At(a, b).offset, back = At(b, a).offset;
	return there.x != -back.x || there.y != -back.y;
}

void GroupTable::MoveGroup(int group, GroupOffset delta)
{
	if (!Valid(group)) return;
	for (int i = 1; i < m_size; i++)
	{
		if (i == group) continue;
		GroupOffset &out = At(group, i).offset, &in = At(i, group).offset;
		out.x -= delta.x;
		out.y -= delta.y;
		in.x += delta.x;
		in.y += delta.y;
	}
}

bool ComputePlaneObstructed(bool ceiling, int64_t planeZ, int64_t portalZ)
{
	return ceiling ? planeZ < portalZ : planeZ > portalZ;
}

bool ComputeSpriteReachesPlane(bool ceiling, int64_t bottom, int64_t top, int64_t portalZ)
{
	const int64_t space = int64_t(64) << 16;
	return ceiling ? top + space >= portalZ : bottom - space <= portalZ;
}

bool ComputeDropsCeilingPortal(int64_t ceilingZ, int64_t floorZ, int64_t floorPortalZ)
{
	return ceilingZ < floorZ || floorPortalZ == floorZ;
}

std::vector<int> ComputeReachedGroups(int start, std::vector<GroupDoor> doors)
{
	std::sort(doors.begin(), doors.end(), [](const GroupDoor &a, const GroupDoor &b) { return a.portal < b.portal; });
	std::vector<int> seen(1, start), reached;
	auto has = [&seen](int group) { return std::find(seen.begin(), seen.end(), group) != seen.end(); };
	for (bool found = true; found; )
	{
		found = false;
		for (size_t i = doors.size(); i-- > 0; )
		{
			if (!has(doors[i].from) || has(doors[i].to)) continue;
			seen.push_back(doors[i].to);
			reached.push_back(doors[i].to);
			doors.erase(doors.begin() + std::ptrdiff_t(i));
			found = true;
		}
	}
	return reached;
}

void GroupSpan::Narrow(bool isCeiling, int64_t planeZ)
{
	if (isCeiling) ceiling = std::min(ceiling, planeZ);
	else floor = std::max(floor, planeZ);
}

std::vector<uint8_t> ComputeSpreadMarks(const std::vector<uint8_t> &cells, int width, int height)
{
	std::vector<uint8_t> out(cells.size(), 0);
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			const uint8_t mark = cells[size_t(y) * size_t(width) + size_t(x)];
			if (mark == 0) continue;
			for (int ny = std::max(y - 1, 0); ny <= std::min(y + 1, height - 1); ny++)
			{
				for (int nx = std::max(x - 1, 0); nx <= std::min(x + 1, width - 1); nx++) out[size_t(ny) * size_t(width) + size_t(nx)] |= mark;
			}
		}
	}
	return out;
}

std::vector<int> ComputeMarkedSums(const std::vector<uint8_t> &cells, int width, int height, uint8_t mark)
{
	const size_t across = size_t(width) + 1;
	std::vector<int> sums(across * (size_t(height) + 1), 0);
	for (size_t y = 0; y < size_t(height); y++)
	{
		int row = 0;
		for (size_t x = 0; x < size_t(width); x++)
		{
			row += (cells[y * size_t(width) + x] & mark) != 0;
			sums[(y + 1) * across + x + 1] = sums[y * across + x + 1] + row;
		}
	}
	return sums;
}

bool ComputeAnyMarked(const std::vector<int> &sums, int width, int height, int x1, int y1, int x2, int y2)
{
	x1 = std::max(x1, 0);
	y1 = std::max(y1, 0);
	x2 = std::min(x2, width - 1) + 1;
	y2 = std::min(y2, height - 1) + 1;
	if (sums.empty() || x1 >= x2 || y1 >= y2) return false;
	const int *const top = &sums[size_t(y1) * (size_t(width) + 1)], *const bottom = &sums[size_t(y2) * (size_t(width) + 1)];
	return bottom[x2] - bottom[x1] != top[x2] - top[x1];
}

std::string ComputeGroupTableJson(const GroupTable &table)
{
	std::string out = "[";
	for (int from = 1; from < table.Size(); from++)
	{
		for (int to = 1; to < table.Size(); to++)
		{
			if (from == to || !table.IsSet(from, to)) continue;
			const GroupOffset o = table.Offset(from, to);
			char row[128];
			snprintf(row, sizeof(row), "%s{\"from\":%d,\"to\":%d,\"dx\":%.4f,\"dy\":%.4f}", out.size() > 1 ? "," : "", from, to, double(o.x) / 65536.0, double(o.y) / 65536.0);
			out += row;
		}
	}
	return out + "]";
}

} }
