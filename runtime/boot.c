/* Runs the translated program with no picture or sound and reports how far it gets.
   Usage: boot.exe [frames]     (needs maincpu.bin in the current folder) */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "boot.h"
#include "game.h"
#include "shots.h"
#include "sound/chips.h"
#include "sound_cpu.h"
#ifdef PLAY
#include "play.h"
#endif

uint64_t boot_next_event;
static uint64_t board_next;              /* the next video event */
static uint8_t sound_rom[S32_SOUND_ROM_SIZE];

/* the sound CPU catches up this often: about 16 times a video line */
#define SOUND_SLICE 1000u
uint32_t *boot_samples;

static uint8_t program[S32_PROGRAM_SIZE];
static uint64_t frame_limit = 1800;
static uint64_t instructions_at_end;
static char reason[256] = "stopped for an unknown reason";
static char notes[2][40][80];
static unsigned note_count[2];
static unsigned reads_by_area[2], writes_by_area[2];

void boot_note(const char *area, int write, uint32_t address, uint16_t data)
{
    const int which = area[0] == 'p' ? 0 : 1;   /* protection, sound */
    if (write) writes_by_area[which]++; else reads_by_area[which]++;
    static uint8_t seen[2][2][0x2000];
    const uint32_t slot = address & 0x1fff;
    if (seen[which][write][slot] || (write && !data && which == 0 && address >= 0xa00800))
        return;
    seen[which][write][slot] = 1;
    if (note_count[which] < 40)
        snprintf(notes[which][note_count[which]++], 80, "%s %06X = %04X at PC %06X",
                 write ? "write" : "read ", address, data, s32_board.pc);
}

static void report_to(FILE *out)
{
    unsigned palette = 0, video = 0;
    for (int i = 0; i < S32_PALETTE_ENTRIES; i++) palette += s32_board.palette[i] != 0;
    for (int i = 0; i < 0x1ff00; i++) video += s32_board.video_ram[i] != 0;

    fprintf(out, "Stopped: %s\n", reason);
    fprintf(out, "Last instruction: %06X\n", s32_board.pc);
    fprintf(out, "Frames: %llu  Instructions: %llu\n", (unsigned long long)cpu.frame,
            (unsigned long long)instructions_at_end);
    fprintf(out, "Interrupts taken: %u  Sprite lists: %u\n", cpu.interrupts, s32_board.sprite_lists);
    fprintf(out, "Palette colours set: %u  Video RAM bytes set: %u\n", palette, video);
    fprintf(out, "Unmapped reads: %u  writes: %u\n", s32_board.unmapped_reads, s32_board.unmapped_writes);
    sound_cpu_report(out);
    audio_report(out);
    fprintf(out, "SP=%08X PSW=%08X SBR=%08X\n", cpu.reg[V60_SP], v60_read_psw(), cpu.reg[V60_SBR]);

    if (boot_samples)
    {
        fprintf(out, "Busiest addresses at the end:\n");
        for (int n = 0; n < 12; n++)
        {
            uint32_t best = 0;
            for (uint32_t i = 1; i < 0x200000; i++)
                if (boot_samples[i] > boot_samples[best]) best = i;
            if (!boot_samples[best]) break;
            fprintf(out, "  %06X x %u\n", best >= 0x1e0000 ? best | 0xe00000 : best, boot_samples[best]);
            boot_samples[best] = 0;
        }
    }
    for (int which = 0; which < 2; which++)
    {
        fprintf(out, "%s memory: %u reads, %u writes\n", which ? "Sound" : "Protection",
                reads_by_area[which], writes_by_area[which]);
        for (unsigned i = 0; i < note_count[which]; i++)
            fprintf(out, "  %s\n", notes[which][i]);
    }
}

static void report(void)
{
    FILE *file = fopen("boot_report.txt", "w");
#ifndef PLAY
    shots_save("screens.png");
#endif
    instructions_at_end = s32_board.cycles / BOOT_CYCLES_PER_INSTRUCTION;
    if (file)
    {
        report_to(file);
        fclose(file);
        printf("Stopped: %s\nThe full report is in boot_report.txt\n", reason);
    }
    else
        report_to(stdout);
}

