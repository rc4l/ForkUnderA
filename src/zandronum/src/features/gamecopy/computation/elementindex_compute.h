// [Doruk-Aksoy] Which element of an array an address is, judged by address so a pointer from elsewhere (a polyobject's split vertex, a sector copy) is none rather than the garbage index pointer subtraction gives it.
#ifndef ZX_ELEMENTINDEX_COMPUTE_H
#define ZX_ELEMENTINDEX_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] The index of the element of count, stride bytes apart from first, that starts at p, or -1 when p starts none of them.
ptrdiff_t ComputeElementIndex(uintptr_t p, uintptr_t first, size_t stride, ptrdiff_t count);

// [Doruk-Aksoy] ComputeElementIndex for a typed array, in place of p - first, which GCC divides as if p were in the array.
template <class T> ptrdiff_t ComputeIndexIn(const T *p, const T *first, ptrdiff_t count)
{
	return ComputeElementIndex((uintptr_t)p, (uintptr_t)first, sizeof(T), count);
}

}} // namespace zx::gamecopy

#endif
