/* Screenshots: one sheet of small pictures taken through the run */
#ifndef SHOTS_H
#define SHOTS_H
#include <stdint.h>

int shots_init(void);                          /* loads tiles.bin and sprites.bin; 0 if missing */
void shots_frame(uint64_t frame, uint64_t frame_limit);
void shots_save(const char *path);             /* writes a PNG */
#endif
