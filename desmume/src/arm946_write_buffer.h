// ARM946E-S BIU timing, not a second copy of the emulated memory.
// ARM DDI 0201D, ch. 6 (Burst sizes, The write buffer, Write buffer operation).
#ifndef ARM946_WRITE_BUFFER_H
#define ARM946_WRITE_BUFFER_H

#include <algorithm>
#include "types.h"
#include "emufile.h"

class ARM946WriteBuffer
{
	// One address cell per burst and one data cell per beat. Keep the
	// release time of each cell in insertion order, oldest at next. This
	// also retires writes during sleep without stepping a per-cycle clock.
	enum { Capacity = 16, Mask = Capacity - 1 };
	u64 release[Capacity];
	u32 addresses, next;

	void push(u64 time, bool address)
	{
		addresses &= ~(1u << next);
		if (address) addresses |= 1u << next;
		release[next] = time;
		next = (next + 1) & Mask;
	}

	u64 end() const { return release[(next + Mask) & Mask]; }

public:
	ARM946WriteBuffer() { Reset(); }
	void Reset()
	{
		std::fill(release, release + Capacity, 0);
		addresses = next = 0;
	}

	// The DS RAM bus is 16 bits wide. Use the 23-clock line transfer
	// (7 setup + 16 halfwords) as the bus service model, not as CPU
	// stall time. Equal read/write setup and cell release at address
	// acceptance / data completion are estimates, not specified by ARM.
	static u32 RamCycles(bool word, bool sequential)
	{
		return 2 * ((sequential ? 0 : 7) + (word ? 2 : 1));
	}

	u32 Store(u64 now, bool word, bool sequential)
	{
		// Reserve address and first data together. The core can issue
		// one beat per cycle until it runs out of FIFO space.
		const u64 issue = std::max(now, release[(next + !sequential) & Mask]);
		const u64 start = std::max(issue, end());
		if (!sequential) push(start, true);
		push(start + RamCycles(word, sequential), false);
		return (u32)(issue - now) + 1;
	}

	u32 WriteBack(u64 now, u32 dirty)
	{
		// Either dirty half is INCR4; both together are one INCR8.
		if (!dirty) return 0;
		const unsigned words = dirty == 3 ? 8 : 4;
		u32 cycles = 0;
		for (unsigned i = 0; i < words; ++i)
			cycles += Store(now + cycles, true, i != 0);
		return cycles;
	}

	u32 Drain(u64 now) const
	{
		return end() > now ? (u32)(end() - now) : 0;
	}

	// Instruction fetches and NCNB reads may pass queued writes. Let
	// the active burst finish, then move the remaining requests back.
	u32 Bypass(u64 now, u32 cycles)
	{
		if (end() <= now) return cycles;
		u64 ready = now;
		bool queued = false;
		for (unsigned i = 0; i < Capacity; ++i)
		{
			const unsigned slot = (next + i) & Mask;
			if ((addresses & (1u << slot)) && release[slot] > now)
				queued = true;
			if (queued) release[slot] += cycles;
			else ready = std::max(ready, release[slot]);
		}
		return (u32)(ready - now) + cycles;
	}

	void Save(EMUFILE &os) const
	{
		os.write_32LE(addresses);
		os.write_32LE(next);
		for (unsigned i = 0; i < Capacity; ++i) os.write_64LE(release[i]);
	}

	bool Load(EMUFILE &is)
	{
		if (!is.read_32LE(addresses) || addresses >> Capacity) return false;
		if (!is.read_32LE(next) || next >= Capacity) return false;
		for (unsigned i = 0; i < Capacity; ++i)
			if (!is.read_64LE(release[i])) return false;
		for (unsigned i = 1; i < Capacity; ++i)
			if (release[(next + i) & Mask] < release[(next + i - 1) & Mask]) return false;
		return true;
	}
};

#endif
