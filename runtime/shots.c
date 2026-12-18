#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shots.h"
#include "s32/video.h"
#include "s32/workers.h"

#define COLUMNS 3
#define ROWS 4
#define CELL_W 416
#define CELL_H 224
#define SHEET_W (COLUMNS * (CELL_W + 4))
#define SHEET_H (ROWS * (CELL_H + 4))

static uint8_t sheet[SHEET_H][1 + SHEET_W * 3];   /* each row starts with PNG's filter byte */
static int enabled;

/* the video code can share its work between threads; one is enough here */
void s32_workers_rows(s32_rows_work work, void *context, int first, int last)
{
    work(context, first, last);
}

static uint8_t *load(const char *path, size_t size)
{
    FILE *file = fopen(path, "rb");
    uint8_t *data = malloc(size);
    if (!file || !data || fread(data, 1, size, file) != size)
        return NULL;
    fclose(file);
    return data;
}

int shots_init(void)
{
    const uint8_t *tiles = load("tiles.bin", 0x400000);
    const uint8_t *sprites = load("sprites.bin", 0x1000000);
    if (!tiles || !sprites)
        return 0;
    s32_video_init(tiles, 0x400000, sprites, 0x1000000);
    enabled = 1;
    return 1;
}

/* 12 pictures, evenly spaced, read left to right and top to bottom */
void shots_frame(uint64_t frame, uint64_t frame_limit)
{
    const uint64_t step = frame_limit / (COLUMNS * ROWS);
    int width, number;
    const uint32_t *pixels;

    if (!enabled || !step || frame % step || !frame)
        return;
    number = (int)(frame / step) - 1;
    if (number >= COLUMNS * ROWS)
        return;
    pixels = s32_video_frame(&width);
    for (int y = 0; y < CELL_H; y++)
    {
        uint8_t *out = &sheet[number / COLUMNS * (CELL_H + 4) + y]
                             [1 + number % COLUMNS * (CELL_W + 4) * 3];
        for (int x = 0; x < width; x++)
        {
            const uint32_t colour = pixels[y * S32_VIDEO_MAX_WIDTH + x];
            *out++ = (uint8_t)(colour >> 16);
            *out++ = (uint8_t)(colour >> 8);
            *out++ = (uint8_t)colour;
        }
    }
}

static uint32_t crc32_add(uint32_t crc, const uint8_t *data, size_t size)
{
    while (size--)
    {
        crc ^= *data++;
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1)));
    }
    return crc;
}

static void put32(FILE *file, uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= 8)
        fputc((int)((value >> shift) & 255), file);
}

static void chunk(FILE *file, const char *type, const uint8_t *data, size_t size)
{
    uint32_t crc = crc32_add(0xffffffffu, (const uint8_t *)type, 4);
    crc = crc32_add(crc, data, size);
    put32(file, (uint32_t)size);
    fwrite(type, 1, 4, file);
    fwrite(data, 1, size, file);
    put32(file, ~crc);
}

/* PNG with the picture stored uncompressed, so no library is needed */
void shots_save(const char *path)
{
    const size_t size = sizeof(sheet);
    uint8_t *packed = malloc(size + size / 65535 * 5 + 16);
    uint8_t header[13] = {0, 0, SHEET_W >> 8, SHEET_W & 255, 0, 0, SHEET_H >> 8, SHEET_H & 255, 8, 2, 0, 0, 0};
    const uint8_t *source = &sheet[0][0];
    uint32_t a = 1, b = 0;
    size_t used = 0;
    FILE *file;

    if (!enabled || !packed || !(file = fopen(path, "wb")))
        return;
    packed[used++] = 0x78;
    packed[used++] = 0x01;
    for (size_t at = 0; at < size; at += 65535)
    {
        const size_t part = size - at < 65535 ? size - at : 65535;
        packed[used++] = at + part == size;
        packed[used++] = (uint8_t)part;
        packed[used++] = (uint8_t)(part >> 8);
        packed[used++] = (uint8_t)~part;
        packed[used++] = (uint8_t)(~part >> 8);
        memcpy(packed + used, source + at, part);
        used += part;
    }
    for (size_t i = 0; i < size; i++)
    {
        a = (a + source[i]) % 65521;
        b = (b + a) % 65521;
    }
    for (int shift = 24; shift >= 0; shift -= 8)
        packed[used++] = (uint8_t)(((b << 16) | a) >> shift);

    fwrite("\x89PNG\r\n\x1a\n", 1, 8, file);
    chunk(file, "IHDR", header, sizeof(header));
    chunk(file, "IDAT", packed, used);
    chunk(file, "IEND", header, 0);
    fclose(file);
    free(packed);
}
