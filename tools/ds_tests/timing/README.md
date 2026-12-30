# ARM9 timing checks

The timer, tag and line-fill fixes do not require a new switch. For the
experimental main RAM timing model, uncomment `ENABLE_ARM9_WRITE_BUFFER` in
`desmume/src/MMU_timing.h` or pass `-DENABLE_ARM9_WRITE_BUFFER` to all C++
compilations. Use the interpreter and Advanced Bus-Level Timing with the cache
controller enabled. The JIT does not report every transfer and retains the
legacy store timing. Rebuild cleanly when switching. Movies can desync.

## What is modeled

* [ARM946E-S TRM, DDI 0201D](https://developer.arm.com/documentation/ddi0201/d/),
  chapters 2–4 and 6: CP15 region priority, cache and buffer attributes,
  no write allocation, dirty half-lines, clean/invalidate and explicit drain.
  The 16 FIFO entries hold **addresses or data**, not 16 complete writes.
  Independent stores each issue an address. Multiple transfers share one
  until an AHB 1 KiB boundary or an interruption in the bus transfers.
* Data line fills and NCB reads drain pending writes; instruction fetches
  and NCNB reads can bypass them. Deadlines use the ARM9 cycle counter,
  including time spent executing other instructions or waiting for IRQ.
  MMU state v9 saves the queue and dirty bits. Older states start clean
  with an empty FIFO. Use the same settings to replay a state.
* [GBATEK, DS Memory Timings](https://mgba-emu.github.io/gbatek/#ds-memory-timings)
  gives 23 bus clocks per main RAM line fill. The model **assumes** the
  same setup for writes: seven bus clocks plus one per 16-bit beat. It
  assumes an address leaves the FIFO when its burst starts, data leaves on
  beat completion, and a bypass waits for the active burst. These are not
  measured DS write latencies. This is a timing model, not deferred memory
  visibility: CPU writes still modify memory immediately. DMA, ARM7 bus
  contention, and buffers outside main RAM are not modeled here.

## Tests

From the repository root, with assertions enabled:

```sh
c++ -std=c++11 -Idesmume/src -Idesmume/src/libretro-common/include \
  tools/ds_tests/timing/fifo.cpp -o /tmp/ds-fifo && /tmp/ds-fifo
```

For hardware, build **one `.c` file at a time** as `source/main.c` in a
blank devkitARM/libnds ARM9 project, with timers 0 and 1 free. Run the same
ROM on the console and the emulator. Do not use a savestate between tests.

* `timer-control.c`: stopped TM0, cascaded TM1. Changing only the IRQ bit
  must not reload TM1. The halfword and word reads should print `1234` and
  `00c41234`. No measurement of the prescaler phase is needed.
* `main-ram-stores.c`: ARM state, normal cacheable main RAM. Reports raw
  TM0 ticks for an empty bracket, 128 STRB, STRH or STR instructions, and
  32 four-word STM instructions. Subtract the empty bracket before comparing;
  one tick is two ARM9 cycles. Record repeated measurements, console model,
  toolchain and MPU settings. This tests throughput including the drain,
  not the time of an individual write or the precise FIFO release edge.
