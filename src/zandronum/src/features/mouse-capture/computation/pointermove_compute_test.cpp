// [Doruk-Aksoy] Tests for pointermove_compute: which of Windows' mouse-move messages are the pointer moving.
#include <gtest/gtest.h>

#include "features/mouse-capture/computation/pointermove_compute.h"

using zx::ComputePointerMoved;
using zx::PointerSeen;

namespace {

TEST(PointerMove, FirstMoveCounts)
{
	PointerSeen seen;
	EXPECT_TRUE(ComputePointerMoved(seen, 100, 200));
}

TEST(PointerMove, RepeatAtTheSamePlaceDoesNot)
{
	// [Doruk-Aksoy] Windows repeats the move when any window under or over the pointer changes, which reselected the menu row under a still mouse.
	PointerSeen seen;
	ComputePointerMoved(seen, 100, 200);
	EXPECT_FALSE(ComputePointerMoved(seen, 100, 200));
	EXPECT_FALSE(ComputePointerMoved(seen, 100, 200));
}

TEST(PointerMove, AnyStepOnEitherAxisCounts)
{
	PointerSeen seen;
	ComputePointerMoved(seen, 100, 200);
	EXPECT_TRUE(ComputePointerMoved(seen, 101, 200));
	EXPECT_TRUE(ComputePointerMoved(seen, 101, 199));
	EXPECT_TRUE(ComputePointerMoved(seen, 100, 200));
	EXPECT_FALSE(ComputePointerMoved(seen, 100, 200));
}

TEST(PointerMove, OriginIsAPlaceLikeAnyOther)
{
	// [Doruk-Aksoy] Nothing seen yet is not the same as the window's corner.
	PointerSeen seen;
	EXPECT_TRUE(ComputePointerMoved(seen, 0, 0));
	EXPECT_FALSE(ComputePointerMoved(seen, 0, 0));
}

} // namespace
