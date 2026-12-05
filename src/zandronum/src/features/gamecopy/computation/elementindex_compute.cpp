// [Doruk-Aksoy] See elementindex_compute.h.
#include "features/gamecopy/computation/elementindex_compute.h"

namespace zx { namespace gamecopy {

ptrdiff_t ComputeElementIndex(uintptr_t p, uintptr_t first, size_t stride, ptrdiff_t count)
{
	if (p < first || stride == 0 || count <= 0 || (p - first) % stride != 0) return -1;
	const uintptr_t i = (p - first) / stride;
	return i < (uintptr_t)count ? (ptrdiff_t)i : -1;
}

}} // namespace zx::gamecopy
