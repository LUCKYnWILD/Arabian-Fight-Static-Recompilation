/* Runs the game's own Z80 sound program in step with the main CPU.
   Times are in board (V60) clocks: two for every Z80 clock. */
#include <stdio.h>

#include "internal.h"
#include "sound/chips.h"
#include "sound_cpu.h"
#include "z80.h"

static z80_cpu z80;
static uint64_t z80_time;
static int held = 1, present;
static uint64_t instructions;

static void irq_changed(bool asserted, uint8_t vector)
{
    z80.irq_line = asserted;
    z80.irq_data = vector;
}

static void reset_changed(bool hold)
{
    if (held && !hold)
        z80_reset(&z80);
    held = hold;
}

void sound_cpu_attach(void)
{
    z80.read = s32_z80_read;
    z80.write = s32_z80_write;
    z80.in = s32_z80_in;
    z80.out = s32_z80_out;
    z80_reset(&z80);
    s32_board.sound_irq_changed = irq_changed;
    s32_board.sound_reset_changed = reset_changed;
}

void sound_cpu_start(const uint8_t *rom)    /* after s32_init */
{
    s32_board.sound_rom = rom;
    present = 1;
}

void sound_cpu_run(uint64_t until)
{
    if (!present)
        return;
    while (z80_time < until)
    {
        if (held)    /* only the FM chip's timers go on */
        {
            sound_chips_timers_due(until);
            z80_time = until;
            break;
        }
        sound_chips_timers_due(z80_time);
        s32_board.sound_cycles = z80_time;
        z80_time += 2 * (uint64_t)z80_step(&z80);
        instructions++;
    }
}

void sound_cpu_report(FILE *out)
{
    if (!present)
    {
        fprintf(out, "Sound: off (no soundrom.bin)\n");
        return;
    }
    fprintf(out, "Sound CPU: %s, %llu instructions, PC=%04X SP=%04X IM=%u IFF=%u\n",
            held ? "held in reset" : "running", (unsigned long long)instructions,
            z80.pc, z80.sp, z80.im, z80.iff1);
    fprintf(out, "Sound requests from the main CPU: %u  Sound bank: %u\n",
            s32_board.sound_requests, s32_board.sound_bank);
}
