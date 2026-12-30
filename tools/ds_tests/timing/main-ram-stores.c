// ARM9 libnds: use as source/main.c, compile in ARM state (-marm).
// Compare 128 consecutive store misses, including the final FIFO drain.
#include <nds.h>
#include <stdio.h>

static unsigned data[128] __attribute__((aligned(1024)));

// Unroll so no loop branches or loads compete with the stores. All four
// tests use the same timer reads and drain. Keep the timed code hot.
#define MEASURE(name, body) \
static __attribute__((noinline, target("arm"))) unsigned name(void) \
{ \
	unsigned *p = data; \
	unsigned start, end; \
	DC_FlushRange(data, sizeof(data)); \
	DC_InvalidateRange(data, sizeof(data)); \
	__asm__ volatile ( \
		"mcr p15, 0, %[zero], c7, c10, 4\n" \
		"ldrh %[start], [%[tm]]\n" \
		body \
		"mcr p15, 0, %[zero], c7, c10, 4\n" \
		"ldrh %[end], [%[tm]]\n" \
		: [p] "+&r" (p), [start] "=&r" (start), [end] "=r" (end) \
		: [tm] "r" (0x04000100), [zero] "r" (0) \
		: "r0", "r1", "r2", "r3", "memory"); \
	return (end - start) & 0xffff; \
}

MEASURE(empty, "")
MEASURE(bytes, ".rept 128\n strb %[zero], [%[p]], #1\n .endr\n")
MEASURE(halves, ".rept 128\n strh %[zero], [%[p]], #2\n .endr\n")
MEASURE(words, ".rept 128\n str %[zero], [%[p]], #4\n .endr\n")
MEASURE(bursts, ".rept 32\n stmia %[p]!, {r0-r3}\n .endr\n")

int main(void)
{
	consoleDemoInit();
	volatile unsigned short *tm = (volatile unsigned short *)0x04000100;
	unsigned ime = REG_IME;
	REG_IME = 0;
	tm[1] = 0;
	tm[0] = 0;
	tm[1] = 0x80;
	unsigned results[5];
	for (int pass = 0; pass < 2; ++pass) {
		results[0] = empty();
		results[1] = bytes();
		results[2] = halves();
		results[3] = words();
		results[4] = bursts();
	}
	tm[1] = 0;
	REG_IME = ime;
	iprintf("TM0 ticks (33 MHz)\nempty %u\nSTRB  %u\nSTRH  %u\nSTR   %u\nSTM4  %u\n",
	        results[0], results[1], results[2], results[3], results[4]);
	while (1) swiWaitForVBlank();
}
