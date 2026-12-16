// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Values one thread publishes by slot for lanes that read them while it runs beside them: published values never move, and slots are added only while no lane reads.

#ifndef ZX_PUBLISHEDTABLE_COMPUTE_H
#define ZX_PUBLISHEDTABLE_COMPUTE_H

#include <atomic>
#include <deque>
#include <memory>
#include <vector>

namespace zx { namespace jobs {

template <class T> class PublishedTable
{
public:
	// [Doruk-Aksoy] At least `slots` slots, those published kept; while no lane reads.
	void Reserve(int slots)
	{
		if (slots <= m_count) return;
		std::unique_ptr<std::atomic<const T *>[]> grown(new std::atomic<const T *>[slots]);
		for (int i = 0; i < slots; i++) grown[i].store(i < m_count ? m_slots[i].load(std::memory_order_relaxed) : nullptr, std::memory_order_relaxed);
		m_slots.swap(grown);
		m_count = slots;
	}
	int Slots() const { return m_count; }

	// [Doruk-Aksoy] Publishes `value` at `slot`, outside the table ignored; on the publishing thread only.
	void Publish(int slot, const T &value)
	{
		if (slot < 0 || slot >= m_count) return;
		m_values.push_back(value);
		m_used.push_back(slot);
		m_slots[slot].store(&m_values.back(), std::memory_order_release);
	}

	// [Doruk-Aksoy] The value published at `slot`, from any thread: false when none is.
	bool Read(int slot, T &out) const
	{
		const T *const p = slot >= 0 && slot < m_count ? m_slots[slot].load(std::memory_order_acquire) : nullptr;
		if (p == nullptr) return false;
		out = *p;
		return true;
	}

	// [Doruk-Aksoy] Empties each slot whose value `gone` names, looking only at slots ever published; on the publishing thread only.
	template <class F> void Forget(F gone)
	{
		for (const int slot : m_used)
		{
			const T *const p = m_slots[slot].load(std::memory_order_relaxed);
			if (p != nullptr && gone(*p)) m_slots[slot].store(nullptr, std::memory_order_release);
		}
	}

	// [Doruk-Aksoy] Empties every slot and lets go of every value; while no lane reads.
	void Clear()
	{
		for (const int slot : m_used) m_slots[slot].store(nullptr, std::memory_order_relaxed);
		m_values.clear();
		m_used.clear();
	}

private:
	std::deque<T> m_values;
	std::vector<int> m_used;
	std::unique_ptr<std::atomic<const T *>[]> m_slots;
	int m_count = 0;
};

}} // namespace zx::jobs

#endif // ZX_PUBLISHEDTABLE_COMPUTE_H
