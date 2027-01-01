// [rc4l] Pure draw-batching: collapse per-draw state keys into runs of identical adjacent state so the backend can merge consecutive same-state draws.
#ifndef ZX_HWRENDER_BATCH_COMPUTE_H
#define ZX_HWRENDER_BATCH_COMPUTE_H

#include <cstdint>
#include <vector>

namespace hwrender
{

// [rc4l] A contiguous run of draws sharing one state key: [start, start+count).
struct BatchRun
{
	int start;
	int count;
};

// [rc4l] Group `count` consecutive state keys into runs of equal adjacent keys. Writes up to `maxRuns` runs into outRuns and returns the number written; if there are more runs than maxRuns the tail is dropped (callers should size maxRuns >= count, or check the return against expected).
int ComputeBatchRuns(const uint64_t *keys, int count, BatchRun *outRuns, int maxRuns);

// [rc4l] The indices of `count` keys grouped by equal key wherever they stand: `order` holds them sorted by key (by index within a key), and each group is a run of it.
void ComputeGroupByKey(const uint64_t *keys, int count, std::vector<int> &order, std::vector<BatchRun> &groups);

// [rc4l] Whether a re-baked piece can stay in the batch it was built into: the same material, or another frame of the same base texture, which the batch re-resolves from that base every frame anyway; a switch changes the base too.
bool ComputeStaysInBatch(const void *pieceMaterial, const void *pieceBase, const void *batchMaterial, const void *batchBase);

// [Doruk-Aksoy] Whether a piece put on the end of the vertices joins the batch put there just before it: an opaque one of the very material and base texture, whose vertices end where the piece's begin.
bool ComputeJoinsAppended(int blend, const void *pieceMaterial, const void *pieceBase, const void *batchMaterial, const void *batchBase, unsigned batchEnd, unsigned pieceFirst);

// [rc4l] What a backend does about the pieces that moved between batches: nothing, append each into a batch of its own, or rebuild the scene when the list was cut short.
// [Doruk-Aksoy] A translucent piece is appended too, as a sorted batch of its own.
enum class RebatchPlan { None, Append, Rebuild };
RebatchPlan ComputeRebatchPlan(int pieces, bool overflowed);

} // namespace hwrender

#endif // ZX_HWRENDER_BATCH_COMPUTE_H
