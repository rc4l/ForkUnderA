// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Pure rules for a lookup by name remembered by the name's pointer, which a script passes the same each call, valid for one generation of what it looks up.
#ifndef ZX_NAMEMEMO_COMPUTE_H
#define ZX_NAMEMEMO_COMPUTE_H

constexpr int kZxNameMemoSlots = 4096;

// [Doruk-Aksoy] One slot per pointer hash, holding the last name pointer stored there and what it found, all under one generation.
struct ZxNameMemo
{
	const void *key[kZxNameMemoSlots] = {};
	void *value[kZxNameMemoSlots] = {};
	unsigned generation = 0;
};

// [Doruk-Aksoy] The memo a thread keeps in holder, its own thread_local, made on its first lookup so only threads that look names up pay its 64 KB.
// [Doruk-Aksoy] Freed and holder emptied when the thread ends; a lookup after that, as exit()'s handlers make once it has ended the calling thread's thread_locals, gets a memo kept to the end of the process.
ZxNameMemo &ComputeNameMemoFor(ZxNameMemo *&holder);

// [Doruk-Aksoy] Frees the calling thread's memos and empties their holders, as its end does; later lookups on it get memos kept to the end of the process.
void ComputeNameMemoReleaseThread();

// [Doruk-Aksoy] The slot a name pointer goes in.
int ComputeNameMemoSlot(const void *key);

// [Doruk-Aksoy] What key found under generation, or NULL when it was not stored or the generation has moved on.
void *ComputeNameMemoFind(const ZxNameMemo &memo, const void *key, unsigned generation);

// [Doruk-Aksoy] Remembers what key found, first forgetting every slot when the generation has moved on.
void ComputeNameMemoStore(ZxNameMemo &memo, const void *key, void *value, unsigned generation);

#endif
