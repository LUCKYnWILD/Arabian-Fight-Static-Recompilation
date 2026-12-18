/* The Z80 sound CPU on the board's time */
#ifndef SOUND_CPU_H
#define SOUND_CPU_H
#include <stdint.h>
#include <stdio.h>

void sound_cpu_start(const uint8_t *rom);   /* 4 MB sound ROM; call after s32_init */
void sound_cpu_run(uint64_t until);         /* run up to this board time */
void sound_cpu_report(FILE *out);
#endif
