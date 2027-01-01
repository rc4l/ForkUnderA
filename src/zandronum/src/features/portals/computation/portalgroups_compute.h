// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] Linked portals' groups as engine-free numbers, after UZDoom's playsim/portal.cpp: which sectors share a space, how far each space stands from each other, and which spaces a box reaches.

#ifndef ZX_PORTALGROUPS_COMPUTE_H
#define ZX_PORTALGROUPS_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace portaltable {

// [Doruk-Aksoy] A displacement between two groups, in 48.16 raw units, so sums are exact.
struct GroupOffset
{
	int64_t x, y;
};
inline bool operator==(const GroupOffset &a, const GroupOffset &b) { return a.x == b.x && a.y == b.y; }

enum class GroupLink
{
	kAdded,
	kSameGroup,		// both sides belong to one space, which cannot stand apart from itself
	kInvalidGroup,
	kMismatch,		// another portal between the two groups has another displacement
};

// [Doruk-Aksoy] How far each portal group stands from each other, as UZDoom's FDisplacementTable: group 0 holds every sector no portal reaches and stands apart from none.
class GroupTable
{
public:
	void Create(int groups);
	int Size() const { return m_size; }
	bool IsSet(int from, int to) const { return Valid(from) && Valid(to) && At(from, to).isSet; }
	// [Doruk-Aksoy] What takes a point of one group to where it stands seen from the other's, zero for groups that do not connect.
	GroupOffset Offset(int from, int to) const;
	GroupLink Add(int from, int to, GroupOffset offset);
	// [Doruk-Aksoy] Sets every displacement that follows from those added, and says whether any two ways between groups disagree.
	bool Connect();
	// [Doruk-Aksoy] Whether the ways there and back between two groups disagree.
	bool Mismatched(int a, int b) const;
	// [Doruk-Aksoy] A group a polyobject's portal moved, by how much.
	void MoveGroup(int group, GroupOffset delta);

private:
	struct Entry
	{
		GroupOffset offset;
		bool isSet;
	};
	bool Valid(int group) const { return group >= 0 && group < m_size; }
	Entry &At(int from, int to) { return m_data[size_t(from) + size_t(m_size) * size_t(to)]; }
	const Entry &At(int from, int to) const { return m_data[size_t(from) + size_t(m_size) * size_t(to)]; }
	std::vector<Entry> m_data;
	int m_size = 0;
};

// [Doruk-Aksoy] Whether a sector's own plane stands in front of the portal on it: a floor above it or a ceiling below it.
bool ComputePlaneObstructed(bool ceiling, int64_t planeZ, int64_t portalZ);

// [Doruk-Aksoy] Whether an actor's sprite may show past a linked plane, which upstream gives 64 units more than its height either way.
bool ComputeSpriteReachesPlane(bool ceiling, int64_t bottom, int64_t top, int64_t portalZ);

// [Doruk-Aksoy] Which of a sector's two linked planes goes when its ceiling's portal is below its floor's: the ceiling's unless the floor's is the one off its plane.
bool ComputeDropsCeilingPortal(int64_t ceilingZ, int64_t floorZ, int64_t floorPortalZ);

// [Doruk-Aksoy] One linked line portal a box straddles: its slot and the groups before and behind it.
struct GroupDoor
{
	int portal;
	int from, to;
};

// [Doruk-Aksoy] The groups a box reaches from its own through the portals it straddles, in the order UZDoom's CollectConnectedGroups finds them: from the last portal back, again until none adds one.
std::vector<int> ComputeReachedGroups(int start, std::vector<GroupDoor> doors);

// [Doruk-Aksoy] The heights between every linked plane of a portal group, where a straight line from one thing to another meets none of them.
struct GroupSpan
{
	int64_t floor = INT64_MIN, ceiling = INT64_MAX;
	void Narrow(bool isCeiling, int64_t planeZ);
	bool Holds(int64_t bottom, int64_t top) const { return bottom >= floor && top <= ceiling; }
};

// [Doruk-Aksoy] Each cell of a grid with the marks of the cells round it as well, so a box no wider than a cell each way from its middle is asked of with one read.
std::vector<uint8_t> ComputeSpreadMarks(const std::vector<uint8_t> &cells, int width, int height);

// [Doruk-Aksoy] How many marked cells of a grid lie before each corner (width + 1 by height + 1), so whether a box of cells holds any is four reads however big it is.
std::vector<int> ComputeMarkedSums(const std::vector<uint8_t> &cells, int width, int height, uint8_t mark);
// [Doruk-Aksoy] Whether any cell from (x1, y1) to (x2, y2) is marked, the box cut to the grid.
bool ComputeAnyMarked(const std::vector<int> &sums, int width, int height, int x1, int y1, int x2, int y2);

// [Doruk-Aksoy] One row of the link table as world.portals lists it, in map units.
std::string ComputeGroupTableJson(const GroupTable &table);

} }

#endif
