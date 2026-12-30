// ARM9 libnds: use as source/main.c in a blank DS project. Reserve TM0/1.
// No cycle-count assumptions: stopped TM0 cannot clock cascaded TM1.
#include <nds.h>
#include <stdio.h>

int main(void)
{
	consoleDemoInit();
	volatile unsigned short *tm = (volatile unsigned short *)0x04000100;
	tm[1] = 0;
	tm[3] = 0;
	tm[2] = 0x1234;
	tm[3] = 0x84; // enable + cascade
	tm[2] = 0x5678; // new reload, not the current count
	tm[3] = 0xc4; // change only the IRQ bit
	unsigned count = tm[2];
	unsigned word = *(volatile unsigned *)0x04000104;
	tm[3] = 0;
	iprintf("TM1: %04x  %08x\nExpected 1234  00c41234\n", count, word);
	while (1) swiWaitForVBlank();
}
