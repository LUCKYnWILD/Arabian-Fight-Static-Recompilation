/* First boot: timing, interrupts and the report */
#ifndef BOOT_H
#define BOOT_H
#include "v60/cpu.h"

#define BOOT_CYCLES_PER_INSTRUCTION 8u   /* rough average; not cycle accurate */

extern uint64_t boot_next_event;
extern uint32_t *boot_samples;           /* where time goes, near the end of the run */

void boot_stop(const char *format, ...); /* report why, then exit */
void boot_missing(uint32_t address);     /* remember it for the next build */
int boot_event(uint32_t address);        /* 1 if an interrupt was taken */
int boot_interrupt(uint32_t resume);     /* cpu.c */
void boot_note(const char *area, int write, uint32_t address, uint16_t data);

/* Called before every translated instruction */
static inline int game_tick(uint32_t address)
{
    s32_board.pc = address;
    s32_board.cycles += BOOT_CYCLES_PER_INSTRUCTION;
    if (boot_samples)
        boot_samples[address & 0x1fffff]++;
    if (s32_board.cycles >= boot_next_event || s32_board.cycles >= s32_board.next_timer || cpu.irq_line)
        return boot_event(address);
    return 0;
}
#endif
