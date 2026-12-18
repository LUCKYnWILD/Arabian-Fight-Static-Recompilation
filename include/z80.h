/* A small Z80 interpreter for the sound CPU */
#ifndef Z80_CPU_INCLUDED
#define Z80_CPU_INCLUDED
#include <stdint.h>

typedef struct z80_cpu
{
    /* the registers in the order instructions number them: B C D E H L F A */
    uint8_t r[8], alt[8];
    uint16_t ix, iy, sp, pc;
    uint8_t i, refresh, iff1, iff2, im, halted, ei_wait;
    uint8_t irq_line, irq_data;          /* the interrupt line (held while 1) and the byte on the bus */

    uint8_t (*read)(uint16_t address);
    void (*write)(uint16_t address, uint8_t data);
    uint8_t (*in)(uint8_t port);
    void (*out)(uint8_t port, uint8_t data);
} z80_cpu;

enum { Z80_B, Z80_C, Z80_D, Z80_E, Z80_H, Z80_L, Z80_F, Z80_A };

void z80_reset(z80_cpu *z);          /* keeps the four bus functions */
int z80_step(z80_cpu *z);            /* one instruction or interrupt: returns the clocks it took */
#endif
