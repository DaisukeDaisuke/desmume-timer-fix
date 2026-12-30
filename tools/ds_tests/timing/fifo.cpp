// Host-side checks of the timing model, not hardware measurements.
#include "arm946_write_buffer.h"
#include <cassert>

int main()
{
	ARM946WriteBuffer fifo;
	// Eight independent STRs fill all 16 address/data cells. The next
	// STRB must wait for the first data cell before it can issue.
	for (unsigned i = 0; i < 8; ++i)
		assert(fifo.Store(i, true, false) == 1);
	assert(fifo.Store(8, false, false) == 11);
	assert(fifo.Drain(0) == 8 * 18 + 16);

	// A fetch at cycle 19 waits for the second STR, then passes the rest.
	assert(fifo.Bypass(19, 46) == 17 + 46);
	assert(fifo.Drain(0) == 160 + 46);
	assert(fifo.Drain(206) == 0);

	// One address and eight data cells, no setup between STM beats.
	fifo.Reset();
	for (unsigned i = 0; i < 8; ++i)
		assert(fifo.Store(i, true, i != 0) == 1);
	assert(fifo.Drain(8) == 46 - 8);

	fifo.Reset();
	assert(fifo.WriteBack(0, 0) == 0);
	assert(fifo.WriteBack(0, 1) == 4);
	assert(fifo.Drain(0) == 30);
	assert(fifo.WriteBack(30, 3) == 8);
	assert(fifo.Drain(30) == 46);
}
