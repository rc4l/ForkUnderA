#ifndef __PO_MAN_H
#define __PO_MAN_H

#include "tarray.h"
#include "r_defs.h"
#include "m_bbox.h"
#include "features/gamecopy/computation/polysplit_compute.h"   // [Doruk-Aksoy] PolyBox


struct FPolyVertex
{
	fixed_t x, y;

	FPolyVertex &operator=(vertex_t *v)
	{
		x = v->x;
		y = v->y;
		return *this;
	}
};

struct FPolySeg
{
	FPolyVertex v1;
	FPolyVertex v2;
	side_t *wall;
};

//
// Linked lists of polyobjects
//
struct FPolyObj;
struct FPolyNode
{
	FPolyObj *poly;				// owning polyobject
	FPolyNode *pnext;			// next polyobj in list
	FPolyNode *pprev;			// previous polyobj

	subsector_t *subsector;		// containimg subsector
	FPolyNode *snext;			// next subsector

	TArray<FPolySeg> segs;		// segs for this node
	int state;
};

// ===== Polyobj data =====
struct FPolyObj
{
	TArray<side_t *>		Sidedefs;
	TArray<line_t *>		Linedefs;
	TArray<vertex_t *>		Vertices;
	TArray<FPolyVertex>		OriginalPts;
	TArray<FPolyVertex>		PrevPts;
	FPolyVertex				StartSpot;
	FPolyVertex				CenterSpot;
	FBoundingBox			Bounds;	// Bounds in map coordinates 
	subsector_t				*CenterSubsector;
	int						MirrorNum;

	angle_t		angle;
	int			tag;			// reference tag assigned in HereticEd
	int			bbox[4];		// bounds in blockmap coordinates
	int			validcount;
	int			crush; 			// should the polyobj attempt to crush mobjs?
	bool		bHurtOnTouch;	// should the polyobj hurt anything it touches?
	int			seqType;
	fixed_t		size;			// polyobj size (area of POLY_AREAUNIT == size of FRACUNIT)
	FPolyNode	*subsectorlinks;
	unsigned	moveSerial = 0;	// [Doruk-Aksoy] another number each time its links are dropped, as where it stands changes
	DPolyAction	*specialdata;	// pointer to a thinker, if the poly is moving
	// [Kaori-Chani] features/net-snapshot: this polyobject's actions in creation order, which
	// specialdata cannot give, holding only the newest. Defaulted so every polyobject starts
	// with an empty list whichever way it is built.
	DPolyAction	*snapActions = NULL;
	TObjPtr<DInterpolation> interpolation;

	// [BC/BB] Has this polyobject moved at all? If so, we need to tell connecting clients of its new position.
	bool		bMoved;
	// [BB] Original start stop, necessary for GAME_ResetMap.
	fixed_t		SavedStartSpot[3];

	// [BC/BB] Has this polyobject rotated at all? If so, we need to tell connecting clients of its new position.
	bool		bRotated;

	// [BC/BB] Was the polyobject blocked the last time it tried to move?
	bool		bBlocked;

	FPolyObj();
	DInterpolation *SetInterpolation();
	void StopInterpolation();

	int GetMirror();
	bool MovePolyobj (int x, int y, bool force = false);
	bool RotatePolyobj (angle_t angle, bool fromsave = false);
	void MarkSidesMoved();
	void ClosestPoint(fixed_t fx, fixed_t fy, fixed_t &ox, fixed_t &oy, side_t **side) const;
	void LinkPolyobj ();
	void RecalcActorFloorCeil(FBoundingBox bounds) const;
	void CreateSubsectorLinks();
	void ClearSubsectorLinks();
	void CalcCenter();
	static void ClearAllSubsectorLinks();

private:

	void ThrustMobj (AActor *actor, side_t *side);
	void UpdateBBox ();
	void DoMovePolyobj (int x, int y);
	void UnLinkPolyobj ();
	bool CheckMobjBlocking (side_t *sd);

};
extern FPolyObj *polyobjs;		// list of all poly-objects on the level

struct polyblock_t
{
	FPolyObj *polyobj;
	struct polyblock_t *prev;
	struct polyblock_t *next;
};


void PO_LinkToSubsectors();
// [Doruk-Aksoy] A polyobject side as a seg between its ends' render copies, as CreateSubsectorLinks makes it from the live ends.
FPolySeg PO_RenderSeg(side_t *side);
zx::gamecopy::PolyBox PO_BoxOf(const TArray<FPolySeg> &segs);
// [Doruk-Aksoy] The side of a partition polyobject segs in `box` all lie on, or kPolySegSplit with them sorted to its front (lists[0]) and back (lists[1]) and those it crosses cut, as linking does; a seg on it goes with (cx, cy).
int PO_SplitByPartition(const TArray<FPolySeg> &segs, const zx::gamecopy::PolyBox &box, const node_t *bsp, fixed_t cx, fixed_t cy, TArray<FPolySeg> lists[2]);
FArchive &operator<< (FArchive &arc, FPolyObj *&poly);
FArchive &operator<< (FArchive &arc, const FPolyObj *&poly);


#endif