static int exit_code;                    /* 2: added an address, so build again */

void boot_missing(uint32_t address)
{
    char line[64];
    FILE *file;

    if (address >= 0x200000 && address < 0xf00000)
        return;                              /* not program ROM: a real fault */
    file = fopen("more_seeds.txt", "r");
    if (file)
    {
        while (fgets(line, sizeof(line), file))
            if (strtoul(line, NULL, 16) == address)
            {
                fclose(file);
                return;                      /* already tried: don't go round again */
            }
        fclose(file);
    }
    file = fopen("more_seeds.txt", "a");
    if (file)
    {
        fprintf(file, "%06X\n", address);
        fclose(file);
        exit_code = 2;
    }
}

void boot_stop(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(reason, sizeof(reason), format, arguments);
    va_end(arguments);
    exit(exit_code);
}

/* The board's events, in MAME's order: VBLANK start, VBLANK end, sprite list */
static uint64_t frame_event(void)
{
    switch (s32_board.frame_phase)
    {
        case 0: return s32_line_start(s32_board.frame, S32_VISIBLE_LINES);
        case 1: return s32_frame_start(s32_board.frame + 1);
        default: return s32_frame_start(s32_board.frame + 1) + S32_CPU_CLOCK / 20000;
    }
}

int boot_event(uint32_t address)
{
    if (s32_board.cycles >= s32_board.next_timer)
        s32_run_timers();
    sound_cpu_run(s32_board.cycles);
    while (s32_board.cycles >= board_next)
    {
        if (s32_board.frame_phase == 0) { s32_vblank_start(); s32_board.frame_phase = 1; }
        else if (s32_board.frame_phase == 1) { s32_vblank_end(); s32_board.frame_phase = 2; }
        else
        {
            s32_sprite_update();
            s32_board.frame++;
            s32_board.frame_phase = 0;
            cpu.frame++;
#ifdef PLAY
            play_frame();
#else
            int count;
            audio_frame(s32_board.cycles, &count);   /* keep the sample buffers empty */
            shots_frame(cpu.frame, frame_limit);
#endif
            /* sample the last two seconds */
            if (cpu.frame + 120 == frame_limit)
                boot_samples = calloc(0x200000, sizeof(*boot_samples));
            if (cpu.frame >= frame_limit)
                boot_stop("ran all %llu frames", (unsigned long long)frame_limit);
        }
        board_next = frame_event();
    }
    boot_next_event = s32_board.cycles + SOUND_SLICE;
    if (boot_next_event > board_next)
        boot_next_event = board_next;
    return boot_interrupt(address);
}

static void irq_changed(bool asserted) { cpu.irq_line = asserted; }
static void log_line(const char *message) { fprintf(stderr, "%s\n", message); }

static void load_sound(void)
{
    FILE *file = fopen("soundrom.bin", "rb");
    if (file && fread(sound_rom, 1, sizeof(sound_rom), file) == sizeof(sound_rom))
        sound_cpu_start(sound_rom);
    else
        printf("No sound: run build_sound.py first to make soundrom.bin\n");
    if (file)
        fclose(file);
}

int main(int argc, char **argv)
{
    FILE *file = fopen("maincpu.bin", "rb");
    if (!file || fread(program, 1, sizeof(program), file) != sizeof(program))
    {
        fprintf(stderr, "Could not read maincpu.bin from this folder.\n");
        return 1;
    }
    fclose(file);
    if (argc > 1)
        frame_limit = strtoull(argv[1], NULL, 10);

    s32_board.irq_changed = irq_changed;
    s32_board.log = log_line;
    sound_cpu_attach();      /* before s32_init, which holds the sound CPU in reset */
    s32_init(program);
    sound_chips_attach();
    load_sound();
    if (!shots_init())
        printf("No screenshots: run build_gfx.py first to make tiles.bin and sprites.bin\n");
    v60_reset();
    board_next = boot_next_event = frame_event();
    atexit(report);
#ifdef PLAY
    frame_limit = UINT64_MAX;            /* until the window is closed */
    play_init();
#endif
    for (;;)
        game_step();
}
